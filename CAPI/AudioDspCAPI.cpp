#include <algorithm>
#include <cmath>
#include <complex>
#include <exception>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "AudioDspCAPI.h"
#include "AudioDsp/Convolution.h"
#include "AudioDsp/EnvelopeFollower.h"
#include "AudioDsp/MagnitudeSpectrum.h"
#include "AudioDsp/PitchDetector.h"
#include "AudioDsp/PitchShifter.h"
#include "AudioDsp/RealFFT.h"
#include "AudioDsp/Resampler.h"
#include "AudioDsp/TimeStretcher.h"
#include "AudioDsp/Worker.h"
#include "AudioDsp/Internal/Simd.h"

// The handles: each holds the class it stands for

struct AudioDspPitchShifterF
{
	AudioDsp::PitchShifter<float> Shifter;
};

struct AudioDspPitchShifterD
{
	AudioDsp::PitchShifter<double> Shifter;
};

struct AudioDspPitchDetectorF
{
	AudioDsp::PitchDetector<float> Detector;
};

struct AudioDspPitchDetectorD
{
	AudioDsp::PitchDetector<double> Detector;
};

// With the aligned buffers RealFFT needs
struct AudioDspRealFFTF
{
	AudioDsp::RealFFT<float> FFT;
	AudioDsp::AlignedVector<float> Time;
	AudioDsp::AlignedVector<std::complex<float>> Spectrum;
};

struct AudioDspRealFFTD
{
	AudioDsp::RealFFT<double> FFT;
	AudioDsp::AlignedVector<double> Time;
	AudioDsp::AlignedVector<std::complex<double>> Spectrum;
};

struct AudioDspMagnitudeSpectrumF
{
	AudioDsp::MagnitudeSpectrum<float> Spectrum;
};

struct AudioDspMagnitudeSpectrumD
{
	AudioDsp::MagnitudeSpectrum<double> Spectrum;
};

struct AudioDspEnvelopeFollowerF
{
	AudioDsp::EnvelopeFollower<float> Follower;
};

struct AudioDspEnvelopeFollowerD
{
	AudioDsp::EnvelopeFollower<double> Follower;
};

struct AudioDspTimeStretcherF
{
	AudioDsp::TimeStretcher<float> Stretcher;
};

struct AudioDspTimeStretcherD
{
	AudioDsp::TimeStretcher<double> Stretcher;
};

// The resampler has no filter until it's initialised: the calls before that do nothing
struct AudioDspResamplerF
{
	AudioDsp::Resampler<float> Resampler;
	bool Initialized = false;
};

struct AudioDspResamplerD
{
	AudioDsp::Resampler<double> Resampler;
	bool Initialized = false;
};

struct AudioDspRateAdapterF
{
	AudioDsp::RateAdapter<float> Adapter;
	size_t MaxBlock = 0;		// 0: not initialized

	// What the last to_inner took and gave, for from_inner
	bool HaveInner = false;
	size_t InputCount = 0;
	size_t InnerCount = 0;
};

struct AudioDspConvolutionKernelF
{
	std::shared_ptr<const AudioDsp::ConvolutionKernel<float>> Kernel;
};

struct AudioDspConvolverF
{
	AudioDsp::Convolver<float> Convolver;
};

struct AudioDspRateAdapterD
{
	AudioDsp::RateAdapter<double> Adapter;
	size_t MaxBlock = 0;		// 0: not initialized

	// What the last to_inner took and gave, for from_inner
	bool HaveInner = false;
	size_t InputCount = 0;
	size_t InnerCount = 0;
};

struct AudioDspConvolutionKernelD
{
	std::shared_ptr<const AudioDsp::ConvolutionKernel<double>> Kernel;
};

struct AudioDspConvolverD
{
	AudioDsp::Convolver<double> Convolver;
};

// The C peaks have the C++ peaks' layout, so arrays of them pass straight through
static_assert(sizeof(AudioDspPitchPeakF) == sizeof(AudioDsp::PitchDetector<float>::Peak));
static_assert(sizeof(AudioDspPitchPeakD) == sizeof(AudioDsp::PitchDetector<double>::Peak));

