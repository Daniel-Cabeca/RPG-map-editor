cmake_minimum_required(VERSION 3.20)
project(ws_protocol_tests LANGUAGES CXX)

add_executable(ws_protocol_tests ws_protocol_tests.cpp)
target_compile_features(ws_protocol_tests PRIVATE cxx_std_17)

find_package(Threads REQUIRED)
target_link_libraries(ws_protocol_tests PRIVATE Threads::Threads)

find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    find_package(nlohmann_json REQUIRED)
endif()
target_link_libraries(ws_protocol_tests PRIVATE nlohmann_json::nlohmann_json)

find_package(Boost REQUIRED COMPONENTS system)
target_link_libraries(ws_protocol_tests PRIVATE Boost::system)