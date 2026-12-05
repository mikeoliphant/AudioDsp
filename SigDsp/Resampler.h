#pragma once

// Sample-rate conversion, by polyphase windowed-sinc interpolation (linear phase).
//
//   std::vector<float> converted = SigDsp::Resample<float>(input, 44100, 48000);
//
// The rate ratio is reduced to integers up / down (44100 to 48000 is 160 / 147) and output sample k is the input
// band-limited and evaluated at time k * down / up input samples: exact, with no drift, for any length. Rates that
// aren't whole numbers are approximated by a fraction. The filter has one phase per output position between two input
// samples (up of them), up to MAX_PHASES; past that it interpolates between neighbouring phases.
//
// Resample() converts a whole signal at once (a file being loaded), treating the signal as silence on either side.
// A streaming resampler for real-time use, on the same filters, is to come.

#include <cstddef>
#include <span>
#include <vector>

#include "Sample.h"

namespace SigDsp
{

struct ResamplerOptions
{
	// The width of the transition band, as a fraction of the lower of the two Nyquist frequencies: the passband runs
	// to (1 - TransitionBand) of it, the stopband starts at it, so nothing aliases. The default is flat to 20.9 kHz at
	// 44.1 kHz; the filter's length (and the time it takes) goes as 1 / TransitionBand.
	double TransitionBand = 0.05;

	// Stopband attenuation, in dB
	double AttenuationDb = 110;
};

// The length of Resample()'s output for an input of inputLength samples: the output samples that fall within it
size_t GetResampledLength(size_t inputLength, double inputRate, double outputRate);

// Throws std::invalid_argument for rates that aren't positive or options out of range
template <Sample T>
std::vector<T> Resample(std::span<const T> input, double inputRate, double outputRate, const ResamplerOptions& options = {});

extern template std::vector<float> Resample<float>(std::span<const float>, double, double, const ResamplerOptions&);
extern template std::vector<double> Resample<double>(std::span<const double>, double, double, const ResamplerOptions&);

}
