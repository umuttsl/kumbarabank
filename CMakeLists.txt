cmake_minimum_required(VERSION 3.20)
project(kumbarabank CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra)
endif()

add_executable(uygulama src/main.cpp)

enable_testing()
add_executable(testler tests/testler.cpp)
add_test(NAME tum_testler COMMAND testler)
