#pragma once

// AudioDsp's C API, for C# (CSharp/AudioDsp) and other languages that can call C.
//
// Each class is an opaque handle with a set of functions per sample type: _f for float, _d for double (the C++
// templates' two instances). Create and Init allocate; the rest don't, and are for the audio thread. A handle is used
// by one thread at a time.
//
// Functions that can fail return a AudioDspResult (create returns NULL); audiodsp_get_last_error() then says why, for the
// calling thread. C++ exceptions never cross this boundary.
//
// The shared library is built once per instruction set on x64 (audiodsp-capi and audiodsp-capi-avx2, which needs AVX2
// and FMA); audiodsp_get_instruction_set() says which one this is.

#include <stddef.h>

#if defined(_WIN32)
#if defined(AUDIODSP_CAPI_EXPORTS)
#define AUDIODSP_CAPI __declspec(dllexport)
#else
#define AUDIODSP_CAPI __declspec(dllimport)
#endif
#else
#define AUDIODSP_CAPI __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

typedef enum AudioDspResult
{
	AUDIODSP_OK = 0,
	AUDIODSP_INVALID_ARGUMENT = 1,
	AUDIODSP_OUT_OF_MEMORY = 2,
	AUDIODSP_ERROR = 3
} AudioDspResult;

// The library's version, "major.minor.patch"
AUDIODSP_CAPI const char* audiodsp_get_version(void);

// What this build was compiled for: "avx2", "sse2", "neon" or "scalar"
AUDIODSP_CAPI const char* audiodsp_get_instruction_set(void);

// Why this thread's last failed call failed ("" if none has)
AUDIODSP_CAPI const char* audiodsp_get_last_error(void);

// PitchShifter (AudioDsp/PitchShifter.h)

typedef struct AudioDspPitchShifterF AudioDspPitchShifterF;
typedef struct AudioDspPitchShifterD AudioDspPitchShifterD;

// The windows (the delay buffer the read tap drifts across) set_window takes
typedef enum AudioDspPitchShifterWindow
{
	AUDIODSP_PITCH_SHIFTER_WINDOW_20MS = 0,
	AUDIODSP_PITCH_SHIFTER_WINDOW_30MS = 1,
	AUDIODSP_PITCH_SHIFTER_WINDOW_40MS = 2,
	AUDIODSP_PITCH_SHIFTER_WINDOW_60MS = 3
} AudioDspPitchShifterWindow;

// A window's length, and the shortest delay the shifter has, 0 for an unknown window or a rate that isn't positive
AUDIODSP_CAPI int audiodsp_pitchshifter_get_window_ms(int window);
AUDIODSP_CAPI size_t audiodsp_pitchshifter_get_window_samples(int window, double sampleRate);
AUDIODSP_CAPI size_t audiodsp_pitchshifter_get_min_delay_samples(double sampleRate);

// The most channels process shifts (more are left as they are)
#define AUDIODSP_PITCH_SHIFTER_MAX_CHANNELS 2

AUDIODSP_CAPI AudioDspPitchShifterF* audiodsp_pitchshifter_create_f(void);
AUDIODSP_CAPI void audiodsp_pitchshifter_destroy_f(AudioDspPitchShifterF* shifter);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchshifter_init_f(AudioDspPitchShifterF* shifter, double sampleRate);
AUDIODSP_CAPI void audiodsp_pitchshifter_reset_f(AudioDspPitchShifterF* shifter);
AUDIODSP_CAPI void audiodsp_pitchshifter_set_semitones_f(AudioDspPitchShifterF* shifter, float semitones);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchshifter_set_window_f(AudioDspPitchShifterF* shifter, int window);
AUDIODSP_CAPI void audiodsp_pitchshifter_set_mix_f(AudioDspPitchShifterF* shifter, float mix);
AUDIODSP_CAPI size_t audiodsp_pitchshifter_get_latency_samples_f(const AudioDspPitchShifterF* shifter);
// input and output: numChannels channel pointers each, numFrames samples per channel; they may be the same buffers
AUDIODSP_CAPI void audiodsp_pitchshifter_process_f(AudioDspPitchShifterF* shifter, const float* const* input,
	float* const* output, size_t numChannels, size_t numFrames);

