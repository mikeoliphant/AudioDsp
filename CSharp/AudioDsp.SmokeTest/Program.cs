// A quick check that the C# wrapper loads the right native library and that it works: detects a 440 Hz tone, and
// compares the FFT, the resampling and the convolution with what they should give. CI runs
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

bool ok = CheckFFT<float>(1e-5) & CheckFFT<double>(1e-13);

ok &= CheckResample<float>() & CheckResample<double>();
ok &= CheckRateAdapter<float>() & CheckRateAdapter<double>();
ok &= CheckConvolver<float>(1e-5) & CheckConvolver<double>(1e-12);
ok &= CheckHelpers();

return ok ? 0 : 1;

static bool Report(string what, double error, double tolerance)
{
    bool ok = error <= tolerance;

    Console.WriteLine($"{what}: largest error {error:E1}" + (ok ? "" : $", expected up to {tolerance:E1}"));

    return ok;
}

static T[] Sine<T>(int count, double frequency, double rate, double delay = 0) where T : unmanaged, IFloatingPointIeee754<T>
{
    T[] samples = new T[count];

    for (int i = 0; i < count; i++)
        samples[i] = T.CreateChecked(0.5 * Math.Sin(2 * Math.PI * frequency * (i - delay) / rate));

    return samples;
}

static double LargestDifference<T>(ReadOnlySpan<T> a, ReadOnlySpan<T> b) where T : unmanaged, IFloatingPointIeee754<T>
{
    double largest = (a.Length == b.Length) ? 0 : double.PositiveInfinity;

    for (int i = 0; i < Math.Min(a.Length, b.Length); i++)
        largest = Math.Max(largest, Math.Abs(double.CreateChecked(a[i] - b[i])));

    return largest;
}

static bool CheckResample<T>() where T : unmanaged, IFloatingPointIeee754<T>
{
    T[] output = Resampler<T>.Resample(Sine<T>(48000, 1000, 48000), 48000, 44100);
    T[] expected = Sine<T>(44100, 1000, 44100);

    // Not the ends, where the signal starts and stops
    double error = (output.Length == expected.Length) ? LargestDifference<T>(output.AsSpan(1000, 42000), expected.AsSpan(1000, 42000)) :
        double.PositiveInfinity;

    return Report($"Resample<{typeof(T).Name}>", error, 1e-4);
}

static bool CheckRateAdapter<T>() where T : unmanaged, IFloatingPointIeee754<T>
{
    const int count = 20000;

    T[] input = Sine<T>(count, 200, 48000);
    T[] output = new T[count];

    using var adapter = new RateAdapter<T>();

    // In blocks longer than the largest, and with a processor that does something: the output is halved
    adapter.Init(48000, 44100, 256, ResamplerOptions.Default);

    InnerProcessor<T> halve = samples =>
    {
        for (int i = 0; i < samples.Length; i++)
            samples[i] *= T.CreateChecked(0.5);
    };

    for (int position = 0; position < count; position += 1000)
        adapter.Process(input.AsSpan(position, 1000), output.AsSpan(position, 1000), halve);

    T[] expected = Sine<T>(count, 200, 48000, adapter.GetLatencySamples());

    for (int i = 0; i < count; i++)
        expected[i] *= T.CreateChecked(0.5);

    bool ok = Report($"RateAdapter<{typeof(T).Name}>", LargestDifference<T>(output.AsSpan(2000), expected.AsSpan(2000)), 1e-3);

    // Equal rates: straight through
    adapter.Init(48000, 48000, 256);
    adapter.Process(input, output, samples => { });

    return ok & Report($"RateAdapter<{typeof(T).Name}>, equal rates", LargestDifference<T>(output, input), 0);
}

static bool CheckConvolver<T>(double tolerance) where T : unmanaged, IFloatingPointIeee754<T>
{
    const int count = 12000;

    // Long enough for later stages, which the worker runs
    T[] impulse = new T[5000];
    T[] input = new T[count];

    Random random = new(1);

    for (int i = 0; i < impulse.Length; i++)
        impulse[i] = T.CreateChecked((random.NextDouble() - 0.5) * Math.Exp(-i / 1000.0) / 10);

    for (int i = 0; i < count; i++)
        input[i] = T.CreateChecked(random.NextDouble() - 0.5);

    T[] expected = new T[count];

    for (int i = 0; i < count; i++)
    {
        double sum = 0;

        for (int j = 0; j <= Math.Min(i, impulse.Length - 1); j++)
            sum += double.CreateChecked(impulse[j]) * double.CreateChecked(input[i - j]);

        expected[i] = T.CreateChecked(sum);
    }

    using var kernel = new ConvolutionKernel<T>(impulse);

    bool ok = (kernel.Length == impulse.Length) && (kernel.NumStages > 1) && (kernel.GetBlockSize(0) == 128);

    foreach (bool useWorker in new[] { false, true })
    {
        using var convolver = new Convolver<T>();

        convolver.SetUseWorker(useWorker);
        convolver.SetKernel(kernel);

        T[] output = new T[count];

        for (int position = 0; position < count; position += 333)
        {
            int block = Math.Min(333, count - position);

            convolver.Process(input.AsSpan(position, block), output.AsSpan(position, block));
        }

        ok &= Report($"Convolver<{typeof(T).Name}>" + (useWorker ? ", worker" : ""), LargestDifference<T>(output, expected), tolerance);

        // None: silence
        convolver.SetKernel(null);
        convolver.Process(input, output);

        ok &= LargestDifference<T>(output, new T[count]) == 0;
    }

    if (!ok)
        Console.WriteLine($"Convolver<{typeof(T).Name}> failed");

    return ok;
}

static bool CheckHelpers()
{
    using var stretcher = new TimeStretcher<float>();

    stretcher.Init(48000);

    bool ok = (stretcher.GetWindowMs() == TimeStretcher<float>.AutoWindowMs) &&
        (TimeStretcher<float>.GetAutoWindowMs(0.5) == TimeStretcher<float>.AutoWindowOctaveMs) &&
        (PitchShifter<float>.GetWindowMs(PitchShifterWindow.Ms40) == 40) &&
        (PitchShifter<float>.GetWindowSamples(PitchShifterWindow.Ms20, 48000) == 960) &&
        (PitchShifter<float>.GetMinDelaySamples(48000) == 96) &&
        RealFFT<float>.IsValidSize(1024) && !RealFFT<float>.IsValidSize(1000) && !RealFFT<double>.IsValidSize(7);

    // The library's reasons arrive as exceptions
    try
    {
        using var kernel = new ConvolutionKernel<float>(new float[10], new ConvolutionOptions(100, 8, 8192));

        ok = false;
    }
    catch (ArgumentException)
    {
    }

    Console.WriteLine("Helpers: " + (ok ? "ok" : "failed"));

    return ok;
}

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
        error = Math.Max(error, Math.Abs((double.CreateChecked(back[i] * fft.InverseScale)) - double.CreateChecked(time[i])));

    Console.WriteLine($"RealFFT<{typeof(T).Name}>: largest error {error:E1}");

    if ((spectrum.Length == ((size / 2) + 1)) && (error <= tolerance))
        return true;

    Console.WriteLine($"expected {(size / 2) + 1} bins and an error up to {tolerance:E1}");

    return false;
}
