cmake_minimum_required(VERSION 3.20)
project(rpg_creator_tests LANGUAGES CXX)

include(GoogleTest)

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/test")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/test/runtime")

find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    find_package(nlohmann_json REQUIRED)
endif()

find_package(Boost REQUIRED COMPONENTS system)

find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Core)
if(QT_FOUND)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)

    add_executable(client_unit_tests
        client/project_member_tests.cpp
        client/permission_tests.cpp
        ${CMAKE_SOURCE_DIR}/src/client/projects/project_member.cpp
        ${CMAKE_SOURCE_DIR}/src/client/projects/permission_management.cpp
    )

    target_compile_features(client_unit_tests PRIVATE cxx_std_17)
    target_include_directories(client_unit_tests PRIVATE
        ${CMAKE_SOURCE_DIR}/src/client/projects
    )
    target_link_libraries(client_unit_tests PRIVATE
        GTest::gtest_main
        Qt${QT_VERSION_MAJOR}::Core
    )

    gtest_discover_tests(client_unit_tests
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client"
    )
else()
    message(STATUS "Qt Core not found: skipping client_unit_tests")
endif()

if(TARGET ws_server)
    add_executable(ws_protocol_tests ws_protocol_tests.cpp)
    target_compile_features(ws_protocol_tests PRIVATE cxx_std_17)
    target_link_libraries(ws_protocol_tests PRIVATE
        GTest::gtest_main
        Threads::Threads
        nlohmann_json::nlohmann_json
        Boost::system
    )
    target_compile_definitions(ws_protocol_tests PRIVATE
        WS_SERVER_BINARY="$<TARGET_FILE:ws_server>"
    )

    gtest_discover_tests(ws_protocol_tests
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "integration;server"
    )
else()
    message(STATUS "ws_server target not available: skipping ws_protocol_tests")
endif()