namespace
{

thread_local std::string lastError;

AudioDspResult Fail(AudioDspResult result, const char* message)
{
	lastError = message;

	return result;
}

// Runs action (which returns a AudioDspResult), turning any exception into a result and a message
template <typename Action>
AudioDspResult Guard(Action&& action)
{
	try
	{
		return action();
	}
	catch (const std::bad_alloc&)
	{
		return Fail(AUDIODSP_OUT_OF_MEMORY, "Out of memory");
	}
	catch (const std::invalid_argument& exception)
	{
		return Fail(AUDIODSP_INVALID_ARGUMENT, exception.what());
	}
	catch (const std::exception& exception)
	{
		return Fail(AUDIODSP_ERROR, exception.what());
	}
	catch (...)
	{
		return Fail(AUDIODSP_ERROR, "Unknown error");
	}
}

template <typename Handle>
Handle* Create()
{
	Handle* handle = nullptr;

	Guard([&]()
	{
		handle = new Handle();

		return AUDIODSP_OK;
	});

	return handle;
}

bool IsValidSampleRate(double sampleRate)
{
	return std::isfinite(sampleRate) && (sampleRate > 0);
}

template <typename Handle>
AudioDspResult InitPitchShifter(Handle* shifter, double sampleRate)
{
	if (shifter == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchShifter: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchShifter: the sample rate must be positive");

	return Guard([&]()
	{
		shifter->Shifter.Init(sampleRate);

		return AUDIODSP_OK;
	});
}

template <typename Handle>
AudioDspResult SetPitchShifterWindow(Handle* shifter, int window)
{
	if (shifter == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchShifter: null handle");

	if ((window < AUDIODSP_PITCH_SHIFTER_WINDOW_20MS) || (window > AUDIODSP_PITCH_SHIFTER_WINDOW_60MS))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchShifter: unknown window");

	using Window = typename decltype(shifter->Shifter)::Window;

	shifter->Shifter.SetWindow((Window)window);

	return AUDIODSP_OK;
}

template <typename T, typename Handle>
void ProcessPitchShifter(Handle* shifter, const T* const* input, T* const* output, size_t numChannels, size_t numFrames)
{
	if ((shifter == nullptr) || (input == nullptr) || (output == nullptr) || (numChannels == 0) || (numFrames == 0))
		return;

	shifter->Shifter.Process(AudioDsp::ChannelView<const T>(input, numChannels, numFrames),
		AudioDsp::ChannelView<T>(output, numChannels, numFrames));
}

template <typename Handle>
AudioDspResult InitPitchDetector(Handle* detector, double sampleRate, size_t windowSize)
{
	if (detector == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchDetector: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchDetector: the sample rate must be positive");

	if ((windowSize < 4) || (windowSize > ((size_t)1 << 24)))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "PitchDetector: the window size must be from 4 to 16777216 samples");

	return Guard([&]()
	{
		detector->Detector.Init(sampleRate, windowSize);

		return AUDIODSP_OK;
	});
}

template <typename T, typename Handle>
T DetectPitch(Handle* detector, const T* window, size_t count)
{
	if ((detector == nullptr) || (window == nullptr) || (detector->Detector.GetWindowSize() == 0))
		return T(0);

	if (count < detector->Detector.GetWindowSize())
	{
		Fail(AUDIODSP_INVALID_ARGUMENT, "PitchDetector: the window is shorter than the window size");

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
		Fail(AUDIODSP_INVALID_ARGUMENT, "PitchDetector: the window is shorter than the window size");

		return 0;
	}

	using Peak = typename AudioDsp::PitchDetector<T>::Peak;

	return detector->Detector.DetectPeaks(std::span<const T>(window, count), std::span<Peak>((Peak*)peaks, maxPeaks),
		minCorrelation, minFrequency);
}

template <typename T>
AudioDspResult ResampleAll(const T* input, size_t inputCount, double inputRate, double outputRate,
	const AudioDsp::ResamplerOptions& options, T* output, size_t outputCapacity)
{
	if (!IsValidSampleRate(inputRate) || !IsValidSampleRate(outputRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resample: the sample rates must be positive");

	if (inputCount == 0)
		return AUDIODSP_OK;

	if ((input == nullptr) || (output == nullptr))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resample: null buffer");

	return Guard([&]()
	{
		if (outputCapacity < AudioDsp::GetResampledLength(inputCount, inputRate, outputRate))
			throw std::invalid_argument("Resample: the output is shorter than the resampled length");

		std::vector<T> resampled = AudioDsp::Resample<T>(std::span<const T>(input, inputCount), inputRate, outputRate, options);

		std::copy(resampled.begin(), resampled.end(), output);

		return AUDIODSP_OK;
	});
}

template <typename Handle>
AudioDspResult InitRateAdapter(Handle* adapter, double outerRate, double innerRate, size_t maxBlock,
	const AudioDsp::ResamplerOptions& options)
{
	if (adapter == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: null handle");

	if (!IsValidSampleRate(outerRate) || !IsValidSampleRate(innerRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: the sample rates must be positive");

	if (maxBlock == 0)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: the block must be at least 1 sample");

	// Unusable if this fails part of the way
	adapter->MaxBlock = 0;
	adapter->HaveInner = false;

	return Guard([&]()
	{
		adapter->Adapter.Init(outerRate, innerRate, maxBlock, options);
		adapter->MaxBlock = maxBlock;

		return AUDIODSP_OK;
	});
}

template <typename T, typename Handle>
AudioDspResult RateAdapterToInner(Handle* adapter, const T* input, size_t inputCount, T** inner, size_t* innerCount)
{
	if ((adapter == nullptr) || (inner == nullptr) || (innerCount == nullptr) || ((input == nullptr) && (inputCount > 0)))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: null argument");

	*inner = nullptr;
	*innerCount = 0;

	if (adapter->MaxBlock == 0)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: not initialized");

	if (inputCount > adapter->MaxBlock)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: the input is longer than the largest block");

	if (adapter->HaveInner)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: the last block hasn't been converted back");

	std::span<T> converted = adapter->Adapter.ToInner(std::span<const T>(input, inputCount));

	adapter->HaveInner = true;
	adapter->InputCount = inputCount;
	adapter->InnerCount = converted.size();

	*inner = converted.data();
	*innerCount = converted.size();

	return AUDIODSP_OK;
}

template <typename T, typename Handle>
AudioDspResult RateAdapterFromInner(Handle* adapter, const T* inner, size_t innerCount, T* output, size_t outputCount)
{
	if ((adapter == nullptr) || ((inner == nullptr) && (innerCount > 0)) || ((output == nullptr) && (outputCount > 0)))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: null argument");

	if (!adapter->HaveInner)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: no block has been converted to the inner rate");

	if ((innerCount != adapter->InnerCount) || (outputCount != adapter->InputCount))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RateAdapter: not the lengths of the block converted to the inner rate");

	adapter->Adapter.FromInner(std::span<const T>(inner, innerCount), std::span<T>(output, outputCount));
	adapter->HaveInner = false;

	return AUDIODSP_OK;
}

template <typename T, typename Handle>
AudioDspResult InitConvolutionKernel(Handle* kernel, const T* impulse, size_t impulseCount,
	const AudioDsp::ConvolutionOptions& options)
{
	if ((kernel == nullptr) || ((impulse == nullptr) && (impulseCount > 0)))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "ConvolutionKernel: null argument");

	return Guard([&]()
	{
		kernel->Kernel = AudioDsp::ConvolutionKernel<T>::Create(std::span<const T>(impulse, impulseCount), options);

		return AUDIODSP_OK;
	});
}

template <typename Handle, typename KernelHandle>
AudioDspResult SetConvolverKernel(Handle* convolver, const KernelHandle* kernel)
{
	if (convolver == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Convolver: null handle");

	return Guard([&]()
	{
		convolver->Convolver.SetKernel((kernel != nullptr) ? kernel->Kernel : nullptr);

		return AUDIODSP_OK;
	});
}

template <typename Handle>
AudioDspResult SetConvolverUseWorker(Handle* convolver, bool useWorker)
{
	if (convolver == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Convolver: null handle");

	return Guard([&]()
	{
		std::shared_ptr<AudioDsp::JobScheduler> scheduler;

		if (useWorker)
			scheduler = AudioDsp::Worker::GetShared();

		convolver->Convolver.SetScheduler(std::move(scheduler));

		return AUDIODSP_OK;
	});
}

template <typename Handle>
AudioDspResult InitRealFFT(Handle* fft, size_t size)
{
	if (fft == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "RealFFT: null handle");

	return Guard([&]()
	{
		if (!fft->FFT.IsValidSize(size))
			throw std::invalid_argument("RealFFT size must be 2^a * 3^b * 5^c, with a >= 5");

		// The buffers first, so that running out of memory leaves the handle as it was
		decltype(fft->Time) time(size);
		decltype(fft->Spectrum) spectrum((size / 2) + 1);

		fft->FFT.Init(size);

		fft->Time = std::move(time);
		fft->Spectrum = std::move(spectrum);

		return AUDIODSP_OK;
	});
}

// What's wrong with a transform's arguments, or null
template <typename Handle>
const char* CheckRealFFT(const Handle* fft, const void* time, size_t timeCount, const void* spectrum, size_t binCount)
{
	if ((fft == nullptr) || (time == nullptr) || (spectrum == nullptr))
		return "RealFFT: null argument";

	if (fft->FFT.GetSize() == 0)
		return "RealFFT: not initialized";

	if (timeCount < fft->FFT.GetSize())
		return "RealFFT: fewer samples than the FFT size";

	if (binCount < fft->FFT.GetNumBins())
		return "RealFFT: the spectrum is shorter than the number of bins";

	return nullptr;
}

template <typename T, typename Handle>
AudioDspResult ForwardRealFFT(Handle* fft, const T* time, size_t timeCount, T* spectrum, size_t binCount)
{
	if (const char* problem = CheckRealFFT(fft, time, timeCount, spectrum, binCount))
		return Fail(AUDIODSP_INVALID_ARGUMENT, problem);

	std::copy_n(time, fft->Time.size(), fft->Time.data());

	fft->FFT.Forward(fft->Time, fft->Spectrum);

	std::copy_n(reinterpret_cast<const T*>(fft->Spectrum.data()), fft->Spectrum.size() * 2, spectrum);

	return AUDIODSP_OK;
}

template <typename T, typename Handle>
AudioDspResult InverseRealFFT(Handle* fft, const T* spectrum, size_t binCount, T* time, size_t timeCount)
{
	if (const char* problem = CheckRealFFT(fft, time, timeCount, spectrum, binCount))
		return Fail(AUDIODSP_INVALID_ARGUMENT, problem);

	std::copy_n(spectrum, fft->Spectrum.size() * 2, reinterpret_cast<T*>(fft->Spectrum.data()));

	fft->FFT.Inverse(fft->Spectrum, fft->Time);

	std::copy_n(fft->Time.data(), fft->Time.size(), time);

	return AUDIODSP_OK;
}

template <typename Handle>
AudioDspResult InitMagnitudeSpectrum(Handle* spectrum, size_t fftSize, int window)
{
	if (spectrum == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: null handle");

	if ((window != AUDIODSP_SPECTRUM_WINDOW_RECTANGULAR) && (window != AUDIODSP_SPECTRUM_WINDOW_HANN))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: unknown window");

	using Window = typename decltype(spectrum->Spectrum)::Window;

	return Guard([&]()
	{
		spectrum->Spectrum.Init(fftSize, (window == AUDIODSP_SPECTRUM_WINDOW_HANN) ? Window::Hann : Window::Rectangular);

		return AUDIODSP_OK;
	});
}

template <typename T, typename Handle>
AudioDspResult ComputeMagnitudeSpectrum(Handle* spectrum, const T* input, size_t inputCount, T* magnitudes,
	size_t magnitudeCount)
{
	if ((spectrum == nullptr) || (input == nullptr) || (magnitudes == nullptr))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: null argument");

	if (spectrum->Spectrum.GetFftSize() == 0)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: not initialized");

	if (inputCount < spectrum->Spectrum.GetFftSize())
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: the input is shorter than the FFT size");

	if (magnitudeCount < spectrum->Spectrum.GetNumBins())
		return Fail(AUDIODSP_INVALID_ARGUMENT, "MagnitudeSpectrum: the output is shorter than the number of bins");

	spectrum->Spectrum.Compute(std::span<const T>(input, inputCount), std::span<T>(magnitudes, magnitudeCount));

	return AUDIODSP_OK;
}

template <typename Handle>
AudioDspResult InitEnvelopeFollower(Handle* follower, double sampleRate, double attackMs, double releaseMs, int detection)
{
	if (follower == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "EnvelopeFollower: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "EnvelopeFollower: the sample rate must be positive");

	if (!std::isfinite(attackMs) || !std::isfinite(releaseMs) || (attackMs < 0) || (releaseMs < 0))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "EnvelopeFollower: the attack and release times must be 0 or more");

	if ((detection < AUDIODSP_ENVELOPE_DETECTION_ABSOLUTE) || (detection > AUDIODSP_ENVELOPE_DETECTION_AS_IS))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "EnvelopeFollower: unknown detection");

	using Detection = typename decltype(follower->Follower)::Detection;

	follower->Follower.Init(sampleRate, attackMs, releaseMs, (Detection)detection);

	return AUDIODSP_OK;
}

template <typename Handle>
AudioDspResult InitTimeStretcher(Handle* stretcher, double sampleRate)
{
	if (stretcher == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "TimeStretcher: null handle");

	if (!IsValidSampleRate(sampleRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "TimeStretcher: the sample rate must be positive");

	return Guard([&]()
	{
		stretcher->Stretcher.Init(sampleRate);

		return AUDIODSP_OK;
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

	return stretcher->Stretcher.Process(AudioDsp::ChannelView<const T>(channels, numChannels, sourceFrames),
		AudioDsp::ChannelView<T>(output, numChannels, numFrames));
}

template <typename Handle>
AudioDspResult InitResampler(Handle* resampler, double inputRate, double outputRate, size_t maxInputBlock,
	double transitionBand, double attenuationDb, int minimumPhase)
{
	if (resampler == nullptr)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: null handle");

	if (!IsValidSampleRate(inputRate) || !IsValidSampleRate(outputRate))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: the sample rates must be positive");

	if (maxInputBlock == 0)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: the input block must be at least 1 sample");

	return Guard([&]()
	{
		AudioDsp::ResamplerOptions options { transitionBand, attenuationDb, minimumPhase != 0 };

		resampler->Resampler.Init(inputRate, outputRate, maxInputBlock, options);
		resampler->Initialized = true;

		return AUDIODSP_OK;
	});
}

template <typename T, typename Handle>
AudioDspResult ProcessResampler(Handle* resampler, const T* input, size_t inputCount, T* output, size_t outputCapacity,
	size_t* produced)
{
	if (produced != nullptr)
		*produced = 0;

	if ((resampler == nullptr) || (produced == nullptr))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: null handle or count");

	if (!resampler->Initialized)
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: not initialised");

	if (inputCount == 0)
		return AUDIODSP_OK;

	if ((input == nullptr) || (output == nullptr))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: null buffer");

	if (outputCapacity < resampler->Resampler.GetMaxOutputSamples(inputCount))
		return Fail(AUDIODSP_INVALID_ARGUMENT, "Resampler: the output needs room for the max output samples");

	*produced = resampler->Resampler.Process(std::span<const T>(input, inputCount), std::span<T>(output, outputCapacity));

	return AUDIODSP_OK;
}

}

extern "C"
{

const char* audiodsp_get_version(void)
{
	return AUDIODSP_VERSION;
}

const char* audiodsp_get_instruction_set(void)
{
#if defined(__AVX2__)
	return "avx2";
#elif defined(AUDIODSP_SIMD_SSE2)
	return "sse2";
#elif defined(AUDIODSP_SIMD_NEON)
	return "neon";
#else
	return "scalar";
#endif
}

const char* audiodsp_get_last_error(void)
{
	return lastError.c_str();
}

// Each class's functions, for one sample type

#define AUDIODSP_PITCH_SHIFTER(SUFFIX, T, HANDLE) \
	HANDLE* audiodsp_pitchshifter_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_pitchshifter_destroy_##SUFFIX(HANDLE* shifter) \
	{ \
		delete shifter; \
	} \
	\
	AudioDspResult audiodsp_pitchshifter_init_##SUFFIX(HANDLE* shifter, double sampleRate) \
	{ \
		return InitPitchShifter(shifter, sampleRate); \
	} \
	\
	void audiodsp_pitchshifter_reset_##SUFFIX(HANDLE* shifter) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.Reset(); \
	} \
	\
	void audiodsp_pitchshifter_set_semitones_##SUFFIX(HANDLE* shifter, float semitones) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.SetSemitones(semitones); \
	} \
	\
	AudioDspResult audiodsp_pitchshifter_set_window_##SUFFIX(HANDLE* shifter, int window) \
	{ \
		return SetPitchShifterWindow(shifter, window); \
	} \
	\
	void audiodsp_pitchshifter_set_mix_##SUFFIX(HANDLE* shifter, float mix) \
	{ \
		if (shifter != nullptr) \
			shifter->Shifter.SetMix(mix); \
	} \
	\
	size_t audiodsp_pitchshifter_get_latency_samples_##SUFFIX(const HANDLE* shifter) \
	{ \
		return (shifter != nullptr) ? shifter->Shifter.GetLatencySamples() : 0; \
	} \
	\
	void audiodsp_pitchshifter_process_##SUFFIX(HANDLE* shifter, const T* const* input, T* const* output, \
		size_t numChannels, size_t numFrames) \
	{ \
		ProcessPitchShifter<T>(shifter, input, output, numChannels, numFrames); \
	}

#define AUDIODSP_PITCH_DETECTOR(SUFFIX, T, HANDLE, PEAK) \
	HANDLE* audiodsp_pitchdetector_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_pitchdetector_destroy_##SUFFIX(HANDLE* detector) \
	{ \
		delete detector; \
	} \
	\
	AudioDspResult audiodsp_pitchdetector_init_##SUFFIX(HANDLE* detector, double sampleRate, size_t windowSize) \
	{ \
		return InitPitchDetector(detector, sampleRate, windowSize); \
	} \
	\
	size_t audiodsp_pitchdetector_get_window_size_##SUFFIX(const HANDLE* detector) \
	{ \
		return (detector != nullptr) ? detector->Detector.GetWindowSize() : 0; \
	} \
	\
	T audiodsp_pitchdetector_detect_pitch_##SUFFIX(HANDLE* detector, const T* window, size_t count) \
	{ \
		return DetectPitch<T>(detector, window, count); \
	} \
	\
	size_t audiodsp_pitchdetector_detect_peaks_##SUFFIX(HANDLE* detector, const T* window, size_t count, PEAK* peaks, \
		size_t maxPeaks, T minCorrelation, double minFrequency) \
	{ \
		return DetectPeaks<T>(detector, window, count, peaks, maxPeaks, minCorrelation, minFrequency); \
	}

AUDIODSP_PITCH_SHIFTER(f, float, AudioDspPitchShifterF)
AUDIODSP_PITCH_SHIFTER(d, double, AudioDspPitchShifterD)

AUDIODSP_PITCH_DETECTOR(f, float, AudioDspPitchDetectorF, AudioDspPitchPeakF)
AUDIODSP_PITCH_DETECTOR(d, double, AudioDspPitchDetectorD, AudioDspPitchPeakD)

#define AUDIODSP_REAL_FFT(SUFFIX, T, HANDLE) \
	int audiodsp_realfft_is_valid_size_##SUFFIX(size_t size) \
	{ \
		return AudioDsp::RealFFT<T>::IsValidSize(size) ? 1 : 0; \
	} \
	\
	HANDLE* audiodsp_realfft_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_realfft_destroy_##SUFFIX(HANDLE* fft) \
	{ \
		delete fft; \
	} \
	\
	AudioDspResult audiodsp_realfft_init_##SUFFIX(HANDLE* fft, size_t size) \
	{ \
		return InitRealFFT(fft, size); \
	} \
	\
	size_t audiodsp_realfft_get_size_##SUFFIX(const HANDLE* fft) \
	{ \
		return (fft != nullptr) ? fft->FFT.GetSize() : 0; \
	} \
	\
	size_t audiodsp_realfft_get_num_bins_##SUFFIX(const HANDLE* fft) \
	{ \
		return ((fft != nullptr) && (fft->FFT.GetSize() != 0)) ? fft->FFT.GetNumBins() : 0; \
	} \
	\
	AudioDspResult audiodsp_realfft_forward_##SUFFIX(HANDLE* fft, const T* time, size_t timeCount, T* spectrum, \
		size_t binCount) \
	{ \
		return ForwardRealFFT<T>(fft, time, timeCount, spectrum, binCount); \
	} \
	\
	AudioDspResult audiodsp_realfft_inverse_##SUFFIX(HANDLE* fft, const T* spectrum, size_t binCount, T* time, \
		size_t timeCount) \
	{ \
		return InverseRealFFT<T>(fft, spectrum, binCount, time, timeCount); \
	}

AUDIODSP_REAL_FFT(f, float, AudioDspRealFFTF)
AUDIODSP_REAL_FFT(d, double, AudioDspRealFFTD)

#define AUDIODSP_MAGNITUDE_SPECTRUM(SUFFIX, T, HANDLE) \
	HANDLE* audiodsp_magnitudespectrum_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_magnitudespectrum_destroy_##SUFFIX(HANDLE* spectrum) \
	{ \
		delete spectrum; \
	} \
	\
	AudioDspResult audiodsp_magnitudespectrum_init_##SUFFIX(HANDLE* spectrum, size_t fftSize, int window) \
	{ \
		return InitMagnitudeSpectrum(spectrum, fftSize, window); \
	} \
	\
	size_t audiodsp_magnitudespectrum_get_fft_size_##SUFFIX(const HANDLE* spectrum) \
	{ \
		return (spectrum != nullptr) ? spectrum->Spectrum.GetFftSize() : 0; \
	} \
	\
	size_t audiodsp_magnitudespectrum_get_num_bins_##SUFFIX(const HANDLE* spectrum) \
	{ \
		return (spectrum != nullptr) ? spectrum->Spectrum.GetNumBins() : 0; \
	} \
	\
	AudioDspResult audiodsp_magnitudespectrum_compute_##SUFFIX(HANDLE* spectrum, const T* input, size_t inputCount, \
		T* magnitudes, size_t magnitudeCount) \
	{ \
		return ComputeMagnitudeSpectrum<T>(spectrum, input, inputCount, magnitudes, magnitudeCount); \
	}

AUDIODSP_MAGNITUDE_SPECTRUM(f, float, AudioDspMagnitudeSpectrumF)
AUDIODSP_MAGNITUDE_SPECTRUM(d, double, AudioDspMagnitudeSpectrumD)

#define AUDIODSP_ENVELOPE_FOLLOWER(SUFFIX, T, HANDLE) \
	HANDLE* audiodsp_envelopefollower_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_envelopefollower_destroy_##SUFFIX(HANDLE* follower) \
	{ \
		delete follower; \
	} \
	\
	AudioDspResult audiodsp_envelopefollower_init_##SUFFIX(HANDLE* follower, double sampleRate, double attackMs, \
		double releaseMs, int detection) \
	{ \
		return InitEnvelopeFollower(follower, sampleRate, attackMs, releaseMs, detection); \
	} \
	\
	void audiodsp_envelopefollower_reset_##SUFFIX(HANDLE* follower, T value) \
	{ \
		if (follower != nullptr) \
			follower->Follower.Reset(value); \
	} \
	\
	T audiodsp_envelopefollower_get_value_##SUFFIX(const HANDLE* follower) \
	{ \
		return (follower != nullptr) ? follower->Follower.GetValue() : T(0); \
	} \
	\
	T audiodsp_envelopefollower_process_##SUFFIX(HANDLE* follower, const T* input, size_t count) \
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
	void audiodsp_envelopefollower_process_envelope_##SUFFIX(HANDLE* follower, const T* input, T* envelope, size_t count) \
	{ \
		if ((follower == nullptr) || (input == nullptr) || (envelope == nullptr) || (count == 0)) \
			return; \
		\
		follower->Follower.ProcessEnvelope(std::span<const T>(input, count), std::span<T>(envelope, count)); \
	}

AUDIODSP_ENVELOPE_FOLLOWER(f, float, AudioDspEnvelopeFollowerF)
AUDIODSP_ENVELOPE_FOLLOWER(d, double, AudioDspEnvelopeFollowerD)

#define AUDIODSP_TIME_STRETCHER(SUFFIX, T, HANDLE) \
	HANDLE* audiodsp_timestretcher_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_timestretcher_destroy_##SUFFIX(HANDLE* stretcher) \
	{ \
		delete stretcher; \
	} \
	\
	AudioDspResult audiodsp_timestretcher_init_##SUFFIX(HANDLE* stretcher, double sampleRate) \
	{ \
		return InitTimeStretcher(stretcher, sampleRate); \
	} \
	\
	void audiodsp_timestretcher_set_speed_##SUFFIX(HANDLE* stretcher, double speed) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(speed)) \
			stretcher->Stretcher.SetSpeed(speed); \
	} \
	\
	double audiodsp_timestretcher_get_speed_##SUFFIX(const HANDLE* stretcher) \
	{ \
		return (stretcher != nullptr) ? stretcher->Stretcher.GetSpeed() : 1.0; \
	} \
	\
	void audiodsp_timestretcher_set_semitones_##SUFFIX(HANDLE* stretcher, float semitones) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(semitones)) \
			stretcher->Stretcher.SetSemitones(semitones); \
	} \
	\
	void audiodsp_timestretcher_set_window_ms_##SUFFIX(HANDLE* stretcher, double windowMs) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(windowMs)) \
			stretcher->Stretcher.SetWindowMs(windowMs); \
	} \
	\
	double audiodsp_timestretcher_get_window_ms_##SUFFIX(const HANDLE* stretcher) \
	{ \
		return (stretcher != nullptr) ? stretcher->Stretcher.GetWindowMs() : 0.0; \
	} \
	\
	void audiodsp_timestretcher_set_position_##SUFFIX(HANDLE* stretcher, double frame) \
	{ \
		if ((stretcher != nullptr) && std::isfinite(frame)) \
			stretcher->Stretcher.SetPosition(frame); \
	} \
	\
	double audiodsp_timestretcher_get_position_##SUFFIX(const HANDLE* stretcher) \
	{ \
		return (stretcher != nullptr) ? stretcher->Stretcher.GetPosition() : 0.0; \
	} \
	\
	size_t audiodsp_timestretcher_process_##SUFFIX(HANDLE* stretcher, const T* const* source, size_t sourceFrames, \
		T* const* output, size_t numChannels, size_t numFrames) \
	{ \
		return ProcessTimeStretcher<T>(stretcher, source, sourceFrames, output, numChannels, numFrames); \
	}