AUDIODSP_CAPI AudioDspPitchShifterD* audiodsp_pitchshifter_create_d(void);
AUDIODSP_CAPI void audiodsp_pitchshifter_destroy_d(AudioDspPitchShifterD* shifter);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchshifter_init_d(AudioDspPitchShifterD* shifter, double sampleRate);
AUDIODSP_CAPI void audiodsp_pitchshifter_reset_d(AudioDspPitchShifterD* shifter);
AUDIODSP_CAPI void audiodsp_pitchshifter_set_semitones_d(AudioDspPitchShifterD* shifter, float semitones);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchshifter_set_window_d(AudioDspPitchShifterD* shifter, int window);
AUDIODSP_CAPI void audiodsp_pitchshifter_set_mix_d(AudioDspPitchShifterD* shifter, float mix);
AUDIODSP_CAPI size_t audiodsp_pitchshifter_get_latency_samples_d(const AudioDspPitchShifterD* shifter);
AUDIODSP_CAPI void audiodsp_pitchshifter_process_d(AudioDspPitchShifterD* shifter, const double* const* input,
	double* const* output, size_t numChannels, size_t numFrames);

// PitchDetector (AudioDsp/PitchDetector.h)

typedef struct AudioDspPitchDetectorF AudioDspPitchDetectorF;
typedef struct AudioDspPitchDetectorD AudioDspPitchDetectorD;

// A candidate pitch from detect_peaks: Frequency in Hz; Correlation, the sum of x[n] * x[n + period] over the window
// (grows with level); Clarity, Correlation over the window's energy (1 is a perfect repeat)
typedef struct AudioDspPitchPeakF
{
	float Frequency;
	float Correlation;
	float Clarity;
} AudioDspPitchPeakF;

typedef struct AudioDspPitchPeakD
{
	double Frequency;
	double Correlation;
	double Clarity;
} AudioDspPitchPeakD;

AUDIODSP_CAPI AudioDspPitchDetectorF* audiodsp_pitchdetector_create_f(void);
AUDIODSP_CAPI void audiodsp_pitchdetector_destroy_f(AudioDspPitchDetectorF* detector);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchdetector_init_f(AudioDspPitchDetectorF* detector, double sampleRate, size_t windowSize);
AUDIODSP_CAPI size_t audiodsp_pitchdetector_get_window_size_f(const AudioDspPitchDetectorF* detector);
// The pitch in Hz of the window (count must be at least the window size; the first window-size samples are used), or 0
AUDIODSP_CAPI float audiodsp_pitchdetector_detect_pitch_f(AudioDspPitchDetectorF* detector, const float* window, size_t count);
// The window's candidate pitches, highest first, down to minFrequency, with a correlation of at least minCorrelation:
// writes up to maxPeaks to peaks and returns how many
AUDIODSP_CAPI size_t audiodsp_pitchdetector_detect_peaks_f(AudioDspPitchDetectorF* detector, const float* window, size_t count,
	AudioDspPitchPeakF* peaks, size_t maxPeaks, float minCorrelation, double minFrequency);

AUDIODSP_CAPI AudioDspPitchDetectorD* audiodsp_pitchdetector_create_d(void);
AUDIODSP_CAPI void audiodsp_pitchdetector_destroy_d(AudioDspPitchDetectorD* detector);
AUDIODSP_CAPI AudioDspResult audiodsp_pitchdetector_init_d(AudioDspPitchDetectorD* detector, double sampleRate, size_t windowSize);
AUDIODSP_CAPI size_t audiodsp_pitchdetector_get_window_size_d(const AudioDspPitchDetectorD* detector);
AUDIODSP_CAPI double audiodsp_pitchdetector_detect_pitch_d(AudioDspPitchDetectorD* detector, const double* window, size_t count);
AUDIODSP_CAPI size_t audiodsp_pitchdetector_detect_peaks_d(AudioDspPitchDetectorD* detector, const double* window, size_t count,
	AudioDspPitchPeakD* peaks, size_t maxPeaks, double minCorrelation, double minFrequency);

