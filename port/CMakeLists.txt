cmake_minimum_required(VERSION 3.16)
project(dragonlore CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra)
endif()

find_package(SDL2 REQUIRED)

# Engine library: file access and decoders, no SDL dependency.
add_library(dlcore STATIC
  src/resources.cpp
  src/codecs.cpp
  src/hnm.cpp
  src/sprite.cpp
  src/kfg.cpp
  src/sound.cpp
)
target_include_directories(dlcore PUBLIC src)

add_executable(dlview src/main.cpp)
target_link_libraries(dlview PRIVATE dlcore SDL2::SDL2)
if(TARGET SDL2::SDL2main)
  target_link_libraries(dlview PRIVATE SDL2::SDL2main)
endif()

add_executable(decode_test tests/decode_test.cpp)
target_link_libraries(decode_test PRIVATE dlcore)