AUDIODSP_TIME_STRETCHER(f, float, AudioDspTimeStretcherF)
AUDIODSP_TIME_STRETCHER(d, double, AudioDspTimeStretcherD)

#define AUDIODSP_RESAMPLER(SUFFIX, T, HANDLE) \
	HANDLE* audiodsp_resampler_create_##SUFFIX(void) \
	{ \
		return Create<HANDLE>(); \
	} \
	\
	void audiodsp_resampler_destroy_##SUFFIX(HANDLE* resampler) \
	{ \
		delete resampler; \
	} \
	\
	AudioDspResult audiodsp_resampler_init_##SUFFIX(HANDLE* resampler, double inputRate, double outputRate, \
		size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase) \
	{ \
		return InitResampler(resampler, inputRate, outputRate, maxInputBlock, transitionBand, attenuationDb, \
			minimumPhase); \
	} \
	\
	void audiodsp_resampler_reset_##SUFFIX(HANDLE* resampler) \
	{ \
		if ((resampler != nullptr) && resampler->Initialized) \
			resampler->Resampler.Reset(); \
	} \
	\
	size_t audiodsp_resampler_get_max_output_samples_##SUFFIX(const HANDLE* resampler, size_t inputCount) \
	{ \
		return ((resampler != nullptr) && resampler->Initialized) ? \
			resampler->Resampler.GetMaxOutputSamples(inputCount) : 0; \
	} \
	\
	double audiodsp_resampler_get_latency_samples_##SUFFIX(const HANDLE* resampler) \
	{ \
		return ((resampler != nullptr) && resampler->Initialized) ? resampler->Resampler.GetLatencySamples() : 0.0; \
	} \
	\
	AudioDspResult audiodsp_resampler_process_##SUFFIX(HANDLE* resampler, const T* input, size_t inputCount, T* output, \
		size_t outputCapacity, size_t* produced) \
	{ \
		return ProcessResampler<T>(resampler, input, inputCount, output, outputCapacity, produced); \
	}

