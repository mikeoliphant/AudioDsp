#include <algorithm>
#include <cmath>

#include "TimeStretcher.h"

namespace AudioDsp
{

template <Sample T>
double TimeStretcher<T>::GetAutoWindowMs(double speed)
{
	double octaves = std::min(1.0, std::fabs(std::log2(speed)));

	return std::round(AUTO_WINDOW_MS + (AUTO_WINDOW_OCTAVE_MS - AUTO_WINDOW_MS) * octaves);
}

template <Sample T>
void TimeStretcher<T>::Init(double sampleRate)
{
	rbSampleRate = sampleRate;
	engine.sampleRate = sampleRate;
	engine.windowMs = autoWindow ? GetAutoWindowMs(engine.speed) : engine.windowMs;

	for (size_t ch = 0; ch < MAX_CHANNELS; ch++)
	{
		rbIn[ch].assign(RB_CHUNK, 0.0f);
		rbOut[ch].assign(RB_CHUNK, 0.0f);
		rbInPtrs[ch] = rbIn[ch].data();
		rbOutPtrs[ch] = rbOut[ch].data();
	}

	const int options =
		RubberBand::RubberBandStretcher::OptionProcessRealTime |
		RubberBand::RubberBandStretcher::OptionEngineFaster |
		RubberBand::RubberBandStretcher::OptionChannelsTogether |
		RubberBand::RubberBandStretcher::OptionTransientsCrisp;

	rbActiveChannels = MAX_CHANNELS;
	rb = std::make_unique<RubberBand::RubberBandStretcher>(
		(size_t)std::llround(sampleRate),
		rbActiveChannels,
		options,
		1.0 / engine.speed,
		std::pow(2.0, (double)rbSemitones / 12.0));

	rb->setMaxProcessSize(RB_CHUNK);
	SetPosition(0.0);
}

template <Sample T>
void TimeStretcher<T>::SetSpeed(double newSpeed)
{
	newSpeed = std::clamp(newSpeed, MIN_SPEED, MAX_SPEED);

	if (newSpeed == engine.speed)
		return;

	engine.speed = newSpeed;

	if (autoWindow)
		engine.windowMs = GetAutoWindowMs(newSpeed);

	if (rb)
		rb->setTimeRatio(1.0 / newSpeed);
}

template <Sample T>
void TimeStretcher<T>::SetSemitones(float semitones)
{
	if (semitones == rbSemitones)
		return;

	rbSemitones = semitones;

	if (rb)
		rb->setPitchScale(std::pow(2.0, (double)rbSemitones / 12.0));
}

template <Sample T>
void TimeStretcher<T>::SetWindowMs(double newWindowMs)
{
	autoWindow = (newWindowMs <= 0);
	ApplyWindowMs(autoWindow ? GetAutoWindowMs(engine.speed) : newWindowMs);
}

template <Sample T>
void TimeStretcher<T>::ApplyWindowMs(double newWindowMs)
{
	engine.windowMs = std::clamp(newWindowMs, MIN_WINDOW_MS, MAX_WINDOW_MS);
}

template <Sample T>
void TimeStretcher<T>::SetPosition(double frame)
{
	seekFrame = std::max(0.0, frame);
	heardFrame = seekFrame;
	seekPending = true;
}

template <Sample T>
double TimeStretcher<T>::GetAttackDelay() const
{
	return rb ? (double)rb->getPreferredStartPad() * engine.speed : 0.0;
}

template <Sample T>
double TimeStretcher<T>::GetPosition() const
{
	return seekPending ? seekFrame : heardFrame;
}

template <Sample T>
size_t TimeStretcher<T>::Process(ChannelView<const T> source, ChannelView<T> output)
{
	size_t numChannels = std::min({ source.GetNumChannels(), output.GetNumChannels(), MAX_CHANNELS });
	size_t count = output.GetNumFrames();

	for (size_t ch = 0; ch < output.GetNumChannels(); ch++)
		std::fill_n(output.GetChannel(ch).data(), count, T(0));

	if (!rb || (rbSampleRate <= 0.0) || (numChannels == 0) || (count == 0))
		return 0;

	size_t sourceFrames = source.GetNumFrames();

	if (seekPending)
	{
		rb->reset();
		rb->setTimeRatio(1.0 / engine.speed);
		rb->setPitchScale(std::pow(2.0, (double)rbSemitones / 12.0));

		sourceCursor = std::floor(seekFrame);
		heardFrame = seekFrame;
		startPadRemaining = (int64_t)rb->getStartDelay();

		size_t padLeft = rb->getPreferredStartPad();

		while (padLeft > 0)
		{
			size_t n = std::min(padLeft, RB_CHUNK);

			for (size_t ch = 0; ch < rbActiveChannels; ch++)
				std::fill_n(rbIn[ch].data(), n, 0.0f);

			rb->process(rbInPtrs.data(), n, false);
			padLeft -= n;
		}

		seekPending = false;
	}

	int64_t cursorFrame = (int64_t)std::llround(sourceCursor);

	auto feedChunk = [&](size_t frames, bool isFinal)
	{
		for (size_t ch = 0; ch < rbActiveChannels; ch++)
		{
			size_t srcCh = std::min(ch, numChannels - 1);
			const T* src = source.GetChannel(srcCh).data();

			for (size_t i = 0; i < frames; i++)
			{
				int64_t idx = cursorFrame + (int64_t)i;
				rbIn[ch][i] = ((idx >= 0) && (idx < (int64_t)sourceFrames)) ? (float)src[idx] : 0.0f;
			}
		}

		rb->process(rbInPtrs.data(), frames, isFinal);
		cursorFrame += (int64_t)frames;
		sourceCursor = (double)cursorFrame;
	};

	auto ensureAvailable = [&]() -> int
	{
		for (int guard = 0; guard < 32; guard++)
		{
			int avail = rb->available();

			if (avail != 0)
				return avail;

			size_t needed = rb->getSamplesRequired();

			if (needed == 0)
				needed = 256;

			while (needed > 0)
			{
				size_t n = std::min(needed, RB_CHUNK);
				bool atEnd = (cursorFrame + (int64_t)n) >= (int64_t)sourceFrames;
				feedChunk(n, atEnd);
				needed -= n;
			}
		}

		return rb->available();
	};

	while (startPadRemaining > 0)
	{
		int avail = ensureAvailable();

		if (avail <= 0)
			break;

		size_t drop = std::min({ (size_t)avail, (size_t)startPadRemaining, RB_CHUNK });
		size_t got = rb->retrieve(rbOutPtrs.data(), drop);

		if (got == 0)
			break;

		startPadRemaining -= (int64_t)got;
	}

	size_t done = 0;
	size_t produced = 0;

	while (done < count)
	{
		int avail = ensureAvailable();

		if (avail <= 0)
			break;

		size_t take = std::min({ count - done, (size_t)avail, RB_CHUNK });
		size_t got = rb->retrieve(rbOutPtrs.data(), take);

		if (got == 0)
			break;

		for (size_t ch = 0; ch < numChannels; ch++)
		{
			T* dst = output.GetChannel(ch).data() + done;

			for (size_t i = 0; i < got; i++)
				dst[i] = (T)rbOut[ch][i];
		}

		double nextFrame = heardFrame + (double)got * engine.speed;

		if (heardFrame < (double)sourceFrames)
			produced = done + got;

		heardFrame = nextFrame;
		done += got;
	}

	return produced;
}

template class TimeStretcher<float>;
template class TimeStretcher<double>;

}
