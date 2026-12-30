# Dragon Lore, all of it:
#
#   cmake -S . -B build
#   cmake --build build --target sdl     the PC port (C++ and SDL2), into build/port
#   cmake --build build --target x16     the Commander X16's program (cc65), into x16, beside convert.py
#   cmake --build build --target 3d      the farm and the tavern in 3D, a trial (C++ and SDL3), into build/3d
#
# (With make as the generator: "make sdl", "make x16" and "make 3d", in build.) Each needs only its own tools: without
# SDL2 the X16's can still be made, and without cc65 the PC's. port/ can also be built on its own.
cmake_minimum_required(VERSION 3.16)
project(dragonlore_all NONE)

# A target for what can't be made here: it says why, and fails.
function(dl_missing name why)
  add_custom_target(${name}
    COMMAND ${CMAKE_COMMAND} -E echo "${why}"
    COMMAND ${CMAKE_COMMAND} -E false
    VERBATIM)
  message(STATUS "${name}: ${why}")
endfunction()

# ---- sdl
include(CheckLanguage)
check_language(CXX)
if(CMAKE_CXX_COMPILER)
  enable_language(CXX)
  find_package(SDL2 QUIET)
endif()
if(NOT CMAKE_CXX_COMPILER)
  dl_missing(sdl "It needs a C++17 compiler. Install one, delete the build folder and run cmake again.")
elseif(NOT SDL2_FOUND)
  dl_missing(sdl "It needs SDL2 (see port/README.md). Install it and run cmake again.")
else()
  add_subdirectory(port)
  add_custom_target(sdl DEPENDS dragonlore dlview)
endif()

# ---- 3d: only made when asked for
if(CMAKE_CXX_COMPILER)
  find_package(SDL3 QUIET CONFIG)
endif()
if(NOT SDL3_FOUND)
  dl_missing(3d "It needs a C++17 compiler and SDL3 (see 3d/README.md). Install them, delete the build folder and run cmake again.")
else()
  add_subdirectory(3d EXCLUDE_FROM_ALL)
  add_custom_target(3d DEPENDS lore3d)
endif()

# ---- x16: only made when asked for
find_program(CL65 cl65 HINTS ENV CC65_HOME PATH_SUFFIXES bin DOC "cc65's compiler driver")
if(NOT CL65)
  dl_missing(x16 "It needs cc65 (https://cc65.github.io). Install it and run cmake again, with -DCL65=/path/to/cl65 if it isn't found.")
else()
  set(X16_DIR ${CMAKE_CURRENT_SOURCE_DIR}/x16)
  set(X16_OUT ${CMAKE_CURRENT_BINARY_DIR}/x16-program)
  set(X16_SOURCES main.c fight.c rules.c magic.c test.h fx.s sound.s farm.cfg)
  set(X16_PROGRAM LORE.PRG FIGHT.BIN RULES.BIN SEEN.BIN OVER.BIN OLD.BIN TITLE.BIN)   # all from one link (farm.cfg)
  file(MAKE_DIRECTORY ${X16_OUT})
  set(sources ${X16_SOURCES})
  list(TRANSFORM sources PREPEND ${X16_DIR}/)
  set(program ${X16_PROGRAM})
  list(TRANSFORM program PREPEND ${X16_OUT}/)
  # On copies, as cl65 leaves its object files beside the sources.
  add_custom_command(OUTPUT ${program}
    COMMAND ${CMAKE_COMMAND} -E copy ${sources} ${X16_OUT}
    COMMAND ${CL65} -t cx16 -C farm.cfg -Oirs -o LORE.PRG main.c fx.s sound.s
    DEPENDS ${sources}
    WORKING_DIRECTORY ${X16_OUT}
    COMMENT "Compiling the Commander X16's program"
    VERBATIM)
  add_custom_target(x16
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${program} ${X16_DIR}
    COMMAND ${CMAKE_COMMAND} -E echo "LORE.PRG and its six .BIN files are in ${X16_DIR}. The game's files: convert.py there (see README.md)."
    DEPENDS ${program}
    VERBATIM)
endif()
