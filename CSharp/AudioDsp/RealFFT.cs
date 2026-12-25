using System.Numerics;
using System.Runtime.InteropServices;

namespace AudioDsp
{
    /// <summary>
    /// A complex bin of a RealFFT's spectrum
    /// </summary>
    [StructLayout(LayoutKind.Sequential)]
    public struct SpectrumBin<T> where T : unmanaged, IFloatingPointIeee754<T>
    {
        public T Real;
        public T Imaginary;

        public SpectrumBin(T real, T imaginary)
        {
            Real = real;
            Imaginary = imaginary;
        }
    }

    /// <summary>
    /// Real FFT (AudioDsp/RealFFT.h): Size samples to NumBins complex bins, DC through Nyquist, and back. T is float or
    /// double. Init() allocates; Forward() and Inverse() don't. Use one per thread.
    /// </summary>
    public unsafe class RealFFT<T> : IDisposable where T : unmanaged, IFloatingPointIeee754<T>
    {
        readonly NativeHandle handle;

        public RealFFT()
        {
            Native.CheckSampleType<T>();

            if (typeof(T) == typeof(float))
                handle = Native.Wrap(Native.audiodsp_realfft_create_f(), Native.audiodsp_realfft_destroy_f);
            else
                handle = Native.Wrap(Native.audiodsp_realfft_create_d(), Native.audiodsp_realfft_destroy_d);
        }

        /// <summary>
        /// size: 2^a * 3^b * 5^c with a >= 5 (any power of two from 32)
        /// </summary>
        public void Init(int size)
        {
            ArgumentOutOfRangeException.ThrowIfNegative(size);

            if (typeof(T) == typeof(float))
                Native.Check(Native.audiodsp_realfft_init_f(handle, (nuint)size));
            else
                Native.Check(Native.audiodsp_realfft_init_d(handle, (nuint)size));
        }

        /// <summary>
        /// Whether Init() takes a size
        /// </summary>
        public static bool IsValidSize(int size)
        {
            Native.CheckSampleType<T>();

            if (size < 0)
                return false;

            if (typeof(T) == typeof(float))
                return Native.audiodsp_realfft_is_valid_size_f((nuint)size) != 0;

            return Native.audiodsp_realfft_is_valid_size_d((nuint)size) != 0;
        }

        /// <summary>
        /// What makes Inverse() the true inverse: 1 / Size
        /// </summary>
        public T InverseScale => T.One / T.CreateChecked(Size);

        public int Size
        {
            get
            {
                if (typeof(T) == typeof(float))
                    return (int)Native.audiodsp_realfft_get_size_f(handle);

                return (int)Native.audiodsp_realfft_get_size_d(handle);
            }
        }

        /// <summary>
        /// Size / 2 + 1
        /// </summary>
        public int NumBins
        {
            get
            {
                if (typeof(T) == typeof(float))
                    return (int)Native.audiodsp_realfft_get_num_bins_f(handle);

                return (int)Native.audiodsp_realfft_get_num_bins_d(handle);
            }
        }

        /// <summary>
        /// The first Size samples of time to the first NumBins bins of spectrum. The imaginary parts of the DC and Nyquist
        /// bins are 0.
        /// </summary>
        public void Forward(ReadOnlySpan<T> time, Span<SpectrumBin<T>> spectrum)
        {
            fixed (T* timeData = time)
            fixed (SpectrumBin<T>* spectrumData = spectrum)
            {
                if (typeof(T) == typeof(float))
                    Native.Check(Native.audiodsp_realfft_forward_f(handle, (float*)timeData, (nuint)time.Length, (float*)spectrumData,
                        (nuint)spectrum.Length));
                else
                    Native.Check(Native.audiodsp_realfft_forward_d(handle, (double*)timeData, (nuint)time.Length, (double*)spectrumData,
                        (nuint)spectrum.Length));
            }
        }

        /// <summary>
        /// The first NumBins bins of spectrum to the first Size samples of time, unscaled: Size times the true inverse. The
        /// imaginary parts of the DC and Nyquist bins are ignored.
        /// </summary>
        public void Inverse(ReadOnlySpan<SpectrumBin<T>> spectrum, Span<T> time)
        {
            fixed (SpectrumBin<T>* spectrumData = spectrum)
            fixed (T* timeData = time)
            {
                if (typeof(T) == typeof(float))
                    Native.Check(Native.audiodsp_realfft_inverse_f(handle, (float*)spectrumData, (nuint)spectrum.Length, (float*)timeData,
                        (nuint)time.Length));
                else
                    Native.Check(Native.audiodsp_realfft_inverse_d(handle, (double*)spectrumData, (nuint)spectrum.Length, (double*)timeData,
                        (nuint)time.Length));
            }
        }

        public void Dispose()
        {
            handle.Dispose();

            GC.SuppressFinalize(this);
        }
    }
}
