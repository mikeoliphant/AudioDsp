#include <cmath>
#include <exception>
#include <new>
#include <stdexcept>
#include <string>

#include "SigDspCAPI.h"
#include "SigDsp/EnvelopeFollower.h"
#include "SigDsp/MagnitudeSpectrum.h"
#include "SigDsp/PitchDetector.h"
#include "SigDsp/PitchShifter.h"
#include "SigDsp/Resampler.h"
#include "SigDsp/TimeStretcher.h"
#include "SigDsp/Internal/Simd.h"

// The handles: each holds the class it stands for

struct SigDspPitchShifterF
{
	SigDsp::PitchShifter<float> Shifter;
};

struct SigDspPitchShifterD
{
	SigDsp::PitchShifter<double> Shifter;
};

struct SigDspPitchDetectorF
{
	SigDsp::PitchDetector<float> Detector;
};

struct SigDspPitchDetectorD
{
	SigDsp::PitchDetector<double> Detector;
};

struct SigDspMagnitudeSpectrumF
{
	SigDsp::MagnitudeSpectrum<float> Spectrum;
};

struct SigDspMagnitudeSpectrumD
{
	SigDsp::MagnitudeSpectrum<double> Spectrum;
};

struct SigDspEnvelopeFollowerF
{
	SigDsp::EnvelopeFollower<float> Follower;
};

struct SigDspEnvelopeFollowerD
{
	SigDsp::EnvelopeFollower<double> Follower;
};

struct SigDspTimeStretcherF
{
	SigDsp::TimeStretcher<float> Stretcher;
};

struct SigDspTimeStretcherD
{
	SigDsp::TimeStretcher<double> Stretcher;
};

// The resampler has no filter until it's initialised: the calls before that do nothing
struct SigDspResamplerF
{
	SigDsp::Resampler<float> Resampler;
	bool Initialized = false;
};

struct SigDspResamplerD
{
	SigDsp::Resampler<double> Resampler;
	bool Initialized = false;
};

// The C peaks have the C++ peaks' layout, so arrays of them pass straight through
static_assert(sizeof(SigDspPitchPeakF) == sizeof(SigDsp::PitchDetector<float>::Peak));
static_assert(sizeof(SigDspPitchPeakD) == sizeof(SigDsp::PitchDetector<double>::Peak));

