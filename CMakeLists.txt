cmake_minimum_required(VERSION 3.16)
project(CampusNavigator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(campus_core STATIC
    core/util.cpp
    core/graph.cpp
    core/algorithms.cpp
    core/storage.cpp
)
target_include_directories(campus_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(campus_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(campus_cli
    cli/render.cpp
    cli/main.cpp
)
target_link_libraries(campus_cli PRIVATE campus_core)
target_compile_options(campus_cli PRIVATE -Wall -Wextra -Wpedantic)

add_executable(campus_server
    server/server.cpp
)
target_include_directories(campus_server SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party)
target_link_libraries(campus_server PRIVATE campus_core Threads::Threads)
target_compile_options(campus_server PRIVATE -Wall -Wextra -Wpedantic)
if(WIN32)
    target_compile_definitions(campus_server PRIVATE _WIN32_WINNT=0x0A00)
    target_link_libraries(campus_server PRIVATE ws2_32 wsock32)
endif()

add_executable(test_core
    tests/test_core.cpp
)
target_link_libraries(test_core PRIVATE campus_core)
target_compile_options(test_core PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_test(NAME core_unit_tests COMMAND test_core WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
