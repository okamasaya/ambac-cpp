# Maya C++ plugin (plan C2). Build:
#   cmake -S maya -B build-maya -DMAYA_DEVKIT=<devkit root>    (the folder with include/maya and lib)
#   cmake --build build-maya --config Release
# The devkit (Autodesk, per Maya version) is not part of this repository. Result: ambacCheckCpp.mll / .so.
cmake_minimum_required(VERSION 3.20)
project(ambac_maya CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(MAYA_DEVKIT "" CACHE PATH "Maya devkit root (contains include/maya and lib)")
if(NOT EXISTS "${MAYA_DEVKIT}/include/maya/MFnPlugin.h")
  message(FATAL_ERROR "MAYA_DEVKIT must point to a Maya devkit (include/maya/MFnPlugin.h not found in '${MAYA_DEVKIT}')")
endif()

set(AMBAC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(.. ambac_core EXCLUDE_FROM_ALL)

# Linux/Windows devkits ship the import libraries in lib/. Where the macOS devkit keeps them is not certain
# (it may not ship them at all), so on macOS look in both places and otherwise let Maya resolve the symbols
# when it loads the bundle (-undefined dynamic_lookup).
set(_maya_libdirs "${MAYA_DEVKIT}/lib" "${MAYA_DEVKIT}/Maya.app/Contents/MacOS")
set(_maya_libs "")
foreach(_l OpenMaya OpenMayaAnim Foundation)
  if(APPLE)
    find_library(MAYA_${_l} NAMES ${_l} PATHS ${_maya_libdirs} NO_DEFAULT_PATH)
  else()
    find_library(MAYA_${_l} NAMES ${_l} PATHS ${_maya_libdirs} NO_DEFAULT_PATH REQUIRED)
  endif()
  if(MAYA_${_l})
    list(APPEND _maya_libs ${MAYA_${_l}})
  endif()
endforeach()

add_library(ambacCheckCpp SHARED ambac_check_cpp.cpp)
target_include_directories(ambacCheckCpp PRIVATE "${MAYA_DEVKIT}/include")
target_link_libraries(ambacCheckCpp PRIVATE ambac_static ${_maya_libs})
target_compile_definitions(ambacCheckCpp PRIVATE _BOOL REQUIRE_IOSTREAM)
set_target_properties(ambacCheckCpp PROPERTIES PREFIX "")
if(WIN32)
  target_compile_definitions(ambacCheckCpp PRIVATE NT_PLUGIN _USE_MATH_DEFINES)
  target_link_options(ambacCheckCpp PRIVATE /export:initializePlugin /export:uninitializePlugin)
  set_target_properties(ambacCheckCpp PROPERTIES SUFFIX ".mll")
elseif(APPLE)
  target_compile_definitions(ambacCheckCpp PRIVATE OSMac_ MAC_PLUGIN)
  set_target_properties(ambacCheckCpp PROPERTIES SUFFIX ".bundle")
  if(NOT MAYA_OpenMaya)
    message(STATUS "Maya libraries not in the devkit: linking with -undefined dynamic_lookup")
    target_link_options(ambacCheckCpp PRIVATE -undefined dynamic_lookup)
  endif()
else()
  target_compile_definitions(ambacCheckCpp PRIVATE LINUX)
  set_target_properties(ambacCheckCpp PROPERTIES SUFFIX ".so")
endif()
