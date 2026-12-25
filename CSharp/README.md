# AudioDsp for C#

The C# wrapper for AudioDsp's C API (`../CAPI/AudioDspCAPI.h`). See the main README's "C#" section.

```csharp
using AudioDsp;

using var shifter = new PitchShifter<float>();

shifter.Init(48000);
shifter.SetSemitones(7);
shifter.Process(left, right, left, right);      // spans; in place is fine
```

- `T` is `float` or `double` (others throw `NotSupportedException`); each maps to the matching native instance.
- Errors from the native library arrive as `ArgumentException` (bad arguments) or `OutOfMemoryException`.
- `Process()`, `DetectPitch()`, `DetectPeaks()`, `Compute()`, `Forward()` and `Inverse()` don't allocate.
- Classes so far: `PitchShifter<T>`, `TimeStretcher<T>`, `Resampler<T>` (with `ResamplerOptions`; `Resample()` for a whole signal),
  `RateAdapter<T>`, `Convolver<T>` (with `ConvolutionKernel<T>` and `ConvolutionOptions`), `PitchDetector<T>` (with
  `PitchPeak<T>`), `RealFFT<T>` (with `SpectrumBin<T>`), `MagnitudeSpectrum<T>`, `EnvelopeFollower<T>` (block calls only: one native call per sample would cost
  more than the work).
