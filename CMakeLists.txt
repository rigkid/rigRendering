file(READ "${CMAKE_CURRENT_LIST_DIR}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${PACK_JSON}" name)

foreach(_dep IN ITEMS rigComponent)
	if(NOT TARGET ${_dep})
		if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
			set(_dir "${RIGKIT_ROOT}/packs/${_dep}")
		else()
			set(_dir "${CMAKE_SOURCE_DIR}/packs/${_dep}")
		endif()
		if(EXISTS "${_dir}/CMakeLists.txt")
			add_subdirectory("${_dir}" "${CMAKE_BINARY_DIR}/packs/${_dep}")
		endif()
	endif()
endforeach()

if(NOT TARGET rigComponent)
	message(FATAL_ERROR "${PACK_NAME} needs rigComponent - add it to the app manifest")
endif()

add_library(${PACK_NAME} STATIC
	src/rigRendering.cpp
	src/rigRendering.h
	src/GpuHandles.h
	src/GpuCaps.h
	src/ParamBuf.h
	src/ParamBuf.cpp
	src/ShaderSource.h
	src/ShaderLibrary.h
	src/ShaderLibrary.cpp
	src/IGpuBackend.h
	src/GpuBackendRegistry.cpp
	src/SurfacePingPong.h
	src/SurfacePingPong.cpp
	src/TextureCache.h
	src/TextureCache.cpp
	src/BlendCpu.h
	src/BlendCpu.cpp
	src/BlendPass.h
	src/BlendPass.cpp
	src/ViewTextureRegistry.h
	src/ViewTextureRegistry.cpp
	src/ViewPassRegistry.h
	src/ViewPassRegistry.cpp
	src/SViewTargetPresent.h
	src/SViewTargetPresent.cpp
)
target_link_libraries(${PACK_NAME} PUBLIC rigkit rigComponent)
target_compile_definitions(${PACK_NAME} PUBLIC RIGKIT_HAS_RIGRENDERING=1)
target_include_directories(${PACK_NAME} PUBLIC
	$<BUILD_INTERFACE:${CMAKE_CURRENT_LIST_DIR}/src>
)
message(STATUS "Configured pack: ${PACK_NAME}")
