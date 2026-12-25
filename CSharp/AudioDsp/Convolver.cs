using System.Numerics;

namespace AudioDsp
{
    /// <summary>
    /// How an impulse response is split up (AudioDsp/Convolution.h's ConvolutionOptions). HeadBlockSize: the partition size of the
    /// zero-latency first stage, a power of two from 16. StageGrowth: each later stage's partitions are this many times the
    /// previous stage's, a power of two from 2. MaxBlockSize: the largest partition size.
    /// </summary>
    public readonly record struct ConvolutionOptions(int HeadBlockSize, int StageGrowth, int MaxBlockSize)
    {
        public static ConvolutionOptions Default => new(128, 8, 8192);
    }

    /// <summary>
    /// An impulse response made ready for convolvers (AudioDsp/Convolution.h). It doesn't change, so several can share one (the
    /// channels of a stereo reverb). It can be disposed once they have it. T is float or double.
    /// </summary>
    public unsafe class ConvolutionKernel<T> : IDisposable where T : unmanaged, IFloatingPointIeee754<T>
    {
        readonly NativeHandle handle;

        /// <summary>
        /// Allocates and transforms: not on the audio thread. options: ConvolutionOptions.Default unless given.
        /// </summary>
        public ConvolutionKernel(ReadOnlySpan<T> impulse, ConvolutionOptions? options = null)
        {
            Native.CheckSampleType<T>();

            ConvolutionOptions used = options ?? ConvolutionOptions.Default;

            ArgumentOutOfRangeException.ThrowIfNegative(used.HeadBlockSize, nameof(options));
            ArgumentOutOfRangeException.ThrowIfNegative(used.StageGrowth, nameof(options));
            ArgumentOutOfRangeException.ThrowIfNegative(used.MaxBlockSize, nameof(options));

            if (typeof(T) == typeof(float))
                handle = Native.Wrap(Native.audiodsp_convolutionkernel_create_f(), Native.audiodsp_convolutionkernel_destroy_f);
            else
                handle = Native.Wrap(Native.audiodsp_convolutionkernel_create_d(), Native.audiodsp_convolutionkernel_destroy_d);

            fixed (T* impulseData = impulse)
            {
                if (typeof(T) == typeof(float))
                    Native.Check(Native.audiodsp_convolutionkernel_init_f(handle, (float*)impulseData, (nuint)impulse.Length,
                        (nuint)used.HeadBlockSize, (nuint)used.StageGrowth, (nuint)used.MaxBlockSize));
                else
                    Native.Check(Native.audiodsp_convolutionkernel_init_d(handle, (double*)impulseData, (nuint)impulse.Length,
                        (nuint)used.HeadBlockSize, (nuint)used.StageGrowth, (nuint)used.MaxBlockSize));
            }
        }

        internal NativeHandle Handle => handle;

        /// <summary>
        /// The impulse response's, in samples
        /// </summary>
        public int Length
        {
            get
            {
                if (typeof(T) == typeof(float))
                    return (int)Native.audiodsp_convolutionkernel_get_length_f(handle);

                return (int)Native.audiodsp_convolutionkernel_get_length_d(handle);
            }
        }

        /// <summary>
        /// Stage 0 is the head, which runs on the audio thread
        /// </summary>
        public int NumStages
        {
            get
            {
                if (typeof(T) == typeof(float))
                    return (int)Native.audiodsp_convolutionkernel_get_num_stages_f(handle);

                return (int)Native.audiodsp_convolutionkernel_get_num_stages_d(handle);
            }
        }

        /// <summary>
        /// The partition size of a stage
        /// </summary>
        public int GetBlockSize(int stage)
        {
            ArgumentOutOfRangeException.ThrowIfNegative(stage);
            ArgumentOutOfRangeException.ThrowIfGreaterThanOrEqual(stage, NumStages);

            if (typeof(T) == typeof(float))
                return (int)Native.audiodsp_convolutionkernel_get_block_size_f(handle, (nuint)stage);

            return (int)Native.audiodsp_convolutionkernel_get_block_size_d(handle, (nuint)stage);
        }

        public void Dispose()
        {
            handle.Dispose();

            GC.SuppressFinalize(this);
        }
    }

    /// <summary>
    /// Zero-latency convolution of one channel with an impulse response of any length (AudioDsp/Convolution.h), for any block
    /// size. T is float or double. Process() and Reset() don't allocate; the rest isn't for the audio thread, or while Process()
    /// runs.
    /// </summary>
    public unsafe class Convolver<T> : IDisposable where T : unmanaged, IFloatingPointIeee754<T>
    {
        readonly NativeHandle handle;

        public Convolver()
        {
            Native.CheckSampleType<T>();

            if (typeof(T) == typeof(float))
                handle = Native.Wrap(Native.audiodsp_convolver_create_f(), Native.audiodsp_convolver_destroy_f);
            else
                handle = Native.Wrap(Native.audiodsp_convolver_create_d(), Native.audiodsp_convolver_destroy_d);
        }

        /// <summary>
        /// Makes a kernel of an impulse response, and uses it
        /// </summary>
        public void SetImpulse(ReadOnlySpan<T> impulse, ConvolutionOptions? options = null)
        {
            using ConvolutionKernel<T> kernel = new(impulse, options);

            SetKernel(kernel);
        }

        /// <summary>
        /// Starts from silence with a kernel, or null for none (the output is then silence)
        /// </summary>
        public void SetKernel(ConvolutionKernel<T>? kernel)
        {
            NativeHandle kernelHandle = kernel?.Handle ?? new NativeHandle();

            if (typeof(T) == typeof(float))
                Native.Check(Native.audiodsp_convolver_set_kernel_f(handle, kernelHandle));
            else
                Native.Check(Native.audiodsp_convolver_set_kernel_d(handle, kernelHandle));
        }

        /// <summary>
        /// Whether a long response's later stages run on a thread that all convolvers share, or in steps on the audio thread
        /// (false, the default). The output is the same.
        /// </summary>
        public void SetUseWorker(bool useWorker)
        {
            if (typeof(T) == typeof(float))
                Native.Check(Native.audiodsp_convolver_set_use_worker_f(handle, useWorker ? 1 : 0));
            else
                Native.Check(Native.audiodsp_convolver_set_use_worker_d(handle, useWorker ? 1 : 0));
        }

        /// <summary>
        /// Back to silence
        /// </summary>
        public void Reset()
        {
            if (typeof(T) == typeof(float))
                Native.audiodsp_convolver_reset_f(handle);
            else
                Native.audiodsp_convolver_reset_d(handle);
        }

        /// <summary>
        /// input and output have the same length and may be the same memory
        /// </summary>
        public void Process(ReadOnlySpan<T> input, Span<T> output)
        {
            if (input.Length != output.Length)
                throw new ArgumentException("The input and output must have the same length");

            fixed (T* inputData = input)
            fixed (T* outputData = output)
            {
                if (typeof(T) == typeof(float))
                    Native.audiodsp_convolver_process_f(handle, (float*)inputData, (float*)outputData, (nuint)input.Length);
                else
                    Native.audiodsp_convolver_process_d(handle, (double*)inputData, (double*)outputData, (nuint)input.Length);
            }
        }

        public void Dispose()
        {
            handle.Dispose();

            GC.SuppressFinalize(this);
        }
    }
}