// RealFFT (AudioDsp/RealFFT.h)
//
// A spectrum is an array of complex bins, each a real and then an imaginary part: num_bins of them are 2 * num_bins
// numbers. Buffers don't have to be aligned, as RealFFT's do: they're copied to and from the handle's own.

typedef struct AudioDspRealFFTF AudioDspRealFFTF;
typedef struct AudioDspRealFFTD AudioDspRealFFTD;

// 1 if init takes the size
AUDIODSP_CAPI int audiodsp_realfft_is_valid_size_f(size_t size);
AUDIODSP_CAPI AudioDspRealFFTF* audiodsp_realfft_create_f(void);
AUDIODSP_CAPI void audiodsp_realfft_destroy_f(AudioDspRealFFTF* fft);
// size: 2^a * 3^b * 5^c with a >= 5
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_init_f(AudioDspRealFFTF* fft, size_t size);
AUDIODSP_CAPI size_t audiodsp_realfft_get_size_f(const AudioDspRealFFTF* fft);
// size / 2 + 1
AUDIODSP_CAPI size_t audiodsp_realfft_get_num_bins_f(const AudioDspRealFFTF* fft);
// The first size samples of time (timeCount at least size) to the first num_bins bins of spectrum (binCount at least that)
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_forward_f(AudioDspRealFFTF* fft, const float* time, size_t timeCount,
	float* spectrum, size_t binCount);
// And back, unscaled: size times the true inverse. The imaginary parts of the DC and Nyquist bins are ignored.
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_inverse_f(AudioDspRealFFTF* fft, const float* spectrum, size_t binCount,
	float* time, size_t timeCount);

AUDIODSP_CAPI int audiodsp_realfft_is_valid_size_d(size_t size);
AUDIODSP_CAPI AudioDspRealFFTD* audiodsp_realfft_create_d(void);
AUDIODSP_CAPI void audiodsp_realfft_destroy_d(AudioDspRealFFTD* fft);
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_init_d(AudioDspRealFFTD* fft, size_t size);
AUDIODSP_CAPI size_t audiodsp_realfft_get_size_d(const AudioDspRealFFTD* fft);
AUDIODSP_CAPI size_t audiodsp_realfft_get_num_bins_d(const AudioDspRealFFTD* fft);
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_forward_d(AudioDspRealFFTD* fft, const double* time, size_t timeCount,
	double* spectrum, size_t binCount);
AUDIODSP_CAPI AudioDspResult audiodsp_realfft_inverse_d(AudioDspRealFFTD* fft, const double* spectrum, size_t binCount,
	double* time, size_t timeCount);

// MagnitudeSpectrum (AudioDsp/MagnitudeSpectrum.h)

typedef struct AudioDspMagnitudeSpectrumF AudioDspMagnitudeSpectrumF;
typedef struct AudioDspMagnitudeSpectrumD AudioDspMagnitudeSpectrumD;

typedef enum AudioDspSpectrumWindow
{
	AUDIODSP_SPECTRUM_WINDOW_RECTANGULAR = 0,
	AUDIODSP_SPECTRUM_WINDOW_HANN = 1
} AudioDspSpectrumWindow;

