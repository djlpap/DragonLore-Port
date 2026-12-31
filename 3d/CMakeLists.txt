# Places of the game in 3D, a trial of its own beside the game (README.md). Needs SDL3.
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
  src/main.cpp src/gpu.cpp src/bake.cpp src/tavern.cpp src/farm.cpp src/cabin.cpp src/kennel.cpp src/road.cpp src/pasture.cpp src/stones.cpp src/chamber.cpp src/catacombs.cpp src/passage.cpp src/dragontomb.cpp src/views.cpp src/cache.cpp src/farmer.cpp src/dog.cpp src/cow.cpp src/skeleton.cpp src/arms.cpp src/sheet.cpp src/talk.cpp src/keep.cpp
  ${DL_PORT}/world.cpp ${DL_PORT}/script.cpp ${DL_PORT}/dialogue.cpp ${DL_PORT}/sound.cpp ${DL_PORT}/sprite.cpp ${DL_PORT}/save.cpp ${DL_PORT}/combat.cpp
  ${DL_PORT}/kfg.cpp ${DL_PORT}/hnm.cpp ${DL_PORT}/codecs.cpp ${DL_PORT}/resources.cpp ${DL_PORT}/bigview.cpp)
set_target_properties(lore3d PROPERTIES WIN32_EXECUTABLE ON)   # (no console window)
# A painting that was kept is good for as long as nothing changes that it hangs on.
function(sums result)
  set(all "")
  foreach(f ${ARGN})
    get_filename_component(f ${f} ABSOLUTE BASE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
    file(SHA256 ${f} sum)
    string(APPEND all ${sum})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${f})
  endforeach()
  string(SHA256 all "${all}")
  set(${result} ${all} PARENT_SCOPE)
endfunction()
sums(painter src/bake.cpp src/bake.h src/room.h src/math3.h src/maker.h src/tomb.h src/outdoor.h src/farm.cpp src/kennel.cpp src/road.cpp src/pasture.cpp src/stones.cpp src/chamber.cpp src/catacombs.cpp src/passage.cpp src/dragontomb.cpp src/cabin.cpp src/tavern.cpp src/views.cpp src/cache.cpp ${DL_PORT}/kfg.cpp ${DL_PORT}/codecs.cpp ${DL_PORT}/bigview.cpp)
sums(farmer src/farmer.cpp src/farmer.h src/sheet.cpp src/sheet.h src/math3.h src/cache.cpp ${DL_PORT}/hnm.cpp ${DL_PORT}/codecs.cpp ${DL_PORT}/bigview.cpp)
sums(dog src/dog.cpp src/dog.h src/farmer.h src/sheet.cpp src/sheet.h src/math3.h src/cache.cpp ${DL_PORT}/hnm.cpp ${DL_PORT}/codecs.cpp ${DL_PORT}/bigview.cpp)
sums(cow src/cow.cpp src/cow.h src/farmer.h src/sheet.cpp src/sheet.h src/math3.h src/cache.cpp ${DL_PORT}/kfg.cpp ${DL_PORT}/codecs.cpp)
set_source_files_properties(src/cache.cpp PROPERTIES COMPILE_DEFINITIONS "DL3D_PAINTER=\"${painter}\"")
set_source_files_properties(src/farmer.cpp PROPERTIES COMPILE_DEFINITIONS "DL3D_FARMER=\"${farmer}\"")
set_source_files_properties(src/dog.cpp PROPERTIES COMPILE_DEFINITIONS "DL3D_DOG=\"${dog}\"")
set_source_files_properties(src/cow.cpp PROPERTIES COMPILE_DEFINITIONS "DL3D_COW=\"${cow}\"")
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