AUDIODSP_RESAMPLER(f, float, AudioDspResamplerF)
AUDIODSP_RESAMPLER(d, double, AudioDspResamplerD)

int audiodsp_pitchshifter_get_window_ms(int window)
{
	using Shifter = AudioDsp::PitchShifter<float>;

	if ((window < AUDIODSP_PITCH_SHIFTER_WINDOW_20MS) || (window > AUDIODSP_PITCH_SHIFTER_WINDOW_60MS))
		return 0;

	return Shifter::GetWindowMs((Shifter::Window)window);
}

size_t audiodsp_pitchshifter_get_window_samples(int window, double sampleRate)
{
	using Shifter = AudioDsp::PitchShifter<float>;

	if ((audiodsp_pitchshifter_get_window_ms(window) == 0) || !IsValidSampleRate(sampleRate))
		return 0;

	return Shifter::GetWindowSamples((Shifter::Window)window, sampleRate);
}

size_t audiodsp_pitchshifter_get_min_delay_samples(double sampleRate)
{
	return IsValidSampleRate(sampleRate) ? AudioDsp::PitchShifter<float>::GetMinDelaySamples(sampleRate) : 0;
}

double audiodsp_timestretcher_get_auto_window_ms(double speed)
{
	return (std::isfinite(speed) && (speed > 0)) ? AudioDsp::TimeStretcher<float>::GetAutoWindowMs(speed) : 0.0;
}

