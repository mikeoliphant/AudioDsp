#pragma once

// SigDsp's C API, for C# (CSharp/SigDsp) and other languages that can call C.
//
// Each class is an opaque handle with a set of functions per sample type: _f for float, _d for double (the C++
// templates' two instances). Create and Init allocate; the rest don't, and are for the audio thread. A handle is used
// by one thread at a time.
//
// Functions that can fail return a SigDspResult (create returns NULL); sigdsp_get_last_error() then says why, for the
// calling thread. C++ exceptions never cross this boundary.
//
// The shared library is built once per instruction set on x64 (sigdsp-capi and sigdsp-capi-avx2, which needs AVX2
// and FMA); sigdsp_get_instruction_set() says which one this is.

#include <stddef.h>

#if defined(_WIN32)
#if defined(SIGDSP_CAPI_EXPORTS)
#define SIGDSP_CAPI __declspec(dllexport)
#else
#define SIGDSP_CAPI __declspec(dllimport)
#endif
#else
#define SIGDSP_CAPI __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C"
{
#endif

typedef enum SigDspResult
{
	SIGDSP_OK = 0,
	SIGDSP_INVALID_ARGUMENT = 1,
	SIGDSP_OUT_OF_MEMORY = 2,
	SIGDSP_ERROR = 3
} SigDspResult;

// The library's version, "major.minor.patch"
SIGDSP_CAPI const char* sigdsp_get_version(void);

// What this build was compiled for: "avx2", "sse2", "neon" or "scalar"
SIGDSP_CAPI const char* sigdsp_get_instruction_set(void);

// Why this thread's last failed call failed ("" if none has)
SIGDSP_CAPI const char* sigdsp_get_last_error(void);

// PitchShifter (SigDsp/PitchShifter.h)

typedef struct SigDspPitchShifterF SigDspPitchShifterF;
typedef struct SigDspPitchShifterD SigDspPitchShifterD;

// The windows (the delay buffer the read tap drifts across) set_window takes
typedef enum SigDspPitchShifterWindow
{
	SIGDSP_PITCH_SHIFTER_WINDOW_20MS = 0,
	SIGDSP_PITCH_SHIFTER_WINDOW_30MS = 1,
	SIGDSP_PITCH_SHIFTER_WINDOW_40MS = 2,
	SIGDSP_PITCH_SHIFTER_WINDOW_60MS = 3
} SigDspPitchShifterWindow;

// The most channels process shifts (more are left as they are)
#define SIGDSP_PITCH_SHIFTER_MAX_CHANNELS 2

SIGDSP_CAPI SigDspPitchShifterF* sigdsp_pitchshifter_create_f(void);
SIGDSP_CAPI void sigdsp_pitchshifter_destroy_f(SigDspPitchShifterF* shifter);
SIGDSP_CAPI SigDspResult sigdsp_pitchshifter_init_f(SigDspPitchShifterF* shifter, double sampleRate);
SIGDSP_CAPI void sigdsp_pitchshifter_reset_f(SigDspPitchShifterF* shifter);
SIGDSP_CAPI void sigdsp_pitchshifter_set_semitones_f(SigDspPitchShifterF* shifter, float semitones);
SIGDSP_CAPI SigDspResult sigdsp_pitchshifter_set_window_f(SigDspPitchShifterF* shifter, int window);
SIGDSP_CAPI void sigdsp_pitchshifter_set_mix_f(SigDspPitchShifterF* shifter, float mix);
SIGDSP_CAPI size_t sigdsp_pitchshifter_get_latency_samples_f(const SigDspPitchShifterF* shifter);
// input and output: numChannels channel pointers each, numFrames samples per channel; they may be the same buffers
SIGDSP_CAPI void sigdsp_pitchshifter_process_f(SigDspPitchShifterF* shifter, const float* const* input,
	float* const* output, size_t numChannels, size_t numFrames);

SIGDSP_CAPI SigDspPitchShifterD* sigdsp_pitchshifter_create_d(void);
SIGDSP_CAPI void sigdsp_pitchshifter_destroy_d(SigDspPitchShifterD* shifter);
SIGDSP_CAPI SigDspResult sigdsp_pitchshifter_init_d(SigDspPitchShifterD* shifter, double sampleRate);
SIGDSP_CAPI void sigdsp_pitchshifter_reset_d(SigDspPitchShifterD* shifter);
SIGDSP_CAPI void sigdsp_pitchshifter_set_semitones_d(SigDspPitchShifterD* shifter, float semitones);
SIGDSP_CAPI SigDspResult sigdsp_pitchshifter_set_window_d(SigDspPitchShifterD* shifter, int window);
SIGDSP_CAPI void sigdsp_pitchshifter_set_mix_d(SigDspPitchShifterD* shifter, float mix);
SIGDSP_CAPI size_t sigdsp_pitchshifter_get_latency_samples_d(const SigDspPitchShifterD* shifter);
SIGDSP_CAPI void sigdsp_pitchshifter_process_d(SigDspPitchShifterD* shifter, const double* const* input,
	double* const* output, size_t numChannels, size_t numFrames);

// PitchDetector (SigDsp/PitchDetector.h)

typedef struct SigDspPitchDetectorF SigDspPitchDetectorF;
typedef struct SigDspPitchDetectorD SigDspPitchDetectorD;

// A candidate pitch from detect_peaks: Frequency in Hz; Correlation, the sum of x[n] * x[n + period] over the window
// (grows with level); Clarity, Correlation over the window's energy (1 is a perfect repeat)
typedef struct SigDspPitchPeakF
{
	float Frequency;
	float Correlation;
	float Clarity;
} SigDspPitchPeakF;

typedef struct SigDspPitchPeakD
{
	double Frequency;
	double Correlation;
	double Clarity;
} SigDspPitchPeakD;

SIGDSP_CAPI SigDspPitchDetectorF* sigdsp_pitchdetector_create_f(void);
SIGDSP_CAPI void sigdsp_pitchdetector_destroy_f(SigDspPitchDetectorF* detector);
SIGDSP_CAPI SigDspResult sigdsp_pitchdetector_init_f(SigDspPitchDetectorF* detector, double sampleRate, size_t windowSize);
SIGDSP_CAPI size_t sigdsp_pitchdetector_get_window_size_f(const SigDspPitchDetectorF* detector);
// The pitch in Hz of the window (count must be at least the window size; the first window-size samples are used), or 0
SIGDSP_CAPI float sigdsp_pitchdetector_detect_pitch_f(SigDspPitchDetectorF* detector, const float* window, size_t count);
// The window's candidate pitches, highest first, down to minFrequency, with a correlation of at least minCorrelation:
// writes up to maxPeaks to peaks and returns how many
SIGDSP_CAPI size_t sigdsp_pitchdetector_detect_peaks_f(SigDspPitchDetectorF* detector, const float* window, size_t count,
	SigDspPitchPeakF* peaks, size_t maxPeaks, float minCorrelation, double minFrequency);

SIGDSP_CAPI SigDspPitchDetectorD* sigdsp_pitchdetector_create_d(void);
SIGDSP_CAPI void sigdsp_pitchdetector_destroy_d(SigDspPitchDetectorD* detector);
SIGDSP_CAPI SigDspResult sigdsp_pitchdetector_init_d(SigDspPitchDetectorD* detector, double sampleRate, size_t windowSize);
SIGDSP_CAPI size_t sigdsp_pitchdetector_get_window_size_d(const SigDspPitchDetectorD* detector);
SIGDSP_CAPI double sigdsp_pitchdetector_detect_pitch_d(SigDspPitchDetectorD* detector, const double* window, size_t count);
SIGDSP_CAPI size_t sigdsp_pitchdetector_detect_peaks_d(SigDspPitchDetectorD* detector, const double* window, size_t count,
	SigDspPitchPeakD* peaks, size_t maxPeaks, double minCorrelation, double minFrequency);

// MagnitudeSpectrum (SigDsp/MagnitudeSpectrum.h)

typedef struct SigDspMagnitudeSpectrumF SigDspMagnitudeSpectrumF;
typedef struct SigDspMagnitudeSpectrumD SigDspMagnitudeSpectrumD;

typedef enum SigDspSpectrumWindow
{
	SIGDSP_SPECTRUM_WINDOW_RECTANGULAR = 0,
	SIGDSP_SPECTRUM_WINDOW_HANN = 1
} SigDspSpectrumWindow;

SIGDSP_CAPI SigDspMagnitudeSpectrumF* sigdsp_magnitudespectrum_create_f(void);
SIGDSP_CAPI void sigdsp_magnitudespectrum_destroy_f(SigDspMagnitudeSpectrumF* spectrum);
// fftSize: 2^a * 3^b * 5^c with a >= 5
SIGDSP_CAPI SigDspResult sigdsp_magnitudespectrum_init_f(SigDspMagnitudeSpectrumF* spectrum, size_t fftSize, int window);
SIGDSP_CAPI size_t sigdsp_magnitudespectrum_get_fft_size_f(const SigDspMagnitudeSpectrumF* spectrum);
// fftSize / 2 + 1
SIGDSP_CAPI size_t sigdsp_magnitudespectrum_get_num_bins_f(const SigDspMagnitudeSpectrumF* spectrum);
// The magnitudes of the first fftSize samples of input (inputCount at least fftSize) into the first num_bins entries of
// magnitudes (magnitudeCount at least that); they may be the same buffer
SIGDSP_CAPI SigDspResult sigdsp_magnitudespectrum_compute_f(SigDspMagnitudeSpectrumF* spectrum, const float* input,
	size_t inputCount, float* magnitudes, size_t magnitudeCount);

SIGDSP_CAPI SigDspMagnitudeSpectrumD* sigdsp_magnitudespectrum_create_d(void);
SIGDSP_CAPI void sigdsp_magnitudespectrum_destroy_d(SigDspMagnitudeSpectrumD* spectrum);
SIGDSP_CAPI SigDspResult sigdsp_magnitudespectrum_init_d(SigDspMagnitudeSpectrumD* spectrum, size_t fftSize, int window);
SIGDSP_CAPI size_t sigdsp_magnitudespectrum_get_fft_size_d(const SigDspMagnitudeSpectrumD* spectrum);
SIGDSP_CAPI size_t sigdsp_magnitudespectrum_get_num_bins_d(const SigDspMagnitudeSpectrumD* spectrum);
SIGDSP_CAPI SigDspResult sigdsp_magnitudespectrum_compute_d(SigDspMagnitudeSpectrumD* spectrum, const double* input,
	size_t inputCount, double* magnitudes, size_t magnitudeCount);

// EnvelopeFollower (SigDsp/EnvelopeFollower.h)

typedef struct SigDspEnvelopeFollowerF SigDspEnvelopeFollowerF;
typedef struct SigDspEnvelopeFollowerD SigDspEnvelopeFollowerD;

// What a sample's level is: |x|, x * x, or x as it is
typedef enum SigDspEnvelopeDetection
{
	SIGDSP_ENVELOPE_DETECTION_ABSOLUTE = 0,
	SIGDSP_ENVELOPE_DETECTION_SQUARED = 1,
	SIGDSP_ENVELOPE_DETECTION_AS_IS = 2
} SigDspEnvelopeDetection;

SIGDSP_CAPI SigDspEnvelopeFollowerF* sigdsp_envelopefollower_create_f(void);
SIGDSP_CAPI void sigdsp_envelopefollower_destroy_f(SigDspEnvelopeFollowerF* follower);
// Times in milliseconds, at least 0 (0 follows at once). Keeps the current envelope.
SIGDSP_CAPI SigDspResult sigdsp_envelopefollower_init_f(SigDspEnvelopeFollowerF* follower, double sampleRate, double attackMs,
	double releaseMs, int detection);
SIGDSP_CAPI void sigdsp_envelopefollower_reset_f(SigDspEnvelopeFollowerF* follower, float value);
SIGDSP_CAPI float sigdsp_envelopefollower_get_value_f(const SigDspEnvelopeFollowerF* follower);
// Follows count samples; returns the envelope after the last
SIGDSP_CAPI float sigdsp_envelopefollower_process_f(SigDspEnvelopeFollowerF* follower, const float* input, size_t count);
// The envelope after each sample into envelope (count samples; may be the same buffer as input)
SIGDSP_CAPI void sigdsp_envelopefollower_process_envelope_f(SigDspEnvelopeFollowerF* follower, const float* input,
	float* envelope, size_t count);

SIGDSP_CAPI SigDspEnvelopeFollowerD* sigdsp_envelopefollower_create_d(void);
SIGDSP_CAPI void sigdsp_envelopefollower_destroy_d(SigDspEnvelopeFollowerD* follower);
SIGDSP_CAPI SigDspResult sigdsp_envelopefollower_init_d(SigDspEnvelopeFollowerD* follower, double sampleRate, double attackMs,
	double releaseMs, int detection);
SIGDSP_CAPI void sigdsp_envelopefollower_reset_d(SigDspEnvelopeFollowerD* follower, double value);
SIGDSP_CAPI double sigdsp_envelopefollower_get_value_d(const SigDspEnvelopeFollowerD* follower);
SIGDSP_CAPI double sigdsp_envelopefollower_process_d(SigDspEnvelopeFollowerD* follower, const double* input, size_t count);
SIGDSP_CAPI void sigdsp_envelopefollower_process_envelope_d(SigDspEnvelopeFollowerD* follower, const double* input,
	double* envelope, size_t count);

// TimeStretcher (SigDsp/TimeStretcher.h): a recording played at a speed, with a pitch shift

typedef struct SigDspTimeStretcherF SigDspTimeStretcherF;
typedef struct SigDspTimeStretcherD SigDspTimeStretcherD;

SIGDSP_CAPI SigDspTimeStretcherF* sigdsp_timestretcher_create_f(void);
SIGDSP_CAPI void sigdsp_timestretcher_destroy_f(SigDspTimeStretcherF* stretcher);
// Allocates; goes to the source's start
SIGDSP_CAPI SigDspResult sigdsp_timestretcher_init_f(SigDspTimeStretcherF* stretcher, double sampleRate);
// 0.25 to 4 (clamped)
SIGDSP_CAPI void sigdsp_timestretcher_set_speed_f(SigDspTimeStretcherF* stretcher, double speed);
SIGDSP_CAPI double sigdsp_timestretcher_get_speed_f(const SigDspTimeStretcherF* stretcher);
SIGDSP_CAPI void sigdsp_timestretcher_set_semitones_f(SigDspTimeStretcherF* stretcher, float semitones);
// 20 to 250 ms (clamped); 0: the automatic window, which follows the speed (the default)
SIGDSP_CAPI void sigdsp_timestretcher_set_window_ms_f(SigDspTimeStretcherF* stretcher, double windowMs);
// Goes to a source frame; the next process starts there
SIGDSP_CAPI void sigdsp_timestretcher_set_position_f(SigDspTimeStretcherF* stretcher, double frame);
// The source frame being heard, as attacks land
SIGDSP_CAPI double sigdsp_timestretcher_get_position_f(const SigDspTimeStretcherF* stretcher);
// Plays the source (the whole recording, sourceFrames long, numChannels channels; the same every call) onward into
// numFrames frames of output; returns the frames played from inside the source (fewer at its end)
SIGDSP_CAPI size_t sigdsp_timestretcher_process_f(SigDspTimeStretcherF* stretcher, const float* const* source,
	size_t sourceFrames, float* const* output, size_t numChannels, size_t numFrames);

SIGDSP_CAPI SigDspTimeStretcherD* sigdsp_timestretcher_create_d(void);
SIGDSP_CAPI void sigdsp_timestretcher_destroy_d(SigDspTimeStretcherD* stretcher);
SIGDSP_CAPI SigDspResult sigdsp_timestretcher_init_d(SigDspTimeStretcherD* stretcher, double sampleRate);
SIGDSP_CAPI void sigdsp_timestretcher_set_speed_d(SigDspTimeStretcherD* stretcher, double speed);
SIGDSP_CAPI double sigdsp_timestretcher_get_speed_d(const SigDspTimeStretcherD* stretcher);
SIGDSP_CAPI void sigdsp_timestretcher_set_semitones_d(SigDspTimeStretcherD* stretcher, float semitones);
SIGDSP_CAPI void sigdsp_timestretcher_set_window_ms_d(SigDspTimeStretcherD* stretcher, double windowMs);
SIGDSP_CAPI void sigdsp_timestretcher_set_position_d(SigDspTimeStretcherD* stretcher, double frame);
SIGDSP_CAPI double sigdsp_timestretcher_get_position_d(const SigDspTimeStretcherD* stretcher);
SIGDSP_CAPI size_t sigdsp_timestretcher_process_d(SigDspTimeStretcherD* stretcher, const double* const* source,
	size_t sourceFrames, double* const* output, size_t numChannels, size_t numFrames);

// Resampler (SigDsp/Resampler.h): streaming sample-rate conversion of one channel

typedef struct SigDspResamplerF SigDspResamplerF;
typedef struct SigDspResamplerD SigDspResamplerD;

SIGDSP_CAPI SigDspResamplerF* sigdsp_resampler_create_f(void);
SIGDSP_CAPI void sigdsp_resampler_destroy_f(SigDspResamplerF* resampler);
// Allocates. The options as ResamplerOptions: transitionBand 0.05 / attenuationDb 110 / linear phase (minimumPhase 0)
// for files, 0.1 / 100 / minimum phase (1) for real time.
SIGDSP_CAPI SigDspResult sigdsp_resampler_init_f(SigDspResamplerF* resampler, double inputRate, double outputRate,
	size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);
SIGDSP_CAPI void sigdsp_resampler_reset_f(SigDspResamplerF* resampler);
// The most output samples a process call gives for inputCount input samples
SIGDSP_CAPI size_t sigdsp_resampler_get_max_output_samples_f(const SigDspResamplerF* resampler, size_t inputCount);
// The delay from input to output, in output samples
SIGDSP_CAPI double sigdsp_resampler_get_latency_samples_f(const SigDspResamplerF* resampler);
// Converts input, writing the output samples it completes to output (outputCapacity at least the max output samples
// for inputCount) and their count to produced
SIGDSP_CAPI SigDspResult sigdsp_resampler_process_f(SigDspResamplerF* resampler, const float* input, size_t inputCount,
	float* output, size_t outputCapacity, size_t* produced);

SIGDSP_CAPI SigDspResamplerD* sigdsp_resampler_create_d(void);
SIGDSP_CAPI void sigdsp_resampler_destroy_d(SigDspResamplerD* resampler);
SIGDSP_CAPI SigDspResult sigdsp_resampler_init_d(SigDspResamplerD* resampler, double inputRate, double outputRate,
	size_t maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);
SIGDSP_CAPI void sigdsp_resampler_reset_d(SigDspResamplerD* resampler);
SIGDSP_CAPI size_t sigdsp_resampler_get_max_output_samples_d(const SigDspResamplerD* resampler, size_t inputCount);
SIGDSP_CAPI double sigdsp_resampler_get_latency_samples_d(const SigDspResamplerD* resampler);
SIGDSP_CAPI SigDspResult sigdsp_resampler_process_d(SigDspResamplerD* resampler, const double* input, size_t inputCount,
	double* output, size_t outputCapacity, size_t* produced);

#ifdef __cplusplus
}
#endif
