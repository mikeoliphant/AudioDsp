#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <stdexcept>

#include "Resampler.h"
#include "AlignedVector.h"
#include "Internal/Simd.h"

namespace SigDsp
{

namespace
{

constexpr uint64_t MAX_PHASES = 1024;

// Rates that aren't whole numbers: the largest denominator of the fraction approximating their ratio
constexpr uint64_t MAX_DENOMINATOR = 1 << 20;

// The output rate over the input rate, in lowest terms: up output samples for every down input samples
struct Ratio
{
	uint64_t up = 1;
	uint64_t down = 1;
};

Ratio GetRatio(double inputRate, double outputRate)
{
	if (!(inputRate > 0) || !(outputRate > 0) || !std::isfinite(inputRate) || !std::isfinite(outputRate))
		throw std::invalid_argument("Sample rates must be positive");

	bool wholeRates = (inputRate == std::floor(inputRate)) && (outputRate == std::floor(outputRate)) &&
		(inputRate < (double)MAX_DENOMINATOR * 4096) && (outputRate < (double)MAX_DENOMINATOR * 4096);

	if (wholeRates)
	{
		uint64_t in = (uint64_t)inputRate;
		uint64_t out = (uint64_t)outputRate;
		uint64_t divisor = std::gcd(in, out);

		return { out / divisor, in / divisor };
	}

	// Continued fraction of output / input, stopping before the denominator gets too large
	double x = outputRate / inputRate;
	uint64_t num0 = 0, num1 = 1;
	uint64_t den0 = 1, den1 = 0;

	for (int term = 0; term < 64; term++)
	{
		double whole = std::floor(x);

		if (whole > (double)MAX_DENOMINATOR * 4096)
			break;

		uint64_t a = (uint64_t)whole;
		uint64_t num = (a * num1) + num0;
		uint64_t den = (a * den1) + den0;

		if (den > MAX_DENOMINATOR)
			break;

		num0 = num1;
		num1 = num;
		den0 = den1;
		den1 = den;

		double fraction = x - whole;

		if (fraction < 1e-12)
			break;

		x = 1 / fraction;
	}

	if ((num1 == 0) || (den1 == 0))
		throw std::invalid_argument("Sample rate ratio out of range");

	return { num1, den1 };
}

// Zeroth-order modified Bessel function of the first kind
double BesselI0(double x)
{
	double sum = 1;
	double term = 1;
	double halfX = x / 2;

	for (int k = 1; k < 200; k++)
	{
		term *= (halfX / k) * (halfX / k);
		sum += term;

		if (term < (sum * 1e-17))
			break;
	}

	return sum;
}

// The filter's phases: row p (of numPhases + 1) holds the taps for an output position p / numPhases of the way from
// one input sample to the next, in the order of the input samples they multiply (oldest first)
template <Sample T>
class PolyphaseFilter
{
public:
	PolyphaseFilter(Ratio ratio, const ResamplerOptions& options) :
		ratio(ratio)
	{
		if (!(options.TransitionBand > 0) || !(options.TransitionBand < 1))
			throw std::invalid_argument("ResamplerOptions::TransitionBand must be between 0 and 1");

		if (!(options.AttenuationDb >= 20) || !(options.AttenuationDb <= 250))
			throw std::invalid_argument("ResamplerOptions::AttenuationDb must be from 20 to 250");

		// In cycles per input sample. Downsampling, the lower Nyquist frequency is the output's.
		double lowerNyquist = 0.5 * std::min(1.0, (double)ratio.up / (double)ratio.down);
		double transition = options.TransitionBand * lowerNyquist;
		double cutoff = lowerNyquist - (transition / 2);
		double attenuation = options.AttenuationDb;

		// Kaiser's formulas for the window's shape and the filter's length
		double beta = (attenuation > 50) ? 0.1102 * (attenuation - 8.7) :
			(0.5842 * std::pow(attenuation - 21, 0.4)) + (0.07886 * (attenuation - 21));
		double length = (attenuation - 7.95) / (14.36 * transition);

		// Rows a multiple of DotProduct()'s block (the extra taps are zero)
		constexpr size_t HALF_BLOCK = Internal::DOT_PRODUCT_BLOCK / 2;

		halfTaps = std::max<size_t>(HALF_BLOCK, (size_t)std::ceil(length / 2));
		halfTaps = ((halfTaps + HALF_BLOCK - 1) / HALF_BLOCK) * HALF_BLOCK;
		numTaps = 2 * halfTaps;
		numPhases = (size_t)std::min(ratio.up, MAX_PHASES);

		table.assign((numPhases + 1) * numTaps, T(0));

		double windowScale = 1 / BesselI0(beta);

		for (size_t phase = 0; phase <= numPhases; phase++)
		{
			double offset = (double)phase / (double)numPhases;
			T* row = table.data() + (phase * numTaps);

			for (size_t tap = 0; tap < numTaps; tap++)
			{
				// Time from this tap's input sample to the output position
				double t = offset + (double)halfTaps - 1 - (double)tap;
				double x = t / (double)halfTaps;

				if (std::abs(x) >= 1)
					continue;

				double arg = 2 * cutoff * t;
				double sinc = (arg == 0) ? 1 : std::sin(M_PI * arg) / (M_PI * arg);

				row[tap] = (T)(2 * cutoff * sinc * BesselI0(beta * std::sqrt(1 - (x * x))) * windowScale);
			}
		}
	}

