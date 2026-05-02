cmake_minimum_required(VERSION 3.20)
project(rpg_creator_tests LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

include(GoogleTest)
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(NOT DEFINED PROJECT_OUTPUT_DIR)
    set(PROJECT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/build")
endif()

file(MAKE_DIRECTORY "${PROJECT_OUTPUT_DIR}/test")
file(MAKE_DIRECTORY "${PROJECT_OUTPUT_DIR}/test/runtime")

set(GTEST_VENDORED_DIR "${PROJECT_ROOT}/lib/googletest-1.17.0")

if(NOT EXISTS "${GTEST_VENDORED_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "Vendored GoogleTest not found. Expected directory: ${GTEST_VENDORED_DIR}. "
        "Please vendor a pinned GoogleTest release there (for example v1.17.0), without its .git directory."
    )
endif()

message(STATUS "Using vendored GoogleTest from ${GTEST_VENDORED_DIR}")
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
add_subdirectory(
    "${GTEST_VENDORED_DIR}"
    "${CMAKE_BINARY_DIR}/_deps/vendored_gtest"
    EXCLUDE_FROM_ALL
)

if(TARGET gtest AND NOT TARGET GTest::gtest)
    add_library(GTest::gtest ALIAS gtest)
endif()

if(TARGET gtest_main AND NOT TARGET GTest::gtest_main)
    add_library(GTest::gtest_main ALIAS gtest_main)
endif()

find_package(Threads REQUIRED)

find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    find_package(nlohmann_json REQUIRED)
endif()

find_package(Boost REQUIRED COMPONENTS system random)

function(register_unit_tests target labels)
    gtest_discover_tests(${target}
        DISCOVERY_MODE PRE_TEST
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "${labels}"
    )
endfunction()

add_library(server_test_support STATIC
    ${PROJECT_ROOT}/src/server/server_context.cpp
    ${PROJECT_ROOT}/src/server/server_utils.cpp
    ${PROJECT_ROOT}/src/server/database_manager.cpp
    ${PROJECT_ROOT}/src/server/session_manager.cpp
    ${PROJECT_ROOT}/src/server/project_state.cpp
    ${PROJECT_ROOT}/src/server/auth_handlers.cpp
    ${PROJECT_ROOT}/src/server/project_handlers.cpp
    ${PROJECT_ROOT}/src/server/drawing_handlers.cpp
    ${PROJECT_ROOT}/src/server/chat_handlers.cpp
)

target_compile_features(server_test_support PUBLIC cxx_std_17)
target_include_directories(server_test_support PUBLIC
    ${PROJECT_ROOT}/src
    ${PROJECT_ROOT}/src/server
)
target_link_libraries(server_test_support PUBLIC
    Threads::Threads
    nlohmann_json::nlohmann_json
    Boost::system
    Boost::random
)

find_package(unofficial-sqlite3 CONFIG QUIET)
if(TARGET unofficial::sqlite3::sqlite3)
    target_link_libraries(server_test_support PUBLIC unofficial::sqlite3::sqlite3)
else()
    find_package(SQLite3 REQUIRED)
    target_link_libraries(server_test_support PUBLIC SQLite::SQLite3)
endif()

if(WIN32)
    target_link_libraries(server_test_support PUBLIC ws2_32 mswsock)
endif()

add_executable(ws_server_unit_tests
    server/ws_server_tests.cpp
)

target_compile_features(ws_server_unit_tests PRIVATE cxx_std_17)
target_include_directories(ws_server_unit_tests PRIVATE
    ${PROJECT_ROOT}/src
    ${PROJECT_ROOT}/src/server
)
target_link_libraries(ws_server_unit_tests PRIVATE
    server_test_support
    GTest::gtest
    GTest::gtest_main
)

register_unit_tests(ws_server_unit_tests "unit;server")

add_executable(drawing_handlers_unit_tests
    server/drawing_handlers_tests.cpp
)

target_compile_features(drawing_handlers_unit_tests PRIVATE cxx_std_17)
target_include_directories(drawing_handlers_unit_tests PRIVATE
    ${PROJECT_ROOT}/src
    ${PROJECT_ROOT}/src/server
)
target_link_libraries(drawing_handlers_unit_tests PRIVATE
    server_test_support
    GTest::gtest
    GTest::gtest_main
)

register_unit_tests(drawing_handlers_unit_tests "unit;server;drawing")

find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Core Widgets WebSockets Test)
if(QT_FOUND)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Widgets WebSockets Test)

    get_filename_component(TEST_ASSETS_DIR "${PROJECT_ROOT}/res/assets" ABSOLUTE)

