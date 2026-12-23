cmake_minimum_required(VERSION 3.20)
project(ambac_core VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(AMBAC_BUILD_TESTS "Build tests" ON)

# Core library: C++ implementation behind a C ABI (include/ambac/ambac.h).
# The same shared library is loaded by the Python binding (nanobind, M3),
# the MuJoCo plugin (M3), the ROS2 node (M4), Unity via P/Invoke (M5) and UE5.
set(AMBAC_SOURCES src/limits.cpp src/stopping.cpp src/l1.cpp src/c_api.cpp)
add_library(ambac_core SHARED ${AMBAC_SOURCES})
target_include_directories(ambac_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_compile_definitions(ambac_core PRIVATE AMBAC_BUILDING_DLL)
set_target_properties(ambac_core PROPERTIES
  VERSION ${PROJECT_VERSION}
  C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
if(MSVC)
  target_compile_options(ambac_core PRIVATE /W4)
else()
  target_compile_options(ambac_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Static library with the C++ helpers that are not part of the ABI (motion check for animation tools).
# Linked into host plugins (Maya, ...) so they need no separate shared library.
add_library(ambac_static STATIC ${AMBAC_SOURCES} src/motion.cpp)
target_include_directories(ambac_static PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_definitions(ambac_static PUBLIC AMBAC_STATIC)

if(AMBAC_BUILD_TESTS)
  enable_testing()
  # C++ internals are hidden in the shared library, so the C++ unit test
  # compiles the sources directly; the C ABI test uses the shared library.
  add_executable(test_limits tests/test_limits.cpp ${AMBAC_SOURCES})
  target_include_directories(test_limits PRIVATE include)
  target_compile_definitions(test_limits PRIVATE AMBAC_BUILDING_DLL)
  add_test(NAME limits COMMAND test_limits)

  # Pure C consumer: proves the header is a usable C ABI (what C#, UE5 and
  # MuJoCo plugins see).
  add_executable(test_c_abi tests/test_c_abi.c)
  target_link_libraries(test_c_abi PRIVATE ambac_core)
  add_test(NAME c_abi COMMAND test_c_abi)

  # V3: golden vectors from the Python reference (copies of ambac-py spec/golden/, see tests/golden/SOURCE.md)
  add_executable(test_golden tests/test_golden.cpp)
  target_link_libraries(test_golden PRIVATE ambac_core)
  target_compile_definitions(test_golden PRIVATE AMBAC_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  add_test(NAME golden COMMAND test_golden)

  # The Maya C++ port's non-Maya part gives the same table and summary as the Python Maya plugin
  add_executable(test_motion tests/test_motion.cpp)
  target_link_libraries(test_motion PRIVATE ambac_static)
  target_compile_definitions(test_motion PRIVATE AMBAC_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  add_test(NAME motion COMMAND test_motion WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

  # The Maya plugin source against a small stand-in for the Maya API (no Maya, no devkit)
  set(_fake "${CMAKE_CURRENT_BINARY_DIR}/fake_maya/maya")
  foreach(_h MAnimControl MArgDatabase MDGContext MDGContextGuard MFnDependencyNode MFnPlugin MGlobal MPlug
             MPxCommand MSelectionList MString MSyntax MTime)
    file(WRITE "${_fake}/${_h}.h" "#include \"fake_maya.hpp\"\n")
  endforeach()
  add_executable(test_maya_command tests/test_maya_command.cpp)
  target_include_directories(test_maya_command PRIVATE tests "${CMAKE_CURRENT_BINARY_DIR}/fake_maya")
  target_link_libraries(test_maya_command PRIVATE ambac_static)
  target_compile_definitions(test_maya_command PRIVATE AMBAC_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
  add_test(NAME maya_command COMMAND test_maya_command WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()

include(GNUInstallDirs)
install(TARGETS ambac_core)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
