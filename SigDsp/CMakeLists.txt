file(GLOB_RECURSE SOURCES *.cpp *.h)

add_library(SigDsp STATIC ${SOURCES})

target_compile_features(SigDsp PUBLIC cxx_std_20)
target_include_directories(SigDsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

set_property(TARGET SigDsp PROPERTY POSITION_INDEPENDENT_CODE ON)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCES})
