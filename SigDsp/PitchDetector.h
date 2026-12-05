#pragma once

// Monophonic pitch detector: autocorrelation by FFT, then the first strong peak after the first dip.
//
// From Bazz's PitchDetector (the user's). The window is zero-padded to twice its length (so the circular
// autocorrelation is the linear one), and its power spectrum transformed back gives the autocorrelation. The search
// starts once the autocorrelation has first gone negative, which skips the lobe around lag 0. Two additions to Bazz's
// version:
//   - The period is the first peak within 93% of the highest (as in McLeod's pitch method), not the highest: at whole-
//     sample lags the peak at twice the period can come out on top, an octave down (high notes: E6 did).
//   - The peak is refined to a fraction of a sample by parabolic interpolation (a whole-sample lag is ~12 cents coarse
//     at 330 Hz at 48 kHz).
// On synthetic plucked notes B0-E6 it agrees with Stompbox's MPM detector to a thousandth of a cent, at a quarter of the
// time. There is no confidence measure: noise still gets a pitch, so callers gate (Bazz on onsets; Stompbox's tuner
// UI ignores pitches below 20 Hz).
//
// Init() allocates; DetectPitch() doesn't.

#include <cstddef>
#include <complex>
#include <span>

#include "Sample.h"
#include "AlignedVector.h"
#include "RealFFT.h"

namespace SigDsp
{

template <Sample T>
class PitchDetector
{
public:
	// The window is the number of samples each detection looks at. It must hold at least two periods of the lowest
	// pitch to detect (4096 at 48 kHz reaches about 25 Hz).
	void Init(double sampleRate, size_t windowSize);

	size_t GetWindowSize() const
	{
		return windowSize;
	}

	// The pitch in Hz of the GetWindowSize() samples in window (oldest first), or 0 if there is none
	T DetectPitch(std::span<const T> window);

private:
	double sampleRate = 0.0;
	size_t windowSize = 0;

	RealFFT<T> fft;
	AlignedVector<T> time;
	AlignedVector<std::complex<T>> spectrum;
	AlignedVector<T> autocorrelation;
};

extern template class PitchDetector<float>;
extern template class PitchDetector<double>;

}