add_library(editor_test_support STATIC
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.h
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.h
        ${PROJECT_ROOT}/src/client/editor/layers/layermanager.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layermanager.h
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.h
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.h
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.h
        ${PROJECT_ROOT}/src/client/editor/tools/outilbrosse.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilbrosse.h
        ${PROJECT_ROOT}/src/client/editor/tools/outilgomme.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilgomme.h
        ${PROJECT_ROOT}/src/client/editor/tools/outilremplissage.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/popup_remplissage.h
        ${PROJECT_ROOT}/src/client/editor/tools/outilremplissage.h
        ${PROJECT_ROOT}/src/client/editor/tools/objectselectiontool.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/objectselectiontool.h
        ${PROJECT_ROOT}/src/client/editor/tools/toolmanager.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/toolmanager.h
    )

    target_compile_features(editor_test_support PUBLIC cxx_std_17)
    target_include_directories(editor_test_support PUBLIC
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/assets
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/tools
    )
    target_compile_definitions(editor_test_support PUBLIC
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(editor_test_support PUBLIC
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    add_library(mainwindow_test_support STATIC
        ${PROJECT_ROOT}/src/client/editor/mainwindow.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow.h
        ${PROJECT_ROOT}/src/client/editor/mainwindow.ui
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_ui.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_archive.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_layers.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_network.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_objects.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_events.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/mainwindow_helpers.h
        ${PROJECT_ROOT}/src/client/editor/mainwindow/minimap.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow/minimap.h
        ${PROJECT_ROOT}/src/client/editor/chat/chatbox.cpp
        ${PROJECT_ROOT}/src/client/editor/chat/chatbox.h
        ${PROJECT_ROOT}/src/client/editor/chat/chatbox.ui
        ${PROJECT_ROOT}/src/client/projects/permission_management.cpp
        ${PROJECT_ROOT}/src/client/projects/permission_management.hpp
    )

    target_compile_features(mainwindow_test_support PUBLIC cxx_std_17)
    target_include_directories(mainwindow_test_support PUBLIC
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/assets
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/chat
    )
    set_target_properties(mainwindow_test_support PROPERTIES
        AUTOUIC_SEARCH_PATHS "${PROJECT_ROOT}/src/client/editor;${PROJECT_ROOT}/src/client/editor/chat;${PROJECT_ROOT}/src/client/projects"
    )
    target_link_libraries(mainwindow_test_support PUBLIC
        editor_test_support
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    add_executable(client_unit_tests
        client/projects/project_member_tests.cpp
        client/projects/permission_management_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
        ${PROJECT_ROOT}/src/client/projects/permission_management.cpp
    )

    target_compile_features(client_unit_tests PRIVATE cxx_std_17)
    target_include_directories(client_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(client_unit_tests PRIVATE
        GTest::gtest
        GTest::gtest_main
        Qt${QT_VERSION_MAJOR}::Core
    )

    register_unit_tests(client_unit_tests "unit;client")


    add_executable(auth_unit_tests
        client/auth/authmenu_tests.cpp
        ${PROJECT_ROOT}/src/client/auth/authmenu.cpp
        ${PROJECT_ROOT}/src/client/auth/authmenu.h
        ${PROJECT_ROOT}/src/client/auth/authmenu.ui
        ${PROJECT_ROOT}/src/client/auth/toggle_switch.cpp
        ${PROJECT_ROOT}/src/client/auth/toggle_switch.h
    )

    target_compile_features(auth_unit_tests PRIVATE cxx_std_17)
    target_include_directories(auth_unit_tests PRIVATE
        ${PROJECT_ROOT}/test/client/auth_stubs
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/auth
    )
    target_link_libraries(auth_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
    )

    register_unit_tests(auth_unit_tests "unit;client;auth")


    add_executable(project_repository_unit_tests
        client/projects/gestion_projets_basiques_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/gestion_projets_basiques.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
    )

    target_compile_features(project_repository_unit_tests PRIVATE cxx_std_17)
    target_include_directories(project_repository_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(project_repository_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    register_unit_tests(project_repository_unit_tests "unit;client;projects")


    add_executable(project_window_unit_tests
        client/projects/project_window_tests.cpp
        client/stubs/auth/authmenu.cpp
        client/stubs/auth/authmenu.h
        ${PROJECT_ROOT}/src/client/projects/project_window.cpp
        ${PROJECT_ROOT}/src/client/projects/project_window.h
        ${PROJECT_ROOT}/src/client/projects/project_window.ui
        ${PROJECT_ROOT}/src/client/projects/gestion_projets_basiques.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
        ${PROJECT_ROOT}/src/client/projects/permission_management.cpp
        ${PROJECT_ROOT}/src/client/projects/role_dialog.cpp
    )

    target_compile_features(project_window_unit_tests PRIVATE cxx_std_17)
    target_include_directories(project_window_unit_tests PRIVATE
        ${PROJECT_ROOT}/test/client/stubs
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(project_window_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    register_unit_tests(project_window_unit_tests "unit;client;projects;ui")




    add_executable(sprite_loader_unit_tests
        client/editor/assets/sprite_loader_tests.cpp
    )

    target_compile_features(sprite_loader_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(sprite_loader_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(sprite_loader_unit_tests "unit;client;editor;assets")


    add_executable(sprite_window_unit_tests
        client/editor/assets/sprite_window_tests.cpp
    )

    target_compile_features(sprite_window_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(sprite_window_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(sprite_window_unit_tests "unit;client;editor;assets;ui")

    add_executable(layer_unit_tests
        client/editor/layers/layer_tests.cpp
    )

    target_compile_features(layer_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(layer_unit_tests PRIVATE
        GTest::gtest
        GTest::gtest_main
        editor_test_support
    )

    register_unit_tests(layer_unit_tests "unit;client;editor;layers")

    add_executable(layermanager_unit_tests
        client/editor/layers/layermanager_tests.cpp
    )

    target_compile_features(layermanager_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(layermanager_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(layermanager_unit_tests "unit;client;editor;layers")

    add_executable(objectlayer_unit_tests
        client/editor/layers/objectlayer_tests.cpp
    )

    target_compile_features(objectlayer_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(objectlayer_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(objectlayer_unit_tests "unit;client;editor;layers")


    add_executable(pixellayer_unit_tests
        client/editor/layers/pixellayer_tests.cpp
    )

    target_compile_features(pixellayer_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(pixellayer_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(pixellayer_unit_tests "unit;client;editor;layers")


    add_executable(outil_unit_tests
        client/editor/tools/outil_tests.cpp
    )

    target_compile_features(outil_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(outil_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(outil_unit_tests "unit;client;editor;tools")

    add_executable(outilbrosse_unit_tests
        client/editor/tools/outilbrosse_tests.cpp
    )

    target_compile_features(outilbrosse_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(outilbrosse_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(outilbrosse_unit_tests "unit;client;editor;tools")

    add_executable(outilgomme_unit_tests
        client/editor/tools/outilgomme_tests.cpp
    )

    target_compile_features(outilgomme_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(outilgomme_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(outilgomme_unit_tests "unit;client;editor;tools")

    add_executable(objectselectiontool_unit_tests
        client/editor/tools/objectselectiontool_tests.cpp
    )

    target_compile_features(objectselectiontool_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(objectselectiontool_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(objectselectiontool_unit_tests "unit;client;editor;tools")


    add_executable(toolmanager_unit_tests
        client/editor/tools/toolmanager_tests.cpp
    )

    target_compile_features(toolmanager_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(toolmanager_unit_tests PRIVATE
        GTest::gtest
        editor_test_support
    )

    register_unit_tests(toolmanager_unit_tests "unit;client;editor;tools")

    add_executable(mainwindow_unit_tests
        client/editor/mainwindow_tests.cpp
    )

    target_compile_features(mainwindow_unit_tests PRIVATE cxx_std_17)
    target_link_libraries(mainwindow_unit_tests PRIVATE
        GTest::gtest
        mainwindow_test_support
    )

    register_unit_tests(mainwindow_unit_tests "unit;client;editor;ui")

    add_executable(role_dialog_unit_tests
        client/projects/role_dialog_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/role_dialog.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
    )

    target_compile_features(role_dialog_unit_tests PRIVATE cxx_std_17)
    target_include_directories(role_dialog_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(role_dialog_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    register_unit_tests(role_dialog_unit_tests "unit;client;projects;ui")
else()
    message(STATUS "Qt Core not found: skipping client_unit_tests")
endif()

