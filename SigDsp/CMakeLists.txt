file(GLOB_RECURSE SOURCES *.cpp *.h)

# pffft (copied in deps/pffft, see its README.md), built into the library
set(PFFFT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../deps/pffft)
set(PFFFT_SOURCES ${PFFFT_DIR}/pffft.c ${PFFFT_DIR}/pffft_double.c ${PFFFT_DIR}/pffft_common.c)

# A static build of the library: SigDsp (what consumers link), and for the C API, one per instruction set
function(sigdsp_add_library name)
	add_library(${name} STATIC ${SOURCES} ${PFFFT_SOURCES})

	target_compile_features(${name} PUBLIC cxx_std_20)
	# Consumers include with the folder: #include "SigDsp/PitchShifter.h"
	target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

	target_include_directories(${name} PRIVATE ${PFFFT_DIR})
	target_compile_definitions(${name} PRIVATE PFFFT_STATIC_DEFINE _USE_MATH_DEFINES)

	# Worker's thread
	find_package(Threads REQUIRED)
	target_link_libraries(${name} PUBLIC Threads::Threads)

	if(UNIX)
		target_link_libraries(${name} PUBLIC m)
	endif()

	# Hidden symbols: a shared library or plugin built with SigDsp (the C API, Stompbox) doesn't export SigDsp's code or
	# pffft's, which would clash with another copy loaded in the same process (plugins in a DAW). Keep it so.
	set_target_properties(${name} PROPERTIES
		POSITION_INDEPENDENT_CODE ON
		C_VISIBILITY_PRESET hidden
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON)
endfunction()

sigdsp_add_library(SigDsp)

# AVX2 and FMA, for the C API's second x64 build (PUBLIC: code built against it is compiled for the same CPUs)
if(SIGDSP_BUILD_CAPI AND SIGDSP_X64)
	sigdsp_add_library(SigDsp-avx2)

	target_compile_options(SigDsp-avx2 PUBLIC ${SIGDSP_AVX2_OPTIONS})
endif()

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})
source_group(pffft FILES ${PFFFT_SOURCES})