AUDIODSP_CAPI AudioDspMagnitudeSpectrumF* audiodsp_magnitudespectrum_create_f(void);
AUDIODSP_CAPI void audiodsp_magnitudespectrum_destroy_f(AudioDspMagnitudeSpectrumF* spectrum);
// fftSize: 2^a * 3^b * 5^c with a >= 5
AUDIODSP_CAPI AudioDspResult audiodsp_magnitudespectrum_init_f(AudioDspMagnitudeSpectrumF* spectrum, size_t fftSize, int window);
AUDIODSP_CAPI size_t audiodsp_magnitudespectrum_get_fft_size_f(const AudioDspMagnitudeSpectrumF* spectrum);
// fftSize / 2 + 1
AUDIODSP_CAPI size_t audiodsp_magnitudespectrum_get_num_bins_f(const AudioDspMagnitudeSpectrumF* spectrum);
// The magnitudes of the first fftSize samples of input (inputCount at least fftSize) into the first num_bins entries of
// magnitudes (magnitudeCount at least that); they may be the same buffer
AUDIODSP_CAPI AudioDspResult audiodsp_magnitudespectrum_compute_f(AudioDspMagnitudeSpectrumF* spectrum, const float* input,
	size_t inputCount, float* magnitudes, size_t magnitudeCount);

AUDIODSP_CAPI AudioDspMagnitudeSpectrumD* audiodsp_magnitudespectrum_create_d(void);
AUDIODSP_CAPI void audiodsp_magnitudespectrum_destroy_d(AudioDspMagnitudeSpectrumD* spectrum);
AUDIODSP_CAPI AudioDspResult audiodsp_magnitudespectrum_init_d(AudioDspMagnitudeSpectrumD* spectrum, size_t fftSize, int window);
AUDIODSP_CAPI size_t audiodsp_magnitudespectrum_get_fft_size_d(const AudioDspMagnitudeSpectrumD* spectrum);
AUDIODSP_CAPI size_t audiodsp_magnitudespectrum_get_num_bins_d(const AudioDspMagnitudeSpectrumD* spectrum);
AUDIODSP_CAPI AudioDspResult audiodsp_magnitudespectrum_compute_d(AudioDspMagnitudeSpectrumD* spectrum, const double* input,
	size_t inputCount, double* magnitudes, size_t magnitudeCount);

// EnvelopeFollower (AudioDsp/EnvelopeFollower.h)

typedef struct AudioDspEnvelopeFollowerF AudioDspEnvelopeFollowerF;
typedef struct AudioDspEnvelopeFollowerD AudioDspEnvelopeFollowerD;

// What a sample's level is: |x|, x * x, or x as it is
typedef enum AudioDspEnvelopeDetection
{
	AUDIODSP_ENVELOPE_DETECTION_ABSOLUTE = 0,
	AUDIODSP_ENVELOPE_DETECTION_SQUARED = 1,
	AUDIODSP_ENVELOPE_DETECTION_AS_IS = 2
} AudioDspEnvelopeDetection;

AUDIODSP_CAPI AudioDspEnvelopeFollowerF* audiodsp_envelopefollower_create_f(void);
AUDIODSP_CAPI void audiodsp_envelopefollower_destroy_f(AudioDspEnvelopeFollowerF* follower);
// Times in milliseconds, at least 0 (0 follows at once). Keeps the current envelope.
AUDIODSP_CAPI AudioDspResult audiodsp_envelopefollower_init_f(AudioDspEnvelopeFollowerF* follower, double sampleRate, double attackMs,
	double releaseMs, int detection);
AUDIODSP_CAPI void audiodsp_envelopefollower_reset_f(AudioDspEnvelopeFollowerF* follower, float value);
AUDIODSP_CAPI float audiodsp_envelopefollower_get_value_f(const AudioDspEnvelopeFollowerF* follower);
// Follows count samples; returns the envelope after the last
AUDIODSP_CAPI float audiodsp_envelopefollower_process_f(AudioDspEnvelopeFollowerF* follower, const float* input, size_t count);
// The envelope after each sample into envelope (count samples; may be the same buffer as input)
AUDIODSP_CAPI void audiodsp_envelopefollower_process_envelope_f(AudioDspEnvelopeFollowerF* follower, const float* input,
	float* envelope, size_t count);