namespace
{

thread_local std::string lastError;

SigDspResult Fail(SigDspResult result, const char* message)
{
	lastError = message;

	return result;
}

// Runs action (which returns a SigDspResult), turning any exception into a result and a message
template <typename Action>
SigDspResult Guard(Action&& action)
{
	try
	{
		return action();
	}
	catch (const std::bad_alloc&)
	{
		return Fail(SIGDSP_OUT_OF_MEMORY, "Out of memory");
	}
	catch (const std::invalid_argument& exception)
	{
		return Fail(SIGDSP_INVALID_ARGUMENT, exception.what());
	}
	catch (const std::exception& exception)
	{
		return Fail(SIGDSP_ERROR, exception.what());
	}
	catch (...)
	{
		return Fail(SIGDSP_ERROR, "Unknown error");
	}
}

template <typename Handle>
Handle* Create()
{
	Handle* handle = nullptr;

	Guard([&]()
	{
		handle = new Handle();

		return SIGDSP_OK;
	});

	return handle;
}

bool IsValidSampleRate(double sampleRate)
{
	return std::isfinite(sampleRate) && (sampleRate > 0);
}

template <typename Handle>
SigDspResult InitPitchShifter(Handle* shifter, double sampleRate)
{
	if (shifter == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchShifter: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchShifter: the sample rate must be positive");

	return Guard([&]()
	{
		shifter->Shifter.Init(sampleRate);

		return SIGDSP_OK;
	});
}

template <typename Handle>
SigDspResult SetPitchShifterWindow(Handle* shifter, int window)
{
	if (shifter == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchShifter: null handle");

	if ((window < SIGDSP_PITCH_SHIFTER_WINDOW_20MS) || (window > SIGDSP_PITCH_SHIFTER_WINDOW_60MS))
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchShifter: unknown window");

	using Window = typename decltype(shifter->Shifter)::Window;

	shifter->Shifter.SetWindow((Window)window);

	return SIGDSP_OK;
}

template <typename T, typename Handle>
void ProcessPitchShifter(Handle* shifter, const T* const* input, T* const* output, size_t numChannels, size_t numFrames)
{
	if ((shifter == nullptr) || (input == nullptr) || (output == nullptr) || (numChannels == 0) || (numFrames == 0))
		return;

	shifter->Shifter.Process(SigDsp::ChannelView<const T>(input, numChannels, numFrames),
		SigDsp::ChannelView<T>(output, numChannels, numFrames));
}

template <typename Handle>
SigDspResult InitPitchDetector(Handle* detector, double sampleRate, size_t windowSize)
{
	if (detector == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchDetector: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchDetector: the sample rate must be positive");

	if ((windowSize < 4) || (windowSize > ((size_t)1 << 24)))
		return Fail(SIGDSP_INVALID_ARGUMENT, "PitchDetector: the window size must be from 4 to 16777216 samples");

	return Guard([&]()
	{
		detector->Detector.Init(sampleRate, windowSize);

		return SIGDSP_OK;
	});
}

template <typename T, typename Handle>
T DetectPitch(Handle* detector, const T* window, size_t count)
{
	if ((detector == nullptr) || (window == nullptr) || (detector->Detector.GetWindowSize() == 0))
		return T(0);

	if (count < detector->Detector.GetWindowSize())
	{
		Fail(SIGDSP_INVALID_ARGUMENT, "PitchDetector: the window is shorter than the window size");

		return T(0);
	}

	return detector->Detector.DetectPitch(std::span<const T>(window, count));
}

template <typename T, typename Handle, typename CPeak>
size_t DetectPeaks(Handle* detector, const T* window, size_t count, CPeak* peaks, size_t maxPeaks, T minCorrelation,
	double minFrequency)
{
	if ((detector == nullptr) || (window == nullptr) || (peaks == nullptr) || (detector->Detector.GetWindowSize() == 0))
		return 0;

	if (count < detector->Detector.GetWindowSize())
	{
		Fail(SIGDSP_INVALID_ARGUMENT, "PitchDetector: the window is shorter than the window size");

		return 0;
	}

	using Peak = typename SigDsp::PitchDetector<T>::Peak;

	return detector->Detector.DetectPeaks(std::span<const T>(window, count), std::span<Peak>((Peak*)peaks, maxPeaks),
		minCorrelation, minFrequency);
}

template <typename Handle>
SigDspResult InitMagnitudeSpectrum(Handle* spectrum, size_t fftSize, int window)
{
	if (spectrum == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: null handle");

	if ((window != SIGDSP_SPECTRUM_WINDOW_RECTANGULAR) && (window != SIGDSP_SPECTRUM_WINDOW_HANN))
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: unknown window");

	using Window = typename decltype(spectrum->Spectrum)::Window;

	return Guard([&]()
	{
		spectrum->Spectrum.Init(fftSize, (window == SIGDSP_SPECTRUM_WINDOW_HANN) ? Window::Hann : Window::Rectangular);

		return SIGDSP_OK;
	});
}

template <typename T, typename Handle>
SigDspResult ComputeMagnitudeSpectrum(Handle* spectrum, const T* input, size_t inputCount, T* magnitudes,
	size_t magnitudeCount)
{
	if ((spectrum == nullptr) || (input == nullptr) || (magnitudes == nullptr))
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: null argument");

	if (spectrum->Spectrum.GetFftSize() == 0)
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: not initialized");

	if (inputCount < spectrum->Spectrum.GetFftSize())
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: the input is shorter than the FFT size");

	if (magnitudeCount < spectrum->Spectrum.GetNumBins())
		return Fail(SIGDSP_INVALID_ARGUMENT, "MagnitudeSpectrum: the output is shorter than the number of bins");

	spectrum->Spectrum.Compute(std::span<const T>(input, inputCount), std::span<T>(magnitudes, magnitudeCount));

	return SIGDSP_OK;
}

template <typename Handle>
SigDspResult InitEnvelopeFollower(Handle* follower, double sampleRate, double attackMs, double releaseMs, int detection)
{
	if (follower == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "EnvelopeFollower: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(SIGDSP_INVALID_ARGUMENT, "EnvelopeFollower: the sample rate must be positive");

	if (!std::isfinite(attackMs) || !std::isfinite(releaseMs) || (attackMs < 0) || (releaseMs < 0))
		return Fail(SIGDSP_INVALID_ARGUMENT, "EnvelopeFollower: the attack and release times must be 0 or more");

	if ((detection < SIGDSP_ENVELOPE_DETECTION_ABSOLUTE) || (detection > SIGDSP_ENVELOPE_DETECTION_AS_IS))
		return Fail(SIGDSP_INVALID_ARGUMENT, "EnvelopeFollower: unknown detection");

	using Detection = typename decltype(follower->Follower)::Detection;

	follower->Follower.Init(sampleRate, attackMs, releaseMs, (Detection)detection);

	return SIGDSP_OK;
}

template <typename Handle>
SigDspResult InitTimeStretcher(Handle* stretcher, double sampleRate)
{
	if (stretcher == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "TimeStretcher: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(SIGDSP_INVALID_ARGUMENT, "TimeStretcher: the sample rate must be positive");

	return Guard([&]()
	{
		stretcher->Stretcher.Init(sampleRate);

		return SIGDSP_OK;
	});
}

template <typename T, typename Handle>
size_t ProcessTimeStretcher(Handle* stretcher, const T* const* source, size_t sourceFrames, T* const* output,
	size_t numChannels, size_t numFrames)
{
	if ((stretcher == nullptr) || (output == nullptr) || (numChannels == 0) || (numFrames == 0))
		return 0;

	// No source: silence (the stretcher clears the output)
	if (source == nullptr)
		sourceFrames = 0;

	const T* const* channels = (source != nullptr) ? source : output;

	return stretcher->Stretcher.Process(SigDsp::ChannelView<const T>(channels, numChannels, sourceFrames),
		SigDsp::ChannelView<T>(output, numChannels, numFrames));
}

template <typename Handle>
SigDspResult InitResampler(Handle* resampler, double inputRate, double outputRate, size_t maxInputBlock,
	double transitionBand, double attenuationDb, int minimumPhase)
{
	if (resampler == nullptr)
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: null handle");

	if (!IsValidSampleRate(inputRate) || !IsValidSampleRate(outputRate))
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: the sample rates must be positive");

	if (maxInputBlock == 0)
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: the input block must be at least 1 sample");

	return Guard([&]()
	{
		SigDsp::ResamplerOptions options { transitionBand, attenuationDb, minimumPhase != 0 };

		resampler->Resampler.Init(inputRate, outputRate, maxInputBlock, options);
		resampler->Initialized = true;

		return SIGDSP_OK;
	});
}

template <typename T, typename Handle>
SigDspResult ProcessResampler(Handle* resampler, const T* input, size_t inputCount, T* output, size_t outputCapacity,
	size_t* produced)
{
	if (produced != nullptr)
		*produced = 0;

	if ((resampler == nullptr) || (produced == nullptr))
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: null handle or count");

	if (!resampler->Initialized)
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: not initialised");

	if (inputCount == 0)
		return SIGDSP_OK;

	if ((input == nullptr) || (output == nullptr))
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: null buffer");

	if (outputCapacity < resampler->Resampler.GetMaxOutputSamples(inputCount))
		return Fail(SIGDSP_INVALID_ARGUMENT, "Resampler: the output needs room for the max output samples");

	*produced = resampler->Resampler.Process(std::span<const T>(input, inputCount), std::span<T>(output, outputCapacity));

	return SIGDSP_OK;
}

}

extern "C"
{

const char* sigdsp_get_version(void)
{
	return SIGDSP_VERSION;
}

const char* sigdsp_get_instruction_set(void)
{
#if defined(__AVX2__)
	return "avx2";
#elif defined(SIGDSP_SIMD_SSE2)
	return "sse2";
#elif defined(SIGDSP_SIMD_NEON)
	return "neon";
#else
	return "scalar";
#endif
}

const char* sigdsp_get_last_error(void)
{
	return lastError.c_str();
}

// Each class's functions, for one sample type

#define SIGDSP_PITCH_SHIFTER(SUFFIX, T, HANDLE) \
	HANDLE* sigdsp_pitchshifter_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_pitchshifter_destroy_##SUFFIX(HANDLE* shifter) \
	{ \
		delete shifter; \
	} \
	\
	SigDspResult sigdsp_pitchshifter_init_##SUFFIX(HANDLE* shifter, double sampleRate) \
	{ \
		return InitPitchShifter(shifter, sampleRate); \
	} \
	\
	void sigdsp_pitchshifter_reset_##SUFFIX(HANDLE* shifter) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.Reset(); \
	} \
	\
	void sigdsp_pitchshifter_set_semitones_##SUFFIX(HANDLE* shifter, float semitones) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.SetSemitones(semitones); \
	} \
	\
	SigDspResult sigdsp_pitchshifter_set_window_##SUFFIX(HANDLE* shifter, int window) \
	{ \
		return SetPitchShifterWindow(shifter, window); \
	} \
	\
	void sigdsp_pitchshifter_set_mix_##SUFFIX(HANDLE* shifter, float mix) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.SetMix(mix); \
	} \
	\
	size_t sigdsp_pitchshifter_get_latency_samples_##SUFFIX(const HANDLE* shifter) \
	{ \
		return (shifter != nullptr) ? shifter->Shifter.GetLatencySamples() : 0; \
	} \
	\
	void sigdsp_pitchshifter_process_##SUFFIX(HANDLE* shifter, const T* const* input, T* const* output, \
		size_t numChannels, size_t numFrames) \
	{ \
		ProcessPitchShifter<T>(shifter, input, output, numChannels, numFrames); \
	}

#define SIGDSP_PITCH_DETECTOR(SUFFIX, T, HANDLE, PEAK) \
	HANDLE* sigdsp_pitchdetector_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_pitchdetector_destroy_##SUFFIX(HANDLE* detector) \
	{ \
		delete detector; \
	} \
	\
	SigDspResult sigdsp_pitchdetector_init_##SUFFIX(HANDLE* detector, double sampleRate, size_t windowSize) \
	{ \
		return InitPitchDetector(detector, sampleRate, windowSize); \
	} \
	\
	size_t sigdsp_pitchdetector_get_window_size_##SUFFIX(const HANDLE* detector) \
	{ \
		return (detector != nullptr) ? detector->Detector.GetWindowSize() : 0; \
	} \
	\
	T sigdsp_pitchdetector_detect_pitch_##SUFFIX(HANDLE* detector, const T* window, size_t count) \
	{ \
		return DetectPitch<T>(detector, window, count); \
	} \
	\
	size_t sigdsp_pitchdetector_detect_peaks_##SUFFIX(HANDLE* detector, const T* window, size_t count, PEAK* peaks, \
		size_t maxPeaks, T minCorrelation, double minFrequency) \
	{ \
		return DetectPeaks<T>(detector, window, count, peaks, maxPeaks, minCorrelation, minFrequency); \
	}

SIGDSP_PITCH_SHIFTER(f, float, SigDspPitchShifterF)
SIGDSP_PITCH_SHIFTER(d, double, SigDspPitchShifterD)

SIGDSP_PITCH_DETECTOR(f, float, SigDspPitchDetectorF, SigDspPitchPeakF)
SIGDSP_PITCH_DETECTOR(d, double, SigDspPitchDetectorD, SigDspPitchPeakD)

#define SIGDSP_MAGNITUDE_SPECTRUM(SUFFIX, T, HANDLE) \
	HANDLE* sigdsp_magnitudespectrum_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_magnitudespectrum_destroy_##SUFFIX(HANDLE* spectrum) \
	{ \
		delete spectrum; \
	} \
	\
	SigDspResult sigdsp_magnitudespectrum_init_##SUFFIX(HANDLE* spectrum, size_t fftSize, int window) \
	{ \
		return InitMagnitudeSpectrum(spectrum, fftSize, window); \
	} \
	\
	size_t sigdsp_magnitudespectrum_get_fft_size_##SUFFIX(const HANDLE* spectrum) \
	{ \
		return (spectrum != nullptr) ? spectrum->Spectrum.GetFftSize() : 0; \
	} \
	\
	size_t sigdsp_magnitudespectrum_get_num_bins_##SUFFIX(const HANDLE* spectrum) \
	{ \
		return (spectrum != nullptr) ? spectrum->Spectrum.GetNumBins() : 0; \
	} \
	\
	SigDspResult sigdsp_magnitudespectrum_compute_##SUFFIX(HANDLE* spectrum, const T* input, size_t inputCount, \
		T* magnitudes, size_t magnitudeCount) \
	{ \
		return ComputeMagnitudeSpectrum<T>(spectrum, input, inputCount, magnitudes, magnitudeCount); \
	}

SIGDSP_MAGNITUDE_SPECTRUM(f, float, SigDspMagnitudeSpectrumF)
SIGDSP_MAGNITUDE_SPECTRUM(d, double, SigDspMagnitudeSpectrumD)

#define SIGDSP_ENVELOPE_FOLLOWER(SUFFIX, T, HANDLE) \
	HANDLE* sigdsp_envelopefollower_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_envelopefollower_destroy_##SUFFIX(HANDLE* follower) \
	{ \
		delete follower; \
	} \
	\
	SigDspResult sigdsp_envelopefollower_init_##SUFFIX(HANDLE* follower, double sampleRate, double attackMs, \
		double releaseMs, int detection) \
	{ \
		return InitEnvelopeFollower(follower, sampleRate, attackMs, releaseMs, detection); \
	} \
	\
	void sigdsp_envelopefollower_reset_##SUFFIX(HANDLE* follower, T value) \
	{ \
		if (follower != nullptr) \
			follower->Follower.Reset(value); \
	} \
	\
	T sigdsp_envelopefollower_get_value_##SUFFIX(const HANDLE* follower) \
	{ \
		return (follower != nullptr) ? follower->Follower.GetValue() : T(0); \
	} \
	\
	T sigdsp_envelopefollower_process_##SUFFIX(HANDLE* follower, const T* input, size_t count) \
	{ \
		if (follower == nullptr) \
			return T(0); \
		\
		if ((input == nullptr) || (count == 0)) \
			return follower->Follower.GetValue(); \
		\
		return follower->Follower.Process(std::span<const T>(input, count)); \
	} \
	\
	void sigdsp_envelopefollower_process_envelope_##SUFFIX(HANDLE* follower, const T* input, T* envelope, size_t count) \
	{ \
		if ((follower == nullptr) || (input == nullptr) || (envelope == nullptr) || (count == 0)) \
			return; \
		\
		follower->Follower.ProcessEnvelope(std::span<const T>(input, count), std::span<T>(envelope, count)); \
	}

