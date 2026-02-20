cmake_minimum_required(VERSION 3.20)
project(ws_server LANGUAGES CXX)

find_package(nlohmann_json CONFIG REQUIRED)

add_executable(ws_server ws_server.cpp)
target_compile_features(ws_server PRIVATE cxx_std_17)


# JSON (vcpkg)
target_link_libraries(ws_server PRIVATE nlohmann_json::nlohmann_json)

# Boost (vcpkg)
find_package(Boost REQUIRED COMPONENTS system)
target_link_libraries(ws_server PRIVATE Boost::system)

# SQLite3 (vcpkg) - NOUVEAU !
find_package(unofficial-sqlite3 CONFIG REQUIRED)
target_link_libraries(ws_server PRIVATE unofficial::sqlite3::sqlite3)

# WinSock (obligatoire sur Windows pour Asio)
if (WIN32)
  target_link_libraries(ws_server PRIVATE ws2_32 mswsock)
endif()
