cmake_minimum_required(VERSION 3.28)
project(Wypozyczalnia LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra)

# Wszystkie programy w katalogu builda (wymaga tego execl("./...") i ftok("."))
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Wspólny kod wszystkich programów
add_library(wspolne STATIC src/common/bledy.cpp src/common/ipc.cpp src/common/czas.cpp)
target_include_directories(wspolne PUBLIC include src/common)

# Każda rola to osobny program
foreach(prog wypozyczalnia kierownik rezerwacja kasa pracownik generator klient)
    add_executable(${prog} src/${prog}.cpp)
    target_link_libraries(${prog} wspolne)
endforeach()
