cmake_minimum_required(VERSION 3.16)
project(hostel_system CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SQLite3 REQUIRED)
find_package(Threads REQUIRED)

# Shared code: database, hostel rules and API logic. No web library needed.
add_library(hostel_core STATIC
    src/Database.cpp
    src/HostelService.cpp
    src/ApiHandlers.cpp
)
target_include_directories(hostel_core PUBLIC src)
target_link_libraries(hostel_core PUBLIC SQLite::SQLite3)
target_compile_options(hostel_core PRIVATE -Wall -Wextra)

# Terminal menu version
add_executable(hostel_cli src/cli_main.cpp)
target_link_libraries(hostel_cli PRIVATE hostel_core)
target_compile_options(hostel_cli PRIVATE -Wall -Wextra)

# Web server version. Only built when Crow and Asio have been downloaded
# (run scripts/setup_deps.sh once to get them).
set(CROW_DIR ${CMAKE_SOURCE_DIR}/third_party/crow)
set(ASIO_DIR ${CMAKE_SOURCE_DIR}/third_party/asio/asio/include)
if(EXISTS ${CROW_DIR}/crow_all.h AND EXISTS ${ASIO_DIR}/asio.hpp)
    add_executable(hostel_server src/server_main.cpp)
    # SYSTEM hides warnings coming from the library headers
    target_include_directories(hostel_server SYSTEM PRIVATE ${CROW_DIR} ${ASIO_DIR})
    target_compile_definitions(hostel_server PRIVATE ASIO_STANDALONE)
    target_link_libraries(hostel_server PRIVATE hostel_core Threads::Threads)
else()
    message(STATUS "Crow/Asio not found, hostel_server will not be built. "
                   "Run: bash scripts/setup_deps.sh")
endif()

# Tests (run with: ctest --test-dir build --output-on-failure)
enable_testing()
add_executable(hostel_tests tests/api_test.cpp)
target_link_libraries(hostel_tests PRIVATE hostel_core)
target_compile_options(hostel_tests PRIVATE -Wall -Wextra)
target_compile_definitions(hostel_tests PRIVATE
    SCHEMA_PATH="${CMAKE_SOURCE_DIR}/schema.sql")
add_test(NAME api_logic COMMAND hostel_tests)