size_t audiodsp_get_resampled_length(size_t inputCount, double inputRate, double outputRate)
{
	size_t length = 0;

	if (!IsValidSampleRate(inputRate) || !IsValidSampleRate(outputRate))
		return 0;

	Guard([&]()
	{
		length = AudioDsp::GetResampledLength(inputCount, inputRate, outputRate);

		return AUDIODSP_OK;
	});

	return length;
}

#define AUDIODSP_RESAMPLE(SUFFIX, X, T) \
	AudioDspResult audiodsp_resample_##SUFFIX(const T* input, size_t inputCount, double inputRate, double outputRate, \
		double transitionBand, double attenuationDb, int minimumPhase, T* output, size_t outputCapacity) \
	{ \
		return ResampleAll<T>(input, inputCount, inputRate, outputRate, { transitionBand, attenuationDb, minimumPhase != 0 }, \
			output, outputCapacity); \
	}

AUDIODSP_RESAMPLE(f, F, float)
AUDIODSP_RESAMPLE(d, D, double)

#define AUDIODSP_RATE_ADAPTER(SUFFIX, X, T) \
	AudioDspRateAdapter##X* audiodsp_rateadapter_create_##SUFFIX(void) \
	{ \
		return Create<AudioDspRateAdapter##X>(); \
	} \
	\
	void audiodsp_rateadapter_destroy_##SUFFIX(AudioDspRateAdapter##X* handle) \
	{ \
		delete handle; \
	} \
	\
	AudioDspResult audiodsp_rateadapter_init_##SUFFIX(AudioDspRateAdapter##X* adapter, double outerRate, double innerRate, \
		size_t maxBlock, double transitionBand, double attenuationDb, int minimumPhase) \
	{ \
		return InitRateAdapter(adapter, outerRate, innerRate, maxBlock, { transitionBand, attenuationDb, minimumPhase != 0 }); \
	} \
	\
	void audiodsp_rateadapter_reset_##SUFFIX(AudioDspRateAdapter##X* adapter) \
	{ \
		if ((adapter == nullptr) || (adapter->MaxBlock == 0)) \
			return; \
	\
		adapter->Adapter.Reset(); \
		adapter->HaveInner = false; \
	} \
	\
	size_t audiodsp_rateadapter_get_max_inner_block_##SUFFIX(const AudioDspRateAdapter##X* adapter) \
	{ \
		return ((adapter != nullptr) && (adapter->MaxBlock != 0)) ? adapter->Adapter.GetMaxInnerBlock() : 0; \
	} \
	\
	double audiodsp_rateadapter_get_latency_samples_##SUFFIX(const AudioDspRateAdapter##X* adapter) \
	{ \
		return ((adapter != nullptr) && (adapter->MaxBlock != 0)) ? adapter->Adapter.GetLatencySamples() : 0.0; \
	} \
	\
	AudioDspResult audiodsp_rateadapter_to_inner_##SUFFIX(AudioDspRateAdapter##X* adapter, const T* input, size_t inputCount, \
		T** inner, size_t* innerCount) \
	{ \
		return RateAdapterToInner<T>(adapter, input, inputCount, inner, innerCount); \
	} \
	\
	AudioDspResult audiodsp_rateadapter_from_inner_##SUFFIX(AudioDspRateAdapter##X* adapter, const T* inner, size_t innerCount, \
		T* output, size_t outputCount) \
	{ \
		return RateAdapterFromInner<T>(adapter, inner, innerCount, output, outputCount); \
	}