AUDIODSP_CAPI AudioDspEnvelopeFollowerD* audiodsp_envelopefollower_create_d(void);
AUDIODSP_CAPI void audiodsp_envelopefollower_destroy_d(AudioDspEnvelopeFollowerD* follower);
AUDIODSP_CAPI AudioDspResult audiodsp_envelopefollower_init_d(AudioDspEnvelopeFollowerD* follower, double sampleRate, double attackMs,
	double releaseMs, int detection);
AUDIODSP_CAPI void audiodsp_envelopefollower_reset_d(AudioDspEnvelopeFollowerD* follower, double value);
AUDIODSP_CAPI double audiodsp_envelopefollower_get_value_d(const AudioDspEnvelopeFollowerD* follower);
AUDIODSP_CAPI double audiodsp_envelopefollower_process_d(AudioDspEnvelopeFollowerD* follower, const double* input, size_t count);
AUDIODSP_CAPI void audiodsp_envelopefollower_process_envelope_d(AudioDspEnvelopeFollowerD* follower, const double* input,
	double* envelope, size_t count);

// TimeStretcher (AudioDsp/TimeStretcher.h): a recording played at a speed, with a pitch shift

typedef struct AudioDspTimeStretcherF AudioDspTimeStretcherF;
typedef struct AudioDspTimeStretcherD AudioDspTimeStretcherD;

// The automatic window's length at a speed, 0 if the speed isn't positive
AUDIODSP_CAPI double audiodsp_timestretcher_get_auto_window_ms(double speed);

AUDIODSP_CAPI AudioDspTimeStretcherF* audiodsp_timestretcher_create_f(void);
AUDIODSP_CAPI void audiodsp_timestretcher_destroy_f(AudioDspTimeStretcherF* stretcher);
// Allocates; goes to the source's start
AUDIODSP_CAPI AudioDspResult audiodsp_timestretcher_init_f(AudioDspTimeStretcherF* stretcher, double sampleRate);
// 0.25 to 4 (clamped)
AUDIODSP_CAPI void audiodsp_timestretcher_set_speed_f(AudioDspTimeStretcherF* stretcher, double speed);
AUDIODSP_CAPI double audiodsp_timestretcher_get_speed_f(const AudioDspTimeStretcherF* stretcher);
AUDIODSP_CAPI void audiodsp_timestretcher_set_semitones_f(AudioDspTimeStretcherF* stretcher, float semitones);
// 20 to 250 ms (clamped); 0: the automatic window, which follows the speed (the default)
AUDIODSP_CAPI void audiodsp_timestretcher_set_window_ms_f(AudioDspTimeStretcherF* stretcher, double windowMs);
// The window in use, the automatic one's length included
AUDIODSP_CAPI double audiodsp_timestretcher_get_window_ms_f(const AudioDspTimeStretcherF* stretcher);
// Goes to a source frame; the next process starts there
AUDIODSP_CAPI void audiodsp_timestretcher_set_position_f(AudioDspTimeStretcherF* stretcher, double frame);
// The source frame being heard, as attacks land
AUDIODSP_CAPI double audiodsp_timestretcher_get_position_f(const AudioDspTimeStretcherF* stretcher);
// Plays the source (the whole recording, sourceFrames long, numChannels channels; the same every call) onward into
// numFrames frames of output; returns the frames played from inside the source (fewer at its end)
AUDIODSP_CAPI size_t audiodsp_timestretcher_process_f(AudioDspTimeStretcherF* stretcher, const float* const* source,
	size_t sourceFrames, float* const* output, size_t numChannels, size_t numFrames);

