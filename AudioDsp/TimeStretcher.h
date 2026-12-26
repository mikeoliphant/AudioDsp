#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include <rubberband/RubberBandStretcher.h>

#include "Sample.h"
#include "ChannelView.h"
#include "PitchShifter.h"

namespace AudioDsp
{

template <Sample T>
class TimeStretcher
{
public:
	static constexpr size_t MAX_CHANNELS = PitchShifter<T>::MAX_CHANNELS;

	static constexpr double MIN_SPEED = 0.25;
	static constexpr double MAX_SPEED = 4.0;

	static constexpr double MIN_WINDOW_MS = 20.0;
	static constexpr double MAX_WINDOW_MS = 250.0;

	static constexpr double AUTO_WINDOW_MS = 30.0;
	static constexpr double AUTO_WINDOW_OCTAVE_MS = 60.0;

	static double GetAutoWindowMs(double speed);

	void Init(double sampleRate);

	void SetSpeed(double speed);
	void SetSemitones(float semitones);
	void SetWindowMs(double windowMs);

	double GetWindowMs() const
	{
		return engine.windowMs;
	}

	double GetSpeed() const
	{
		return engine.speed;
	}

	void SetPosition(double frame);
	double GetPosition() const;

	size_t Process(ChannelView<const T> source, ChannelView<T> output);

private:
	static constexpr double SEARCH_LEAD_MS = 20.0;
	static constexpr int64_t ORIGIN = (int64_t)1 << 24;
	static constexpr size_t RB_CHUNK = 2048;

	double GetAttackDelay() const;
	void ApplyWindowMs(double windowMs);

	PitchShifter<T> engine;
	bool autoWindow = true;
	bool seekPending = true;
	double seekFrame = 0.0;

	std::unique_ptr<RubberBand::RubberBandStretcher> rb;
	double rbSampleRate = 0.0;
	float rbSemitones = 0.0f;
	size_t rbActiveChannels = MAX_CHANNELS;
	double sourceCursor = 0.0;
	double heardFrame = 0.0;
	int64_t startPadRemaining = 0;

	std::array<std::vector<float>, MAX_CHANNELS> rbIn;
	std::array<std::vector<float>, MAX_CHANNELS> rbOut;
	std::array<float*, MAX_CHANNELS> rbInPtrs {};
	std::array<float*, MAX_CHANNELS> rbOutPtrs {};
};

extern template class TimeStretcher<float>;
extern template class TimeStretcher<double>;

}