SIGDSP_ENVELOPE_FOLLOWER(f, float, SigDspEnvelopeFollowerF)
SIGDSP_ENVELOPE_FOLLOWER(d, double, SigDspEnvelopeFollowerD)

#define SIGDSP_TIME_STRETCHER(SUFFIX, T, HANDLE) \
	HANDLE* sigdsp_timestretcher_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_timestretcher_destroy_##SUFFIX(HANDLE* stretcher) \
	{ \
		delete stretcher; \
	} \
	\
	SigDspResult sigdsp_timestretcher_init_##SUFFIX(HANDLE* stretcher, double sampleRate) \
	{ \
		return InitTimeStretcher(stretcher, sampleRate); \
	} \
	\
	void sigdsp_timestretcher_set_speed_##SUFFIX(HANDLE* stretcher, double speed) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(speed)) \
			stretcher->Stretcher.SetSpeed(speed); \
	} \
	\
	double sigdsp_timestretcher_get_speed_##SUFFIX(const HANDLE* stretcher) \
	{ \
		return (stretcher != nullptr) ? stretcher->Stretcher.GetSpeed() : 1.0; \
	} \
	\
	void sigdsp_timestretcher_set_semitones_##SUFFIX(HANDLE* stretcher, float semitones) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(semitones)) \
			stretcher->Stretcher.SetSemitones(semitones); \
	} \
	\
	void sigdsp_timestretcher_set_window_ms_##SUFFIX(HANDLE* stretcher, double windowMs) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(windowMs)) \
			stretcher->Stretcher.SetWindowMs(windowMs); \
	} \
	\
	void sigdsp_timestretcher_set_position_##SUFFIX(HANDLE* stretcher, double frame) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(frame)) \
			stretcher->Stretcher.SetPosition(frame); \
	} \
	\
	double sigdsp_timestretcher_get_position_##SUFFIX(const HANDLE* stretcher) \
	{ \
		return (stretcher != nullptr) ? stretcher->Stretcher.GetPosition() : 0.0; \
	} \
	\
	size_t sigdsp_timestretcher_process_##SUFFIX(HANDLE* stretcher, const T* const* source, size_t sourceFrames, \
		T* const* output, size_t numChannels, size_t numFrames) \
	{ \
		return ProcessTimeStretcher<T>(stretcher, source, sourceFrames, output, numChannels, numFrames); \
	}

