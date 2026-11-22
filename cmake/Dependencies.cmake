include(FetchContent)
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/third_party" CACHE PATH "" FORCE)
file(READ "${CMAKE_CURRENT_LIST_DIR}/dependencies.json" deps)
# Only preflighted local archives may enter this build. FetchContent never initiates network traffic.
foreach(lib IN ITEMS glfw glm glad assimp stb imgui json)
  string(JSON filename GET "${deps}" "${lib}" file)
  string(JSON digest GET "${deps}" "${lib}" sha256)
  set(archive "${CMAKE_SOURCE_DIR}/downloads/${filename}")
  if(NOT EXISTS "${archive}")
    message(FATAL_ERROR "Missing ${filename}. Run tools/fetch.py for the sized dependency list.")
  endif()
  FetchContent_Declare(${lib} URL "${archive}" URL_HASH "SHA256=${digest}" SOURCE_SUBDIR "rs_no_auto_build")
  FetchContent_MakeAvailable(${lib})
endforeach()
# Reserve the remaining fixed-stack dependencies without fetching unused subsystems.
# Archives match the upstream tag tarballs and SHA-512 digests in the vcpkg ports.
# Physics/audio milestones must size-check and stage these files before population.
FetchContent_Declare(jolt URL "${CMAKE_SOURCE_DIR}/downloads/JoltPhysics-5.6.0.tar.gz"
  URL_HASH SHA512=bc6f2436bef91a6ffd09eee98186be645f6e9a9b3f65a7a645abf00432ac40ada03320c1fe946661817a94eda372cf8d88e4889991cdd25f1c16ecf9a4486677
  SOURCE_SUBDIR Build)
foreach(opt IN ITEMS OVERRIDE_CXX_FLAGS INTERPROCEDURAL_OPTIMIZATION GENERATE_DEBUG_SYMBOLS
    USE_STATIC_MSVC_RUNTIME_LIBRARY ENABLE_INSTALL ENABLE_ALL_WARNINGS ENABLE_OBJECT_STREAM
    DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE JPH_USE_DX12 JPH_USE_VK
    TARGET_SAMPLES TARGET_UNIT_TESTS TARGET_VIEWER TARGET_PERFORMANCE_TEST TARGET_HELLO_WORLD)
  set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_MakeAvailable(jolt)
FetchContent_Declare(miniaudio URL "${CMAKE_SOURCE_DIR}/downloads/miniaudio-0.11.26.tar.gz"
  URL_HASH SHA512=5b5031bc41e57c8f46a3a27c240bc69a7e2e3180d914329c0b73122ad7d678a77dfb5e5018042ef36ccd25bf00151802908dc8166c906edbf739029bf6017c29
  SOURCE_SUBDIR "rs_no_auto_build")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_GLTF_IMPORTER ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
foreach(lib IN ITEMS glfw glm assimp json)
  add_subdirectory("${${lib}_SOURCE_DIR}" "${${lib}_BINARY_DIR}" EXCLUDE_FROM_ALL)
endforeach()
set(gen "${PROJECT_BINARY_DIR}/generated/glad")
add_custom_command(OUTPUT "${gen}/src/gl.c" "${gen}/include/glad/gl.h"
  COMMAND "${CMAKE_COMMAND}" -E env "PYTHONPATH=${glad_SOURCE_DIR}" "PYTHONDONTWRITEBYTECODE=1"
    "${Python3_EXECUTABLE}" -B -m glad --quiet --reproducible --api gl:core=4.5
    --extensions GL_EXT_texture_filter_anisotropic --out-path "${gen}" c
  DEPENDS "${glad_SOURCE_DIR}/glad/files/gl.xml" VERBATIM)
add_library(glad_gl STATIC "${gen}/src/gl.c")
target_include_directories(glad_gl PUBLIC "${gen}/include")
# The executable consumes this interface only in Debug. Multi-config Ninja therefore
# builds no ImGui objects for Release, even when both configurations share a build tree.
add_library(rs_imgui INTERFACE)
foreach(source IN ITEMS imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
    backends/imgui_impl_glfw.cpp backends/imgui_impl_opengl3.cpp)
  target_sources(rs_imgui INTERFACE "${imgui_SOURCE_DIR}/${source}")
endforeach()
target_include_directories(rs_imgui SYSTEM INTERFACE "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")