AUDIODSP_CAPI AudioDspTimeStretcherD* audiodsp_timestretcher_create_d(void);
AUDIODSP_CAPI void audiodsp_timestretcher_destroy_d(AudioDspTimeStretcherD* stretcher);
AUDIODSP_CAPI AudioDspResult audiodsp_timestretcher_init_d(AudioDspTimeStretcherD* stretcher, double sampleRate);
AUDIODSP_CAPI void audiodsp_timestretcher_set_speed_d(AudioDspTimeStretcherD* stretcher, double speed);
AUDIODSP_CAPI double audiodsp_timestretcher_get_speed_d(const AudioDspTimeStretcherD* stretcher);
AUDIODSP_CAPI void audiodsp_timestretcher_set_semitones_d(AudioDspTimeStretcherD* stretcher, float semitones);
AUDIODSP_CAPI void audiodsp_timestretcher_set_window_ms_d(AudioDspTimeStretcherD* stretcher, double windowMs);
AUDIODSP_CAPI double audiodsp_timestretcher_get_window_ms_d(const AudioDspTimeStretcherD* stretcher);
AUDIODSP_CAPI void audiodsp_timestretcher_set_position_d(AudioDspTimeStretcherD* stretcher, double frame);
AUDIODSP_CAPI double audiodsp_timestretcher_get_position_d(const AudioDspTimeStretcherD* stretcher);
AUDIODSP_CAPI size_t audiodsp_timestretcher_process_d(AudioDspTimeStretcherD* stretcher, const double* const* source,
	size_t sourceFrames, double* const* output, size_t numChannels, size_t numFrames);

// Resampler (AudioDsp/Resampler.h): streaming sample-rate conversion of one channel

typedef struct AudioDspResamplerF AudioDspResamplerF;
typedef struct AudioDspResamplerD AudioDspResamplerD;

AUDIODSP_CAPI AudioDspResamplerF* audiodsp_resampler_create_f(void);
AUDIODSP_CAPI void audiodsp_resampler_destroy_f(AudioDspResamplerF* resampler);
// Allocates. The options as ResamplerOptions: transitionBand 0.05 / attenuationDb 110 / linear phase (minimumPhase 0)
// for files, 0.1 / 100 / minimum phase (1) for real time.
AUDIODSP_CAPI AudioDspResult audiodsp_resampler_init_f(AudioDspResamplerF* resampler, double inputRate, double outputRate,
	size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);
AUDIODSP_CAPI void audiodsp_resampler_reset_f(AudioDspResamplerF* resampler);
// The most output samples a process call gives for inputCount input samples
AUDIODSP_CAPI size_t audiodsp_resampler_get_max_output_samples_f(const AudioDspResamplerF* resampler, size_t inputCount);
// The delay from input to output, in output samples
AUDIODSP_CAPI double audiodsp_resampler_get_latency_samples_f(const AudioDspResamplerF* resampler);
// Converts input, writing the output samples it completes to output (outputCapacity at least the max output samples
// for inputCount) and their count to produced
AUDIODSP_CAPI AudioDspResult audiodsp_resampler_process_f(AudioDspResamplerF* resampler, const float* input, size_t inputCount,
	float* output, size_t outputCapacity, size_t* produced);

AUDIODSP_CAPI AudioDspResamplerD* audiodsp_resampler_create_d(void);
AUDIODSP_CAPI void audiodsp_resampler_destroy_d(AudioDspResamplerD* resampler);
AUDIODSP_CAPI AudioDspResult audiodsp_resampler_init_d(AudioDspResamplerD* resampler, double inputRate, double outputRate,
	size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);
AUDIODSP_CAPI void audiodsp_resampler_reset_d(AudioDspResamplerD* resampler);
AUDIODSP_CAPI size_t audiodsp_resampler_get_max_output_samples_d(const AudioDspResamplerD* resampler, size_t inputCount);
AUDIODSP_CAPI double audiodsp_resampler_get_latency_samples_d(const AudioDspResamplerD* resampler);
AUDIODSP_CAPI AudioDspResult audiodsp_resampler_process_d(AudioDspResamplerD* resampler, const double* input, size_t inputCount,
	double* output, size_t outputCapacity, size_t* produced);

// Resample() (AudioDsp/Resampler.h): a whole signal at once, with the filter's delay taken out

