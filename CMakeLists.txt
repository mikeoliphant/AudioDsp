cmake_minimum_required(VERSION 3.10)

project(AudioDsp VERSION 0.1.0 LANGUAGES C CXX)

# The C API (CAPI/) for C# and other languages: shared libraries, one per instruction set on x64. On by default when
# AudioDsp is built on its own, off when another project includes it.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
	set(AUDIODSP_TOP_LEVEL ON)
else()
	set(AUDIODSP_TOP_LEVEL OFF)
endif()

option(AUDIODSP_BUILD_CAPI "Build the C API shared libraries" ${AUDIODSP_TOP_LEVEL})

# x64 gets a second build for AVX2 and FMA (x86-64-v3), chosen at run time by the C# wrapper
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64|x64)$")
	set(AUDIODSP_X64 ON)
else()
	set(AUDIODSP_X64 OFF)
endif()

set(AUDIODSP_AVX2_OPTIONS $<IF:$<CXX_COMPILER_ID:MSVC>,/arch:AVX2,-march=x86-64-v3>)

add_subdirectory(AudioDsp)

if(AUDIODSP_BUILD_CAPI)
	add_subdirectory(CAPI)
endif()
