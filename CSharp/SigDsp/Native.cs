using System.Numerics;
using System.Runtime.InteropServices;

namespace SigDsp
{
    // The C API (CAPI/SigDspCAPI.h). Handles are passed as NativeHandle; arrays as pointers.
    internal static unsafe partial class Native
    {
        const string Library = SigDspLibrary.BaselineName;

        // Runs before the first import is called: from then on the resolver picks the build
        static Native()
        {
            NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, SigDspLibrary.Resolve);
        }

        internal enum Result
        {
            Ok = 0,
            InvalidArgument = 1,
            OutOfMemory = 2,
            Error = 3
        }

        internal static string GetString(nint text)
        {
            return Marshal.PtrToStringUTF8(text) ?? "";
        }

        // Throws for a failed call, with the library's reason
        internal static void Check(Result result)
        {
            if (result == Result.Ok)
                return;

            string message = GetString(sigdsp_get_last_error());

            throw result switch
            {
                Result.InvalidArgument => new ArgumentException(message),
                Result.OutOfMemory => new OutOfMemoryException(message),
                _ => new InvalidOperationException(message)
            };
        }

        // Wraps a new native object, throwing if creating it failed
        internal static NativeHandle Wrap(nint handle, Action<nint> destroy)
        {
            if (handle == 0)
                Check(Result.OutOfMemory);

            return new NativeHandle(handle, destroy);
        }

        // Only float and double have native instances
        internal static void CheckSampleType<T>() where T : unmanaged, IFloatingPointIeee754<T>
        {
            if ((typeof(T) != typeof(float)) && (typeof(T) != typeof(double)))
                throw new NotSupportedException($"SigDsp works with float and double samples, not {typeof(T).Name}");
        }

        [LibraryImport(Library)]
        internal static partial nint sigdsp_get_version();

        [LibraryImport(Library)]
        internal static partial nint sigdsp_get_instruction_set();

        [LibraryImport(Library)]
        internal static partial nint sigdsp_get_last_error();

        // PitchShifter

