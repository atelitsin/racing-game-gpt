cmake_minimum_required(VERSION 3.16)
project(AlpineRacing LANGUAGES C CXX)
include(FetchContent)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(raylib
  URL https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/5.5
  URL_HASH SHA256=aea98ecf5bc5c5e0b789a76de0083a21a70457050ea4cc2aec7566935f5e258e)
FetchContent_MakeAvailable(raylib)
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  target_compile_options(raylib PRIVATE -Wno-tautological-compare)
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
  target_compile_options(raylib PRIVATE -Wno-stringop-overflow)
endif()
add_executable(alpine src/main.cpp src/car.cpp src/input.cpp src/physics.cpp src/camera.cpp src/track.cpp src/hud.cpp src/gamestate.cpp src/storage.cpp src/audio.cpp)
set_target_properties(alpine PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(alpine PRIVATE raylib)
target_include_directories(alpine SYSTEM PRIVATE "${raylib_SOURCE_DIR}/src")
if(MSVC)
  target_compile_options(alpine PRIVATE /W4)
else()
  target_compile_options(alpine PRIVATE -Wall -Wextra)
endif()
add_custom_target(alpine_assets ALL
  COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:alpine>/assets"
  DEPENDS alpine
  VERBATIM)
