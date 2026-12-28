cmake_minimum_required(VERSION 3.28)
project(Wypozyczalnia LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

# Wszystkie programy w katalogu builda (wymaga tego execl("./...") i ftok("."))
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_executable(wypozyczalnia src/wypozyczalnia.cpp)
