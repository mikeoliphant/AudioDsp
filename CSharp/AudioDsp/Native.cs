using System.Numerics;
using System.Runtime.InteropServices;

namespace AudioDsp
{
    // The C API (CAPI/AudioDspCAPI.h). Handles are passed as NativeHandle; arrays as pointers.
    internal static unsafe partial class Native
    {
        const string Library = AudioDspLibrary.BaselineName;

        // Runs before the first import is called: from then on the resolver picks the build
        static Native()
        {
            NativeLibrary.SetDllImportResolver(typeof(Native).Assembly, AudioDspLibrary.Resolve);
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

            string message = GetString(audiodsp_get_last_error());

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
                throw new NotSupportedException($"AudioDsp works with float and double samples, not {typeof(T).Name}");
        }

        [LibraryImport(Library)]
        internal static partial nint audiodsp_get_version();

        [LibraryImport(Library)]
        internal static partial nint audiodsp_get_instruction_set();

        [LibraryImport(Library)]
        internal static partial nint audiodsp_get_last_error();

        // PitchShifter

        [LibraryImport(Library)]
        internal static partial nint audiodsp_pitchshifter_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_destroy_f(nint shifter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchshifter_init_f(NativeHandle shifter, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_reset_f(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_set_semitones_f(NativeHandle shifter, float semitones);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchshifter_set_window_f(NativeHandle shifter, int window);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_set_mix_f(NativeHandle shifter, float mix);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchshifter_get_latency_samples_f(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_process_f(NativeHandle shifter, float** input, float** output,
            nuint numChannels, nuint numFrames);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_pitchshifter_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_destroy_d(nint shifter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchshifter_init_d(NativeHandle shifter, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_reset_d(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_set_semitones_d(NativeHandle shifter, float semitones);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchshifter_set_window_d(NativeHandle shifter, int window);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_set_mix_d(NativeHandle shifter, float mix);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchshifter_get_latency_samples_d(NativeHandle shifter);

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchshifter_process_d(NativeHandle shifter, double** input, double** output,
            nuint numChannels, nuint numFrames);

        // PitchDetector

        [LibraryImport(Library)]
        internal static partial nint audiodsp_pitchdetector_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchdetector_destroy_f(nint detector);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchdetector_init_f(NativeHandle detector, double sampleRate, nuint windowSize);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchdetector_get_window_size_f(NativeHandle detector);

        [LibraryImport(Library)]
        internal static partial float audiodsp_pitchdetector_detect_pitch_f(NativeHandle detector, float* window, nuint count);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_pitchdetector_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_pitchdetector_destroy_d(nint detector);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_pitchdetector_init_d(NativeHandle detector, double sampleRate, nuint windowSize);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchdetector_get_window_size_d(NativeHandle detector);

        [LibraryImport(Library)]
        internal static partial double audiodsp_pitchdetector_detect_pitch_d(NativeHandle detector, double* window, nuint count);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchdetector_detect_peaks_f(NativeHandle detector, float* window, nuint count,
            PitchPeak<float>* peaks, nuint maxPeaks, float minCorrelation, double minFrequency);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchdetector_detect_peaks_d(NativeHandle detector, double* window, nuint count,
            PitchPeak<double>* peaks, nuint maxPeaks, double minCorrelation, double minFrequency);

        // Resample

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_get_resampled_length(nuint inputCount, double inputRate, double outputRate);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resample_f(float* input, nuint inputCount, double inputRate, double outputRate, double transitionBand,
            double attenuationDb, int minimumPhase, float* output, nuint outputCapacity);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resample_d(double* input, nuint inputCount, double inputRate, double outputRate, double transitionBand,
            double attenuationDb, int minimumPhase, double* output, nuint outputCapacity);

        // RateAdapter

        [LibraryImport(Library)]
        internal static partial nint audiodsp_rateadapter_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_rateadapter_destroy_f(nint adapter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_init_f(NativeHandle adapter, double outerRate, double innerRate, nuint maxBlock, double transitionBand,
            double attenuationDb, int minimumPhase);

        [LibraryImport(Library)]
        internal static partial void audiodsp_rateadapter_reset_f(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_rateadapter_get_max_inner_block_f(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial double audiodsp_rateadapter_get_latency_samples_f(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_to_inner_f(NativeHandle adapter, float* input, nuint inputCount, float** inner,
            nuint* innerCount);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_from_inner_f(NativeHandle adapter, float* inner, nuint innerCount, float* output,
            nuint outputCount);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_rateadapter_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_rateadapter_destroy_d(nint adapter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_init_d(NativeHandle adapter, double outerRate, double innerRate, nuint maxBlock, double transitionBand,
            double attenuationDb, int minimumPhase);

        [LibraryImport(Library)]
        internal static partial void audiodsp_rateadapter_reset_d(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_rateadapter_get_max_inner_block_d(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial double audiodsp_rateadapter_get_latency_samples_d(NativeHandle adapter);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_to_inner_d(NativeHandle adapter, double* input, nuint inputCount, double** inner,
            nuint* innerCount);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_rateadapter_from_inner_d(NativeHandle adapter, double* inner, nuint innerCount, double* output,
            nuint outputCount);

        // ConvolutionKernel

        [LibraryImport(Library)]
        internal static partial nint audiodsp_convolutionkernel_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolutionkernel_destroy_f(nint kernel);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolutionkernel_init_f(NativeHandle kernel, float* impulse, nuint impulseCount,
            nuint headBlockSize, nuint stageGrowth, nuint maxBlockSize);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_length_f(NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_num_stages_f(NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_block_size_f(NativeHandle kernel, nuint stage);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_convolutionkernel_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolutionkernel_destroy_d(nint kernel);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolutionkernel_init_d(NativeHandle kernel, double* impulse, nuint impulseCount,
            nuint headBlockSize, nuint stageGrowth, nuint maxBlockSize);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_length_d(NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_num_stages_d(NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_convolutionkernel_get_block_size_d(NativeHandle kernel, nuint stage);

        // Convolver

        [LibraryImport(Library)]
        internal static partial nint audiodsp_convolver_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_destroy_f(nint convolver);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolver_set_kernel_f(NativeHandle convolver, NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolver_set_use_worker_f(NativeHandle convolver, int useWorker);

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_reset_f(NativeHandle convolver);

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_process_f(NativeHandle convolver, float* input, float* output, nuint count);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_convolver_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_destroy_d(nint convolver);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolver_set_kernel_d(NativeHandle convolver, NativeHandle kernel);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_convolver_set_use_worker_d(NativeHandle convolver, int useWorker);

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_reset_d(NativeHandle convolver);

        [LibraryImport(Library)]
        internal static partial void audiodsp_convolver_process_d(NativeHandle convolver, double* input, double* output, nuint count);

        // Helpers of PitchShifter, TimeStretcher and RealFFT

        [LibraryImport(Library)]
        internal static partial int audiodsp_pitchshifter_get_window_ms(int window);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchshifter_get_window_samples(int window, double sampleRate);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_pitchshifter_get_min_delay_samples(double sampleRate);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_auto_window_ms(double speed);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_window_ms_f(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial int audiodsp_realfft_is_valid_size_f(nuint size);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_window_ms_d(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial int audiodsp_realfft_is_valid_size_d(nuint size);

        // RealFFT

        [LibraryImport(Library)]
        internal static partial nint audiodsp_realfft_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_realfft_destroy_f(nint fft);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_init_f(NativeHandle fft, nuint size);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_realfft_get_size_f(NativeHandle fft);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_realfft_get_num_bins_f(NativeHandle fft);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_forward_f(NativeHandle fft, float* time, nuint timeCount, float* spectrum,
            nuint binCount);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_inverse_f(NativeHandle fft, float* spectrum, nuint binCount, float* time,
            nuint timeCount);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_realfft_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_realfft_destroy_d(nint fft);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_init_d(NativeHandle fft, nuint size);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_realfft_get_size_d(NativeHandle fft);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_realfft_get_num_bins_d(NativeHandle fft);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_forward_d(NativeHandle fft, double* time, nuint timeCount, double* spectrum,
            nuint binCount);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_realfft_inverse_d(NativeHandle fft, double* spectrum, nuint binCount, double* time,
            nuint timeCount);

        // MagnitudeSpectrum

        [LibraryImport(Library)]
        internal static partial nint audiodsp_magnitudespectrum_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_magnitudespectrum_destroy_f(nint spectrum);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_magnitudespectrum_init_f(NativeHandle spectrum, nuint fftSize, int window);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_magnitudespectrum_get_fft_size_f(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_magnitudespectrum_get_num_bins_f(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_magnitudespectrum_compute_f(NativeHandle spectrum, float* input, nuint inputCount,
            float* magnitudes, nuint magnitudeCount);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_magnitudespectrum_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_magnitudespectrum_destroy_d(nint spectrum);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_magnitudespectrum_init_d(NativeHandle spectrum, nuint fftSize, int window);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_magnitudespectrum_get_fft_size_d(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_magnitudespectrum_get_num_bins_d(NativeHandle spectrum);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_magnitudespectrum_compute_d(NativeHandle spectrum, double* input, nuint inputCount,
            double* magnitudes, nuint magnitudeCount);

        // EnvelopeFollower

        [LibraryImport(Library)]
        internal static partial nint audiodsp_envelopefollower_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_destroy_f(nint follower);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_envelopefollower_init_f(NativeHandle follower, double sampleRate, double attackMs,
            double releaseMs, int detection);

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_reset_f(NativeHandle follower, float value);

        [LibraryImport(Library)]
        internal static partial float audiodsp_envelopefollower_get_value_f(NativeHandle follower);

        [LibraryImport(Library)]
        internal static partial float audiodsp_envelopefollower_process_f(NativeHandle follower, float* input, nuint count);

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_process_envelope_f(NativeHandle follower, float* input,
            float* envelope, nuint count);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_envelopefollower_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_destroy_d(nint follower);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_envelopefollower_init_d(NativeHandle follower, double sampleRate, double attackMs,
            double releaseMs, int detection);

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_reset_d(NativeHandle follower, double value);

        [LibraryImport(Library)]
        internal static partial double audiodsp_envelopefollower_get_value_d(NativeHandle follower);

        [LibraryImport(Library)]
        internal static partial double audiodsp_envelopefollower_process_d(NativeHandle follower, double* input, nuint count);

        [LibraryImport(Library)]
        internal static partial void audiodsp_envelopefollower_process_envelope_d(NativeHandle follower, double* input,
            double* envelope, nuint count);

        // TimeStretcher

        [LibraryImport(Library)]
        internal static partial nint audiodsp_timestretcher_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_destroy_f(nint stretcher);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_timestretcher_init_f(NativeHandle stretcher, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_speed_f(NativeHandle stretcher, double speed);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_speed_f(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_semitones_f(NativeHandle stretcher, float semitones);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_window_ms_f(NativeHandle stretcher, double windowMs);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_position_f(NativeHandle stretcher, double frame);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_position_f(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_timestretcher_process_f(NativeHandle stretcher, float** source, nuint sourceFrames,
            float** output, nuint numChannels, nuint numFrames);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_timestretcher_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_destroy_d(nint stretcher);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_timestretcher_init_d(NativeHandle stretcher, double sampleRate);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_speed_d(NativeHandle stretcher, double speed);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_speed_d(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_semitones_d(NativeHandle stretcher, float semitones);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_window_ms_d(NativeHandle stretcher, double windowMs);

        [LibraryImport(Library)]
        internal static partial void audiodsp_timestretcher_set_position_d(NativeHandle stretcher, double frame);

        [LibraryImport(Library)]
        internal static partial double audiodsp_timestretcher_get_position_d(NativeHandle stretcher);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_timestretcher_process_d(NativeHandle stretcher, double** source, nuint sourceFrames,
            double** output, nuint numChannels, nuint numFrames);

        // Resampler

        [LibraryImport(Library)]
        internal static partial nint audiodsp_resampler_create_f();

        [LibraryImport(Library)]
        internal static partial void audiodsp_resampler_destroy_f(nint resampler);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resampler_init_f(NativeHandle resampler, double inputRate, double outputRate,
            nuint maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);

        [LibraryImport(Library)]
        internal static partial void audiodsp_resampler_reset_f(NativeHandle resampler);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_resampler_get_max_output_samples_f(NativeHandle resampler, nuint inputCount);

        [LibraryImport(Library)]
        internal static partial double audiodsp_resampler_get_latency_samples_f(NativeHandle resampler);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resampler_process_f(NativeHandle resampler, float* input, nuint inputCount,
            float* output, nuint outputCapacity, nuint* produced);

        [LibraryImport(Library)]
        internal static partial nint audiodsp_resampler_create_d();

        [LibraryImport(Library)]
        internal static partial void audiodsp_resampler_destroy_d(nint resampler);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resampler_init_d(NativeHandle resampler, double inputRate, double outputRate,
            nuint maxInputBlock, double transitionBand, double attenuationDb, int minimumPhase);

        [LibraryImport(Library)]
        internal static partial void audiodsp_resampler_reset_d(NativeHandle resampler);

        [LibraryImport(Library)]
        internal static partial nuint audiodsp_resampler_get_max_output_samples_d(NativeHandle resampler, nuint inputCount);

        [LibraryImport(Library)]
        internal static partial double audiodsp_resampler_get_latency_samples_d(NativeHandle resampler);

        [LibraryImport(Library)]
        internal static partial Result audiodsp_resampler_process_d(NativeHandle resampler, double* input, nuint inputCount,
            double* output, nuint outputCapacity, nuint* produced);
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
