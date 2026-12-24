cmake_minimum_required(VERSION 3.16)
project(dragonlore CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra)
endif()

# Static linking: one self-contained executable with no SDL2 or compiler DLLs.
# On by default for MinGW (MSYS2), off elsewhere. Override with -DDL_STATIC=ON/OFF.
if(MINGW)
  set(_dl_static_default ON)
else()
  set(_dl_static_default OFF)
endif()
option(DL_STATIC "Link SDL2 and the C/C++ runtime statically" ${_dl_static_default})

find_package(SDL2 REQUIRED)

if(DL_STATIC)
  if(NOT TARGET SDL2::SDL2-static)
    message(FATAL_ERROR "DL_STATIC is ON but this SDL2 has no static library "
                        "(SDL2::SDL2-static). Install the static SDL2 or use -DDL_STATIC=OFF.")
  endif()
  set(DL_SDL2 SDL2::SDL2-static)
else()
  set(DL_SDL2 SDL2::SDL2)
endif()

# Applies the static runtime flags to an executable target.
function(dl_static_runtime target)
  if(NOT DL_STATIC)
    return()
  endif()
  if(MINGW)
    # libgcc, libstdc++ and winpthread are all linked in; only Windows system DLLs remain.
    target_link_options(${target} PRIVATE -static)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    # A fully static glibc binary can't load audio/video drivers, so only the
    # compiler runtime is static on other platforms.
    target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
  elseif(MSVC)
    set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
endfunction()

# Engine library: file access and decoders, no SDL dependency.
add_library(dlcore STATIC
  src/resources.cpp
  src/codecs.cpp
  src/hnm.cpp
  src/sprite.cpp
  src/kfg.cpp
  src/sound.cpp
  src/world.cpp
  src/save.cpp
  src/script.cpp
  src/dialogue.cpp
  src/actors.cpp
  src/combat.cpp
  src/ambience.cpp
  src/bigview.cpp
)
target_include_directories(dlcore PUBLIC src)
if(DL_STATIC AND MSVC)
  set_property(TARGET dlcore PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_executable(dlview src/main.cpp)
target_link_libraries(dlview PRIVATE dlcore ${DL_SDL2})
if(TARGET SDL2::SDL2main)
  target_link_libraries(dlview PRIVATE SDL2::SDL2main)
endif()
if(MINGW)
  # Keep the console: dlview prints file lists and messages there.
  target_link_options(dlview PRIVATE -mconsole)
endif()
dl_static_runtime(dlview)

# The game itself: starts like the original (intro, then the main menu) and finds the data.
add_executable(dragonlore src/main.cpp)
target_compile_definitions(dragonlore PRIVATE DL_GAME)
target_link_libraries(dragonlore PRIVATE dlcore ${DL_SDL2})
if(TARGET SDL2::SDL2main)
  target_link_libraries(dragonlore PRIVATE SDL2::SDL2main)
endif()
if(MINGW)
  target_link_options(dragonlore PRIVATE -mwindows)   # a window, no console
elseif(MSVC)
  set_target_properties(dragonlore PROPERTIES WIN32_EXECUTABLE ON)
endif()
dl_static_runtime(dragonlore)

add_executable(decode_test tests/decode_test.cpp)
target_link_libraries(decode_test PRIVATE dlcore)
dl_static_runtime(decode_test)

message(STATUS "Dragon Lore port: DL_STATIC=${DL_STATIC}, SDL2 target ${DL_SDL2}")