        [LibraryImport(Library)]
        internal static partial nint sigdsp_pitchshifter_create_f();

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_destroy_f(nint shifter);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchshifter_init_f(NativeHandle shifter, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_reset_f(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_set_semitones_f(NativeHandle shifter, float semitones);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchshifter_set_window_f(NativeHandle shifter, int window);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_set_mix_f(NativeHandle shifter, float mix);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchshifter_get_latency_samples_f(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_process_f(NativeHandle shifter, float** input, float** output,
            nuint numChannels, nuint numFrames);

        [LibraryImport(Library)]
        internal static partial nint sigdsp_pitchshifter_create_d();

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_destroy_d(nint shifter);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchshifter_init_d(NativeHandle shifter, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_reset_d(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_set_semitones_d(NativeHandle shifter, float semitones);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchshifter_set_window_d(NativeHandle shifter, int window);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_set_mix_d(NativeHandle shifter, float mix);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchshifter_get_latency_samples_d(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchshifter_process_d(NativeHandle shifter, double** input, double** output,
            nuint numChannels, nuint numFrames);

        // PitchDetector

        [LibraryImport(Library)]
        internal static partial nint sigdsp_pitchdetector_create_f();

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchdetector_destroy_f(nint detector);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchdetector_init_f(NativeHandle detector, double sampleRate, nuint windowSize);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchdetector_get_window_size_f(NativeHandle detector);

        [LibraryImport(Library)]
        internal static partial float sigdsp_pitchdetector_detect_pitch_f(NativeHandle detector, float* window, nuint count);

        [LibraryImport(Library)]
        internal static partial nint sigdsp_pitchdetector_create_d();

        [LibraryImport(Library)]
        internal static partial void sigdsp_pitchdetector_destroy_d(nint detector);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_pitchdetector_init_d(NativeHandle detector, double sampleRate, nuint windowSize);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchdetector_get_window_size_d(NativeHandle detector);

        [LibraryImport(Library)]
        internal static partial double sigdsp_pitchdetector_detect_pitch_d(NativeHandle detector, double* window, nuint count);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchdetector_detect_peaks_f(NativeHandle detector, float* window, nuint count,
            PitchPeak<float>* peaks, nuint maxPeaks, float minCorrelation, double minFrequency);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_pitchdetector_detect_peaks_d(NativeHandle detector, double* window, nuint count,
            PitchPeak<double>* peaks, nuint maxPeaks, double minCorrelation, double minFrequency);

        // MagnitudeSpectrum

        [LibraryImport(Library)]
        internal static partial nint sigdsp_magnitudespectrum_create_f();

        [LibraryImport(Library)]
        internal static partial void sigdsp_magnitudespectrum_destroy_f(nint spectrum);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_magnitudespectrum_init_f(NativeHandle spectrum, nuint fftSize, int window);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_magnitudespectrum_get_fft_size_f(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_magnitudespectrum_get_num_bins_f(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_magnitudespectrum_compute_f(NativeHandle spectrum, float* input, nuint inputCount,
            float* magnitudes, nuint magnitudeCount);

        [LibraryImport(Library)]
        internal static partial nint sigdsp_magnitudespectrum_create_d();

        [LibraryImport(Library)]
        internal static partial void sigdsp_magnitudespectrum_destroy_d(nint spectrum);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_magnitudespectrum_init_d(NativeHandle spectrum, nuint fftSize, int window);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_magnitudespectrum_get_fft_size_d(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial nuint sigdsp_magnitudespectrum_get_num_bins_d(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_magnitudespectrum_compute_d(NativeHandle spectrum, double* input, nuint inputCount,
            double* magnitudes, nuint magnitudeCount);

        // EnvelopeFollower

        [LibraryImport(Library)]
        internal static partial nint sigdsp_envelopefollower_create_f();

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_destroy_f(nint follower);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_envelopefollower_init_f(NativeHandle follower, double sampleRate, double attackMs,
            double releaseMs, int detection);

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_reset_f(NativeHandle follower, float value);

        [LibraryImport(Library)]
        internal static partial float sigdsp_envelopefollower_get_value_f(NativeHandle follower);

        [LibraryImport(Library)]
        internal static partial float sigdsp_envelopefollower_process_f(NativeHandle follower, float* input, nuint count);

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_process_envelope_f(NativeHandle follower, float* input,
            float* envelope, nuint count);

        [LibraryImport(Library)]
        internal static partial nint sigdsp_envelopefollower_create_d();

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_destroy_d(nint follower);

        [LibraryImport(Library)]
        internal static partial Result sigdsp_envelopefollower_init_d(NativeHandle follower, double sampleRate, double attackMs,
            double releaseMs, int detection);

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_reset_d(NativeHandle follower, double value);

        [LibraryImport(Library)]
        internal static partial double sigdsp_envelopefollower_get_value_d(NativeHandle follower);

        [LibraryImport(Library)]
        internal static partial double sigdsp_envelopefollower_process_d(NativeHandle follower, double* input, nuint count);

        [LibraryImport(Library)]
        internal static partial void sigdsp_envelopefollower_process_envelope_d(NativeHandle follower, double* input,
            double* envelope, nuint count);
    }

    // A native object, destroyed when disposed (or finalized, if it never was)
    internal class NativeHandle : System.Runtime.InteropServices.SafeHandle
    {
        readonly Action<nint> destroy;

        public NativeHandle() :
            base(0, true)
        {
            destroy = _ => { };
        }

        public NativeHandle(nint handle, Action<nint> destroy) :
            base(0, true)
        {
            SetHandle(handle);

            this.destroy = destroy;
        }

        public override bool IsInvalid => (handle == 0);

        protected override bool ReleaseHandle()
        {
            destroy(handle);

            return true;
        }
    }
}
