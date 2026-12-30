# The farm and the tavern in 3D, a trial of its own beside the game (README.md). Needs SDL3.
cmake_minimum_required(VERSION 3.16)
project(dragonlore3d CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)
find_package(Threads REQUIRED)

# What reads the game's files, from the port.
set(DL_PORT ${CMAKE_CURRENT_SOURCE_DIR}/../port/src)
add_executable(lore3d
  src/main.cpp src/gpu.cpp src/bake.cpp src/tavern.cpp src/farm.cpp src/views.cpp
  ${DL_PORT}/kfg.cpp ${DL_PORT}/codecs.cpp ${DL_PORT}/resources.cpp ${DL_PORT}/bigview.cpp)
set_target_properties(lore3d PROPERTIES WIN32_EXECUTABLE ON)   # (no console window)
target_include_directories(lore3d PRIVATE src ${DL_PORT})
if(MSVC)
  target_compile_options(lore3d PRIVATE /W4)
else()
  target_compile_options(lore3d PRIVATE -Wall -Wextra)
endif()
target_link_libraries(lore3d PRIVATE Threads::Threads)
if(MINGW AND TARGET SDL3::SDL3-static)
  # One program that needs no other files.
  target_link_libraries(lore3d PRIVATE SDL3::SDL3-static)
  target_link_options(lore3d PRIVATE -static)
else()
  target_link_libraries(lore3d PRIVATE SDL3::SDL3)
endif()
