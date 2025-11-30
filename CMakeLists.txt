cmake_minimum_required(VERSION 3.10)

project(Mere VERSION 0.0.1 DESCRIPTION "A very simple programming language." LANGUAGES CXX)

set(WARN_FLAGS "-Wall;-Wextra;-Wpedantic" CACHE STRING "Compiler warning flags" FORCE)

add_library(lexer STATIC src/lexer.h src/lexer.cpp)
target_compile_features(lexer PUBLIC cxx_std_23)
target_compile_options(lexer PRIVATE ${WARN_FLAGS})

add_library(parser STATIC src/parser.h src/parser.cpp)
target_compile_features(parser PUBLIC cxx_std_23)
target_compile_options(parser PRIVATE ${WARN_FLAGS})

add_library(interpreter STATIC src/interpreter.h src/interpreter.cpp)
target_compile_features(interpreter PUBLIC cxx_std_23)
target_compile_options(interpreter PRIVATE ${WARN_FLAGS})

add_executable(mere WIN32 MACOSX_BUNDLE src/main.cpp)

target_include_directories(mere PRIVATE src)
target_link_libraries(mere PRIVATE lexer parser interpreter)

target_compile_features(mere PRIVATE cxx_std_23)
target_compile_options(mere PRIVATE ${WARN_FLAGS})