AUDIODSP_RATE_ADAPTER(f, F, float)
AUDIODSP_RATE_ADAPTER(d, D, double)

#define AUDIODSP_CONVOLUTION_KERNEL(SUFFIX, X, T) \
	AudioDspConvolutionKernel##X* audiodsp_convolutionkernel_create_##SUFFIX(void) \
	{ \
		return Create<AudioDspConvolutionKernel##X>(); \
	} \
	\
	void audiodsp_convolutionkernel_destroy_##SUFFIX(AudioDspConvolutionKernel##X* handle) \
	{ \
		delete handle; \
	} \
	\
	AudioDspResult audiodsp_convolutionkernel_init_##SUFFIX(AudioDspConvolutionKernel##X* kernel, const T* impulse, \
		size_t impulseCount, size_t headBlockSize, size_t stageGrowth, size_t maxBlockSize) \
	{ \
		return InitConvolutionKernel<T>(kernel, impulse, impulseCount, { headBlockSize, stageGrowth, maxBlockSize }); \
	} \
	\
	size_t audiodsp_convolutionkernel_get_length_##SUFFIX(const AudioDspConvolutionKernel##X* kernel) \
	{ \
		return ((kernel != nullptr) && kernel->Kernel) ? kernel->Kernel->GetLength() : 0; \
	} \
	\
	size_t audiodsp_convolutionkernel_get_num_stages_##SUFFIX(const AudioDspConvolutionKernel##X* kernel) \
	{ \
		return ((kernel != nullptr) && kernel->Kernel) ? kernel->Kernel->GetNumStages() : 0; \
	} \
	\
	size_t audiodsp_convolutionkernel_get_block_size_##SUFFIX(const AudioDspConvolutionKernel##X* kernel, size_t stage) \
	{ \
		return (stage < audiodsp_convolutionkernel_get_num_stages_##SUFFIX(kernel)) ? kernel->Kernel->GetBlockSize(stage) : 0; \
	}

AUDIODSP_CONVOLUTION_KERNEL(f, F, float)
AUDIODSP_CONVOLUTION_KERNEL(d, D, double)

#define AUDIODSP_CONVOLVER(SUFFIX, X, T) \
	AudioDspConvolver##X* audiodsp_convolver_create_##SUFFIX(void) \
	{ \
		return Create<AudioDspConvolver##X>(); \
	} \
	\
	void audiodsp_convolver_destroy_##SUFFIX(AudioDspConvolver##X* handle) \
	{ \
		delete handle; \
	} \
	\
	AudioDspResult audiodsp_convolver_set_kernel_##SUFFIX(AudioDspConvolver##X* convolver, \
		const AudioDspConvolutionKernel##X* kernel) \
	{ \
		return SetConvolverKernel(convolver, kernel); \
	} \
	\
	AudioDspResult audiodsp_convolver_set_use_worker_##SUFFIX(AudioDspConvolver##X* convolver, int useWorker) \
	{ \
		return SetConvolverUseWorker(convolver, useWorker != 0); \
	} \
	\
	void audiodsp_convolver_reset_##SUFFIX(AudioDspConvolver##X* convolver) \
	{ \
		if (convolver != nullptr) \
			convolver->Convolver.Reset(); \
	} \
	\
	void audiodsp_convolver_process_##SUFFIX(AudioDspConvolver##X* convolver, const T* input, T* output, size_t count) \
	{ \
		if ((convolver != nullptr) && (input != nullptr) && (output != nullptr)) \
			convolver->Convolver.Process(std::span<const T>(input, count), std::span<T>(output, count)); \
	}

AUDIODSP_CONVOLVER(f, F, float)
AUDIODSP_CONVOLVER(d, D, double)

}
