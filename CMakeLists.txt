cmake_minimum_required(VERSION 3.16)
project(hostel_system CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SQLite3 REQUIRED)

add_executable(hostel
    src/main.cpp
    src/Database.cpp
    src/HostelService.cpp
)

target_include_directories(hostel PRIVATE src)
target_link_libraries(hostel PRIVATE SQLite::SQLite3)
target_compile_options(hostel PRIVATE -Wall -Wextra)