// The length of the output, 0 if the rates aren't positive
AUDIODSP_CAPI size_t audiodsp_get_resampled_length(size_t inputCount, double inputRate, double outputRate);
// Allocates. outputCapacity: at least the resampled length. The options as for the resampler.
AUDIODSP_CAPI AudioDspResult audiodsp_resample_f(const float* input, size_t inputCount, double inputRate, double outputRate,
	double transitionBand, double attenuationDb, int minimumPhase, float* output, size_t outputCapacity);
AUDIODSP_CAPI AudioDspResult audiodsp_resample_d(const double* input, size_t inputCount, double inputRate, double outputRate,
	double transitionBand, double attenuationDb, int minimumPhase, double* output, size_t outputCapacity);

// RateAdapter (AudioDsp/Resampler.h): runs a processor at another sample rate, block for block, with a fixed latency

typedef struct AudioDspRateAdapterF AudioDspRateAdapterF;
typedef struct AudioDspRateAdapterD AudioDspRateAdapterD;

AUDIODSP_CAPI AudioDspRateAdapterF* audiodsp_rateadapter_create_f(void);
AUDIODSP_CAPI void audiodsp_rateadapter_destroy_f(AudioDspRateAdapterF* adapter);
// Allocates. maxBlock: the most samples to_inner takes. The options as for the resampler.
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_init_f(AudioDspRateAdapterF* adapter, double outerRate, double innerRate,
	size_t maxBlock, double transitionBand, double attenuationDb, int minimumPhase);
AUDIODSP_CAPI void audiodsp_rateadapter_reset_f(AudioDspRateAdapterF* adapter);
// The most samples to_inner gives
AUDIODSP_CAPI size_t audiodsp_rateadapter_get_max_inner_block_f(const AudioDspRateAdapterF* adapter);
// The delay from input to output, in outer samples
AUDIODSP_CAPI double audiodsp_rateadapter_get_latency_samples_f(const AudioDspRateAdapterF* adapter);
// Converts a block to the inner rate: inner points to it in the adapter's memory, to be processed in place, until the next
// call. innerCount may vary by one from call to call, and may be 0.
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_to_inner_f(AudioDspRateAdapterF* adapter, const float* input, size_t inputCount,
	float** inner, size_t* innerCount);
// Converts it back, once after each to_inner, with the counts that call had
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_from_inner_f(AudioDspRateAdapterF* adapter, const float* inner, size_t innerCount,
	float* output, size_t outputCount);

AUDIODSP_CAPI AudioDspRateAdapterD* audiodsp_rateadapter_create_d(void);
AUDIODSP_CAPI void audiodsp_rateadapter_destroy_d(AudioDspRateAdapterD* adapter);
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_init_d(AudioDspRateAdapterD* adapter, double outerRate, double innerRate,
	size_t maxBlock, double transitionBand, double attenuationDb, int minimumPhase);
AUDIODSP_CAPI void audiodsp_rateadapter_reset_d(AudioDspRateAdapterD* adapter);
AUDIODSP_CAPI size_t audiodsp_rateadapter_get_max_inner_block_d(const AudioDspRateAdapterD* adapter);
AUDIODSP_CAPI double audiodsp_rateadapter_get_latency_samples_d(const AudioDspRateAdapterD* adapter);
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_to_inner_d(AudioDspRateAdapterD* adapter, const double* input, size_t inputCount,
	double** inner, size_t* innerCount);
AUDIODSP_CAPI AudioDspResult audiodsp_rateadapter_from_inner_d(AudioDspRateAdapterD* adapter, const double* inner, size_t innerCount,
	double* output, size_t outputCount);

// ConvolutionKernel (AudioDsp/Convolution.h): an impulse response ready for convolvers, which can share it

typedef struct AudioDspConvolutionKernelF AudioDspConvolutionKernelF;
typedef struct AudioDspConvolutionKernelD AudioDspConvolutionKernelD;

