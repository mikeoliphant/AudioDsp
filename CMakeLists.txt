cmake_minimum_required(VERSION 3.15)

# One version for the library, the C API and the NuGet package: <Version> in the C# project (0.1.0, or 0.1.0-preview.1).
# CMake's project version takes the numbers; AUDIODSP_VERSION, which the C API reports, the whole of it.
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/CSharp/AudioDsp/AudioDsp.csproj AUDIODSP_CSPROJ)
string(REGEX MATCH "<Version>([^<]+)</Version>" AUDIODSP_VERSION_MATCH "${AUDIODSP_CSPROJ}")
set(AUDIODSP_VERSION ${CMAKE_MATCH_1})

if(NOT AUDIODSP_VERSION MATCHES "^([0-9]+\\.[0-9]+\\.[0-9]+)")
	message(FATAL_ERROR "No <Version> like 0.1.0 in CSharp/AudioDsp/AudioDsp.csproj")
endif()

set(AUDIODSP_VERSION_NUMBERS ${CMAKE_MATCH_1})

# macOS: the oldest version the libraries run on, 11.0 (Worker's std::atomic wait/notify needs it in Apple's libc++);
# without it they'd need the build machine's. Before project(), which reads it. Only when built on its own: a project
# that includes AudioDsp chooses its own.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
	set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

project(AudioDsp VERSION ${AUDIODSP_VERSION_NUMBERS} LANGUAGES C CXX)

# The C API (CAPI/) for C# and other languages: shared libraries, one per instruction set on x64. On by default when
# AudioDsp is built on its own, off when another project includes it.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
	set(AUDIODSP_TOP_LEVEL ON)
else()
	set(AUDIODSP_TOP_LEVEL OFF)
endif()

if(AUDIODSP_TOP_LEVEL)
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# x64 gets a second build for AVX2 and FMA (x86-64-v3), chosen at run time by the C# wrapper. On macOS the
# architecture may be set to other than the build machine's; a build for both at once gets no second one.
if(APPLE AND CMAKE_OSX_ARCHITECTURES)
	set(AUDIODSP_ARCHITECTURE "${CMAKE_OSX_ARCHITECTURES}")
else()
	set(AUDIODSP_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")
endif()

if(AUDIODSP_ARCHITECTURE MATCHES "^(AMD64|amd64|x86_64|x64)$")	
	set(AUDIODSP_X64 ON)
else()
	set(AUDIODSP_X64 OFF)
endif()

include(FetchContent)
FetchContent_Declare(
	rubberband
	URL https://github.com/breakfastquay/rubberband/archive/v4.0.0/rubberband-4.0.0.tar.gz
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(rubberband)

add_library(rubberband_static STATIC
	"${rubberband_SOURCE_DIR}/single/RubberBandSingle.cpp"
)
target_include_directories(rubberband_static PUBLIC "${rubberband_SOURCE_DIR}")
target_compile_definitions(rubberband_static
	PUBLIC RUBBERBAND_STATIC
	PRIVATE
		NOMINMAX
		WIN32_LEAN_AND_MEAN
		USE_BUILTIN_FFT
		NO_THREAD_CHECKS
)
if(MSVC)
	target_compile_options(rubberband_static PRIVATE /O2 /wd4244 /wd4267 /wd4996)
endif()

option(AUDIODSP_BUILD_CAPI "Build the C API shared libraries" ${AUDIODSP_TOP_LEVEL})

set(AUDIODSP_AVX2_OPTIONS $<IF:$<CXX_COMPILER_ID:MSVC>,/arch:AVX2,-march=x86-64-v3>)

add_subdirectory(AudioDsp)

if(AUDIODSP_BUILD_CAPI)
	add_subdirectory(CAPI)
endif()
