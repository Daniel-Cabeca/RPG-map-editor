cmake_minimum_required(VERSION 3.20)
project(ws_server LANGUAGES CXX)

add_executable(ws_server
    ws_server.cpp
    server_context.cpp
    server_utils.cpp
    database_manager.cpp
    session_manager.cpp
    project_state.cpp
    auth_handlers.cpp
    project_handlers.cpp
    drawing_handlers.cpp
    chat_handlers.cpp
)
target_compile_features(ws_server PRIVATE cxx_std_17)

# ── Threads (-lpthread obligatoire Linux) ─────────────────────────────────────
find_package(Threads REQUIRED)
target_link_libraries(ws_server PRIVATE Threads::Threads)

# ── JSON ──────────────────────────────────────────────────────────────────────
find_path(NLOHMANN_JSON_INCLUDE_DIR nlohmann/json.hpp)
if(NLOHMANN_JSON_INCLUDE_DIR)
    target_include_directories(ws_server PRIVATE ${NLOHMANN_JSON_INCLUDE_DIR})
endif()

find_package(nlohmann_json CONFIG QUIET)
if(nlohmann_json_FOUND)
    target_link_libraries(ws_server PRIVATE nlohmann_json::nlohmann_json)
endif()

# ── Boost ─────────────────────────────────────────────────────────────────────
set(Boost_NO_BOOST_CMAKE ON)
find_package(Boost REQUIRED COMPONENTS system random)
target_link_libraries(ws_server PRIVATE Boost::system Boost::random)

# ── SQLite3 : vcpkg (Windows) ou système (Linux) ──────────────────────────────
find_package(unofficial-sqlite3 CONFIG QUIET)
if(TARGET unofficial::sqlite3::sqlite3)
    message(STATUS "SQLite3 via vcpkg")
    target_link_libraries(ws_server PRIVATE unofficial::sqlite3::sqlite3)
else()
    find_package(SQLite3 REQUIRED)
    message(STATUS "SQLite3 système (${SQLite3_VERSION})")
    target_link_libraries(ws_server PRIVATE SQLite::SQLite3)
endif()

# ── WinSock (Windows uniquement) ─────────────────────────────────────────────
if(WIN32)
    target_link_libraries(ws_server PRIVATE ws2_32 mswsock)
endif()