SIGDSP_TIME_STRETCHER(f, float, SigDspTimeStretcherF)
SIGDSP_TIME_STRETCHER(d, double, SigDspTimeStretcherD)

#define SIGDSP_RESAMPLER(SUFFIX, T, HANDLE) \
	HANDLE* sigdsp_resampler_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void sigdsp_resampler_destroy_##SUFFIX(HANDLE* resampler) \
	{ \
		delete resampler; \
	} \
	\
	SigDspResult sigdsp_resampler_init_##SUFFIX(HANDLE* resampler, double inputRate, double outputRate, \
		size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase) \
	{ \
		return InitResampler(resampler, inputRate, outputRate, maxInputBlock, transitionBand, attenuationDb, \
			minimumPhase); \
	} \
	\
	void sigdsp_resampler_reset_##SUFFIX(HANDLE* resampler) \
	{ \
		if ((resampler != nullptr) && resampler->Initialized) \
			resampler->Resampler.Reset(); \
	} \
	\
	size_t sigdsp_resampler_get_max_output_samples_##SUFFIX(const HANDLE* resampler, size_t inputCount) \
	{ \
		return ((resampler != nullptr) && resampler->Initialized) ? \
			resampler->Resampler.GetMaxOutputSamples(inputCount) : 0; \
	} \
	\
	double sigdsp_resampler_get_latency_samples_##SUFFIX(const HANDLE* resampler) \
	{ \
		return ((resampler != nullptr) && resampler->Initialized) ? resampler->Resampler.GetLatencySamples() : 0.0; \
	} \
	\
	SigDspResult sigdsp_resampler_process_##SUFFIX(HANDLE* resampler, const T* input, size_t inputCount, T* output, \
		size_t outputCapacity, size_t* produced) \
	{ \
		return ProcessResampler<T>(resampler, input, inputCount, output, outputCapacity, produced); \
	}

SIGDSP_RESAMPLER(f, float, SigDspResamplerF)
SIGDSP_RESAMPLER(d, double, SigDspResamplerD)

}
