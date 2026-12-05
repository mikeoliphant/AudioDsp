#include <algorithm>
#include <bit>
#include <cassert>
#include <cmath>

#include "PitchDetector.h"

namespace SigDsp
{

// Share of the highest autocorrelation peak the period's peak needs (McLeod's pitch method uses 0.93 too, on its
// normalised autocorrelation)
static constexpr double PEAK_SHARE = 0.93;

template <Sample T>
void PitchDetector<T>::Init(double newSampleRate, size_t newWindowSize)
{
	sampleRate = newSampleRate;
	windowSize = newWindowSize;

	// At least twice the window, so the circular autocorrelation doesn't wrap
	size_t fftSize = std::max((size_t)32, std::bit_ceil(2 * windowSize));

	fft.Init(fftSize);

	// The padding stays zero: DetectPitch() only rewrites the window part
	time.assign(fftSize, T(0));
	spectrum.assign(fft.GetNumBins(), std::complex<T>(0));
	autocorrelation.assign(fftSize, T(0));
}

template <Sample T>
T PitchDetector<T>::DetectPitch(std::span<const T> window)
{
	assert(window.size() >= windowSize);

	if ((windowSize < 4) || (sampleRate <= 0))
		return T(0);

	std::copy(window.begin(), window.begin() + windowSize, time.begin());

	fft.Forward(time, spectrum);

	// The power spectrum transforms back to the autocorrelation (unscaled: only its shape matters here)
	for (auto& bin : spectrum)
		bin = std::complex<T>(std::norm(bin), T(0));

	fft.Inverse(spectrum, autocorrelation);

	const T* r = autocorrelation.data();

	// Search after the autocorrelation first goes negative, up to windowSize - 2 so a peak has a neighbor on each side
	// for the interpolation
	size_t firstLag = 1;
	size_t endLag = windowSize - 1;

	while ((firstLag < endLag) && (r[firstLag] >= T(0)))
		firstLag++;

	T maxValue = T(0);

	for (size_t lag = firstLag; lag < endLag; lag++)
		maxValue = std::max(maxValue, r[lag]);

	if (maxValue <= T(0))
		return T(0);

	// The period is the first peak within PEAK_SHARE of the highest, not the highest itself: at whole-sample lags the
	// peak at twice the period can come out above the true one (an octave down)
	T threshold = (T)PEAK_SHARE * maxValue;
	size_t peakLag = 0;

	for (size_t lag = firstLag; lag < endLag; lag++)
	{
		if ((r[lag] >= threshold) && (r[lag] >= r[lag - 1]) && (r[lag] >= r[lag + 1]))
		{
			peakLag = lag;

			break;
		}
	}

	if (peakLag == 0)
		return T(0);

	// Parabola through the peak and its neighbors
	T a = r[peakLag - 1];
	T b = r[peakLag];
	T c = r[peakLag + 1];
	T denominator = a - (2 * b) + c;
	T offset = (denominator < T(0)) ? std::clamp(T(0.5) * (a - c) / denominator, T(-1), T(1)) : T(0);

	return (T)(sampleRate / ((double)peakLag + (double)offset));
}

template class PitchDetector<float>;
template class PitchDetector<double>;

}
