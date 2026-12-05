using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics.X86;

namespace SigDsp
{
    /// <summary>
    /// The native library behind the wrapper. On x64 there are two builds: sigdsp-capi-avx2 (AVX2 and FMA) is loaded
    /// when the CPU has both, sigdsp-capi (SSE2) otherwise. The choice is made once, at the first call into the
    /// library. Their results differ slightly (FMA rounds once where SSE2 rounds twice).
    /// </summary>
    public static class SigDspLibrary
    {
        public const string BaselineName = "sigdsp-capi";
        public const string Avx2Name = "sigdsp-capi-avx2";

        /// <summary>
        /// The environment variable that, set to 1, makes the baseline build load whatever the CPU has
        /// </summary>
        public const string ForceBaselineVariable = "SIGDSP_FORCE_BASELINE";

        /// <summary>
        /// Load the baseline build whatever the CPU has (for comparisons and debugging). Set it before the first use of
        /// any SigDsp class: it has no effect once the library is loaded.
        /// </summary>
        public static bool ForceBaseline { get; set; }

        /// <summary>
        /// The build that was loaded (BaselineName or Avx2Name), or null before the first call into the library
        /// </summary>
        public static string? LoadedLibrary { get; private set; }

        /// <summary>
        /// What the loaded build was compiled for: "avx2", "sse2", "neon" or "scalar" (loads the library)
        /// </summary>
        public static string InstructionSet => Native.GetString(Native.sigdsp_get_instruction_set());

        /// <summary>
        /// The native library's version (loads the library)
        /// </summary>
        public static string Version => Native.GetString(Native.sigdsp_get_version());

        // The resolver for this assembly's imports: picks the build for the CPU, falling back to the baseline one
        internal static nint Resolve(string libraryName, Assembly assembly, DllImportSearchPath? searchPath)
        {
            if (libraryName != BaselineName)
                return 0;

            bool forceBaseline = ForceBaseline || (Environment.GetEnvironmentVariable(ForceBaselineVariable) == "1");

            if (!forceBaseline && Avx2.IsSupported && Fma.IsSupported &&
                NativeLibrary.TryLoad(Avx2Name, assembly, searchPath, out nint avx2))
            {
                LoadedLibrary = Avx2Name;

                return avx2;
            }

            if (NativeLibrary.TryLoad(BaselineName, assembly, searchPath, out nint baseline))
            {
                LoadedLibrary = BaselineName;

                return baseline;
            }

            // The runtime's own search, and its DllNotFoundException
            return 0;
        }
    }
}