	// The taps reach halfTaps - 1 input samples before the output position and halfTaps after
	size_t GetHalfTaps() const
	{
		return halfTaps;
	}

	// Output sample index, from input samples starting halfTaps - 1 before its position (rounded down)
	T Compute(uint64_t index, const T* input) const
	{
		uint64_t remainder = (index * ratio.down) % ratio.up;

		if (numPhases == ratio.up)
			return Dot(GetRow((size_t)remainder), input);

		// More positions than phases: between the two nearest
		uint64_t scaled = remainder * numPhases;
		size_t phase = (size_t)(scaled / ratio.up);
		T fraction = (T)(scaled % ratio.up) / (T)ratio.up;
		T a = Dot(GetRow(phase), input);
		T b = Dot(GetRow(phase + 1), input);

		return a + ((b - a) * fraction);
	}

private:
	const T* GetRow(size_t phase) const
	{
		return table.data() + (phase * numTaps);
	}

	T Dot(const T* taps, const T* input) const
	{
		return Internal::DotProduct(taps, input, numTaps);
	}

	Ratio ratio;
	size_t halfTaps = 0;
	size_t numTaps = 0;
	size_t numPhases = 0;
	AlignedVector<T> table;
};

}

size_t GetResampledLength(size_t inputLength, double inputRate, double outputRate)
{
	Ratio ratio = GetRatio(inputRate, outputRate);

	// Output k is at input time k * down / up: those before inputLength
	return (size_t)((((uint64_t)inputLength * ratio.up) + ratio.down - 1) / ratio.down);
}

template <Sample T>
std::vector<T> Resample(std::span<const T> input, double inputRate, double outputRate, const ResamplerOptions& options)
{
	Ratio ratio = GetRatio(inputRate, outputRate);
	PolyphaseFilter<T> filter(ratio, options);

	size_t outputLength = GetResampledLength(input.size(), inputRate, outputRate);
	std::vector<T> output(outputLength);

	// Silence either side, so every output reads a whole row's worth
	size_t halfTaps = filter.GetHalfTaps();
	AlignedVector<T> padded(input.size() + (2 * halfTaps), T(0));

	std::copy(input.begin(), input.end(), padded.begin() + halfTaps);

	for (size_t index = 0; index < outputLength; index++)
	{
		uint64_t position = (index * ratio.down) / ratio.up;

		// padded[halfTaps + position] is input[position]: start halfTaps - 1 before it
		output[index] = filter.Compute(index, padded.data() + position + 1);
	}

	return output;
}

template std::vector<float> Resample<float>(std::span<const float>, double, double, const ResamplerOptions&);
template std::vector<double> Resample<double>(std::span<const double>, double, double, const ResamplerOptions&);

}
