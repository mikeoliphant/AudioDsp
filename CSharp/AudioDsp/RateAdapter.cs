using System.Numerics;

namespace AudioDsp
{
    /// <summary>
    /// A processor RateAdapter.Process() runs at the inner rate, in place. The count may vary by one from call to call.
    /// </summary>
    public delegate void InnerProcessor<T>(Span<T> samples) where T : unmanaged, IFloatingPointIeee754<T>;

    /// <summary>
    /// Runs a processor at another sample rate (AudioDsp/Resampler.h), converting each block there and back with a fixed
    /// latency, so the output has as many samples as the input. T is float or double. Init() allocates; the rest don't.
    /// </summary>
    public unsafe class RateAdapter<T> : IDisposable where T : unmanaged, IFloatingPointIeee754<T>
    {
        readonly NativeHandle handle;

        int maxBlock;

        public RateAdapter()
        {
            Native.CheckSampleType<T>();

            if (typeof(T) == typeof(float))
                handle = Native.Wrap(Native.audiodsp_rateadapter_create_f(), Native.audiodsp_rateadapter_destroy_f);
            else
                handle = Native.Wrap(Native.audiodsp_rateadapter_create_d(), Native.audiodsp_rateadapter_destroy_d);
        }

        /// <summary>
        /// Allocates. maxBlock: the most samples ToInner() takes (Process() takes more in pieces). Equal rates pass blocks
        /// straight through. options: ResamplerOptions.RealTime unless given.
        /// </summary>
        public void Init(double outerRate, double innerRate, int maxBlock, ResamplerOptions? options = null)
        {
            ArgumentOutOfRangeException.ThrowIfNegativeOrZero(maxBlock);

            ResamplerOptions used = options ?? ResamplerOptions.RealTime;

            if (typeof(T) == typeof(float))
                Native.Check(Native.audiodsp_rateadapter_init_f(handle, outerRate, innerRate, (nuint)maxBlock, used.TransitionBand, used.AttenuationDb,
                    used.MinimumPhase ? 1 : 0));
            else
                Native.Check(Native.audiodsp_rateadapter_init_d(handle, outerRate, innerRate, (nuint)maxBlock, used.TransitionBand, used.AttenuationDb,
                    used.MinimumPhase ? 1 : 0));

            this.maxBlock = maxBlock;
        }

        /// <summary>
        /// Back to silence, as after Init()
        /// </summary>
        public void Reset()
        {
            if (typeof(T) == typeof(float))
                Native.audiodsp_rateadapter_reset_f(handle);
            else
                Native.audiodsp_rateadapter_reset_d(handle);
        }

        /// <summary>
        /// The most samples the inner processor gets in one call
        /// </summary>
        public int MaxInnerBlock
        {
            get
            {
                if (typeof(T) == typeof(float))
                    return (int)Native.audiodsp_rateadapter_get_max_inner_block_f(handle);

                return (int)Native.audiodsp_rateadapter_get_max_inner_block_d(handle);
            }
        }

        /// <summary>
        /// The delay from input to output, in outer samples (round it for a host's latency compensation)
        /// </summary>
        public double GetLatencySamples()
        {
            if (typeof(T) == typeof(float))
                return Native.audiodsp_rateadapter_get_latency_samples_f(handle);

            return Native.audiodsp_rateadapter_get_latency_samples_d(handle);
        }

        /// <summary>
        /// Converts input to the inner rate, has processInner process it in place, and converts it back into output (the same
        /// length; it may be the same memory). Keep the delegate: making one for each call allocates.
        /// </summary>
        public void Process(ReadOnlySpan<T> input, Span<T> output, InnerProcessor<T> processInner)
        {
            if (input.Length != output.Length)
                throw new ArgumentException("The input and output must have the same length");

            if (maxBlock == 0)
                throw new InvalidOperationException("RateAdapter: not initialized");

            for (int position = 0; position < input.Length; position += maxBlock)
            {
                int count = Math.Min(maxBlock, input.Length - position);

                Span<T> inner = ToInner(input.Slice(position, count));

                if (!inner.IsEmpty)
                    processInner(inner);

                FromInner(inner, output.Slice(position, count));
            }
        }

        /// <summary>
        /// The first half of Process(): a block (at most the largest given to Init()) at the inner rate, to be processed in
        /// place. It's the adapter's own memory: valid until the next call.
        /// </summary>
        public Span<T> ToInner(ReadOnlySpan<T> input)
        {
            T* inner;
            nuint innerCount;

            fixed (T* inputData = input)
            {
                if (typeof(T) == typeof(float))
                    Native.Check(Native.audiodsp_rateadapter_to_inner_f(handle, (float*)inputData, (nuint)input.Length, (float**)&inner, &innerCount));
                else
                    Native.Check(Native.audiodsp_rateadapter_to_inner_d(handle, (double*)inputData, (nuint)input.Length, (double**)&inner, &innerCount));
            }

            return new Span<T>(inner, (int)innerCount);
        }

        /// <summary>
        /// The second half: once after each ToInner(), with what it returned, into output, which has its input's length
        /// </summary>
        public void FromInner(ReadOnlySpan<T> inner, Span<T> output)
        {
            fixed (T* innerData = inner)
            fixed (T* outputData = output)
            {
                if (typeof(T) == typeof(float))
                    Native.Check(Native.audiodsp_rateadapter_from_inner_f(handle, (float*)innerData, (nuint)inner.Length, (float*)outputData,
                        (nuint)output.Length));
                else
                    Native.Check(Native.audiodsp_rateadapter_from_inner_d(handle, (double*)innerData, (nuint)inner.Length, (double*)outputData,
                        (nuint)output.Length));
            }
        }

        public void Dispose()
        {
            handle.Dispose();

            GC.SuppressFinalize(this);
        }
    }
}
