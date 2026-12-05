file(GLOB_RECURSE SOURCES *.cpp *.h)

# pffft (copied in deps/pffft, see its README.md), built into the library
set(PFFFT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../deps/pffft)
set(PFFFT_SOURCES ${PFFFT_DIR}/pffft.c ${PFFFT_DIR}/pffft_double.c ${PFFFT_DIR}/pffft_common.c)

add_library(SigDsp STATIC ${SOURCES} ${PFFFT_SOURCES})

target_compile_features(SigDsp PUBLIC cxx_std_20)
# Consumers include with the folder: #include "SigDsp/PitchShifter.h"
target_include_directories(SigDsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

target_include_directories(SigDsp PRIVATE ${PFFFT_DIR})
target_compile_definitions(SigDsp PRIVATE PFFFT_STATIC_DEFINE _USE_MATH_DEFINES)

# Worker's thread
find_package(Threads REQUIRED)
target_link_libraries(SigDsp PUBLIC Threads::Threads)

if(UNIX)
	target_link_libraries(SigDsp PUBLIC m)
endif()

set_property(TARGET SigDsp PROPERTY POSITION_INDEPENDENT_CODE ON)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})
source_group(pffft FILES ${PFFFT_SOURCES})