AUDIODSP_CAPI AudioDspConvolutionKernelF* audiodsp_convolutionkernel_create_f(void);
// Convolvers using the kernel keep what they need of it
AUDIODSP_CAPI void audiodsp_convolutionkernel_destroy_f(AudioDspConvolutionKernelF* kernel);
// Allocates and transforms the impulse response. The options as ConvolutionOptions: 128, 8 and 8192 by default.
AUDIODSP_CAPI AudioDspResult audiodsp_convolutionkernel_init_f(AudioDspConvolutionKernelF* kernel, const float* impulse,
	size_t impulseCount, size_t headBlockSize, size_t stageGrowth, size_t maxBlockSize);
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_length_f(const AudioDspConvolutionKernelF* kernel);
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_num_stages_f(const AudioDspConvolutionKernelF* kernel);
// The partition size of a stage, 0 if there is no such stage
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_block_size_f(const AudioDspConvolutionKernelF* kernel, size_t stage);

AUDIODSP_CAPI AudioDspConvolutionKernelD* audiodsp_convolutionkernel_create_d(void);
AUDIODSP_CAPI void audiodsp_convolutionkernel_destroy_d(AudioDspConvolutionKernelD* kernel);
AUDIODSP_CAPI AudioDspResult audiodsp_convolutionkernel_init_d(AudioDspConvolutionKernelD* kernel, const double* impulse,
	size_t impulseCount, size_t headBlockSize, size_t stageGrowth, size_t maxBlockSize);
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_length_d(const AudioDspConvolutionKernelD* kernel);
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_num_stages_d(const AudioDspConvolutionKernelD* kernel);
AUDIODSP_CAPI size_t audiodsp_convolutionkernel_get_block_size_d(const AudioDspConvolutionKernelD* kernel, size_t stage);

// Convolver (AudioDsp/Convolution.h): zero-latency convolution with an impulse response of any length

typedef struct AudioDspConvolverF AudioDspConvolverF;
typedef struct AudioDspConvolverD AudioDspConvolverD;

AUDIODSP_CAPI AudioDspConvolverF* audiodsp_convolver_create_f(void);
AUDIODSP_CAPI void audiodsp_convolver_destroy_f(AudioDspConvolverF* convolver);
// Allocates and starts from silence: not on the audio thread, and not while process runs. NULL for no kernel (silence).
AUDIODSP_CAPI AudioDspResult audiodsp_convolver_set_kernel_f(AudioDspConvolverF* convolver,
	const AudioDspConvolutionKernelF* kernel);
// Whether the later stages' work runs on the thread all convolvers share (1), or in steps on the audio thread (0, the
// default). The output is the same. Not on the audio thread, and not while process runs.
AUDIODSP_CAPI AudioDspResult audiodsp_convolver_set_use_worker_f(AudioDspConvolverF* convolver, int useWorker);
AUDIODSP_CAPI void audiodsp_convolver_reset_f(AudioDspConvolverF* convolver);
// Convolves count samples (input and output may be the same buffer)
AUDIODSP_CAPI void audiodsp_convolver_process_f(AudioDspConvolverF* convolver, const float* input, float* output, size_t count);

AUDIODSP_CAPI AudioDspConvolverD* audiodsp_convolver_create_d(void);
AUDIODSP_CAPI void audiodsp_convolver_destroy_d(AudioDspConvolverD* convolver);
AUDIODSP_CAPI AudioDspResult audiodsp_convolver_set_kernel_d(AudioDspConvolverD* convolver,
	const AudioDspConvolutionKernelD* kernel);
AUDIODSP_CAPI AudioDspResult audiodsp_convolver_set_use_worker_d(AudioDspConvolverD* convolver, int useWorker);
AUDIODSP_CAPI void audiodsp_convolver_reset_d(AudioDspConvolverD* convolver);
AUDIODSP_CAPI void audiodsp_convolver_process_d(AudioDspConvolverD* convolver, const double* input, double* output, size_t count);

#ifdef __cplusplus
}
#endif
