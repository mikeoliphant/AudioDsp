// A quick check that the C# wrapper loads the right native library and that it works: detects a 440 Hz tone, and takes a
// sine through the FFT and back. CI runs
// it on every platform against the CMake build (this project) and against the NuGet package (package.yml's smoke job
// builds this file in a consumer project). Run it with AUDIODSP_FORCE_BASELINE=1 to check the baseline build too.
using System.Numerics;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics.X86;
using AudioDsp;

const double rate = 48000;
const int windowSize = 4096;

float[] window = new float[windowSize];

for (int i = 0; i < windowSize; i++)
    window[i] = (float)Math.Sin(2 * Math.PI * 440 * i / rate);

using var detector = new PitchDetector<float>();

detector.Init(rate, windowSize);

float pitch = detector.DetectPitch(window);

Console.WriteLine($"AudioDsp {AudioDspLibrary.Version}, {AudioDspLibrary.LoadedLibrary} ({AudioDspLibrary.InstructionSet}): {pitch:F2} Hz");

// The build the wrapper should have chosen
bool forced = Environment.GetEnvironmentVariable(AudioDspLibrary.ForceBaselineVariable) == "1";
bool avx2 = !forced && (RuntimeInformation.ProcessArchitecture == Architecture.X64) && Avx2.IsSupported && Fma.IsSupported;
string expected = avx2 ? AudioDspLibrary.Avx2Name : AudioDspLibrary.BaselineName;

if (AudioDspLibrary.LoadedLibrary != expected)
{
    Console.WriteLine($"expected {expected}");

    return 1;
}

if (Math.Abs(pitch - 440) > 1)
{
    Console.WriteLine("expected 440 Hz");

    return 1;
}

return (CheckFFT<float>(1e-5) && CheckFFT<double>(1e-13)) ? 0 : 1;

static bool CheckFFT<T>(double tolerance) where T : unmanaged, IFloatingPointIeee754<T>
{
    const int size = 1024;
    const int toneBin = 100;

    using var fft = new RealFFT<T>();

    fft.Init(size);

    T[] time = new T[size];
    T[] back = new T[size];
    var spectrum = new SpectrumBin<T>[fft.NumBins];

    // A sine, whose bin is -size / 2 in the imaginary part, so its sign is checked too
    for (int i = 0; i < size; i++)
        time[i] = T.CreateChecked(Math.Sin(2 * Math.PI * toneBin * i / size));

    fft.Forward(time, spectrum);
    fft.Inverse(spectrum, back);

    double error = 0;

    for (int i = 0; i < spectrum.Length; i++)
    {
        double expected = (i == toneBin) ? (-size / 2) : 0;

        error = Math.Max(error, Math.Abs(double.CreateChecked(spectrum[i].Real)) / size);
        error = Math.Max(error, Math.Abs(double.CreateChecked(spectrum[i].Imaginary) - expected) / size);
    }

    for (int i = 0; i < size; i++)
        error = Math.Max(error, Math.Abs((double.CreateChecked(back[i]) / size) - double.CreateChecked(time[i])));

    Console.WriteLine($"RealFFT<{typeof(T).Name}>: largest error {error:E1}");

    if ((spectrum.Length == ((size / 2) + 1)) && (error <= tolerance))
        return true;

    Console.WriteLine($"expected {(size / 2) + 1} bins and an error up to {tolerance:E1}");

    return false;
}
