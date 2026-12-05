# The C API as a shared library, built against one of the static libraries. The libraries land in bin/ under the build
# folder (bin/<config>/ with multi-config generators such as Visual Studio), where the C# project looks for them.
function(sigdsp_add_capi name library)
	add_library(${name} SHARED SigDspCAPI.cpp SigDspCAPI.h)

	target_link_libraries(${name} PRIVATE ${library})
	target_compile_definitions(${name} PRIVATE SIGDSP_CAPI_EXPORTS SIGDSP_VERSION="${PROJECT_VERSION}")
	target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

	set_target_properties(${name} PROPERTIES
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON
		RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
		LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
endfunction()

sigdsp_add_capi(sigdsp-capi SigDsp)

if(TARGET SigDsp-avx2)
	sigdsp_add_capi(sigdsp-capi-avx2 SigDsp-avx2)
endif()
