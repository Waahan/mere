cmake_minimum_required(VERSION 3.10)

project(Mere VERSION 0.0.1 DESCRIPTION "A very simple programming language." LANGUAGES CXX)

set(WARN_FLAGS "-Wall;-Wextra;-Wpedantic" CACHE STRING "Compiler warning flags" FORCE)

add_library(disassembler STATIC src/disassembler.h src/disassembler.cpp)
target_include_directories(disassembler PRIVATE src)
target_compile_features(disassembler PRIVATE cxx_std_23)
target_compile_options(disassembler PRIVATE ${WARN_FLAGS})

add_library(scanner STATIC src/scanner.h src/scanner.cpp)
target_include_directories(scanner PRIVATE src)
target_compile_features(scanner PRIVATE cxx_std_23)
target_compile_options(scanner PRIVATE ${WARN_FLAGS})

add_library(compiler STATIC src/compiler.h src/compiler.cpp)
target_include_directories(compiler PRIVATE src)
target_compile_features(compiler PRIVATE cxx_std_23)
target_compile_options(compiler PRIVATE ${WARN_FLAGS})

add_library(vm STATIC src/vm.h src/vm.cpp)
target_include_directories(vm PRIVATE src)
target_compile_features(vm PRIVATE cxx_std_23)
target_compile_options(vm PRIVATE ${WARN_FLAGS})

add_executable(mere WIN32 MACOSX_BUNDLE src/main.cpp)

target_include_directories(mere PRIVATE src)
target_link_libraries(mere PRIVATE disassembler scanner compiler vm)

target_compile_features(mere PRIVATE cxx_std_23)
target_compile_options(mere PRIVATE ${WARN_FLAGS})
