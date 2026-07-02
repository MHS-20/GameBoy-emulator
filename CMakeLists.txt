cmake_minimum_required(VERSION 3.10)
project(gbemu CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

set(SOURCES
    src/main.cpp
    src/mmu.cpp
    src/cpu.cpp
    src/cpu_opcodes.cpp
    src/ppu.cpp
    src/timer.cpp
    src/input.cpp
    src/settings.cpp
    src/logging.cpp
)

add_executable(gbemu ${SOURCES})

target_include_directories(gbemu PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gbemu SDL2::SDL2 OpenGL::GL)
