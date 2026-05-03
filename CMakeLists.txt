cmake_minimum_required(VERSION 3.20)

project(rpg_creator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_CLIENT "Build the Qt client" ON)
option(BUILD_SERVER "Build the WebSocket server" ON)
option(BUILD_TESTS  "Build the automated tests" OFF)

include(GNUInstallDirs)
include(CTest)

set(PROJECT_OUTPUT_DIR "${CMAKE_BINARY_DIR}" CACHE PATH
    "Directory where final client/server/test binaries are written")

message(STATUS "Configuring ${PROJECT_NAME}")
message(STATUS "  BUILD_CLIENT = ${BUILD_CLIENT}")
message(STATUS "  BUILD_SERVER = ${BUILD_SERVER}")
message(STATUS "  BUILD_TESTS  = ${BUILD_TESTS}")
message(STATUS "  BUILD_TESTING = ${BUILD_TESTING}")
message(STATUS "  PROJECT_OUTPUT_DIR = ${PROJECT_OUTPUT_DIR}")

if(BUILD_SERVER)
    add_subdirectory(src/server)
endif()

if(BUILD_CLIENT)
    add_subdirectory(src/client)
endif()

if(BUILD_TESTS)
    add_subdirectory(test)
endif()

function(set_output_dir_if_target_exists target subdir)
    if(TARGET ${target})
        set_target_properties(${target} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${PROJECT_OUTPUT_DIR}/${subdir}"
            LIBRARY_OUTPUT_DIRECTORY "${PROJECT_OUTPUT_DIR}/${subdir}"
            ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_OUTPUT_DIR}/${subdir}"
        )
    endif()
endfunction()

# Keep the same binary layout that the README and CI use.
set_output_dir_if_target_exists(main client)
set_output_dir_if_target_exists(ws_server server)
set_output_dir_if_target_exists(client_unit_tests test)
set_output_dir_if_target_exists(auth_unit_tests test)
set_output_dir_if_target_exists(project_repository_unit_tests test)
set_output_dir_if_target_exists(project_window_unit_tests test)
set_output_dir_if_target_exists(role_dialog_unit_tests test)
set_output_dir_if_target_exists(sprite_loader_unit_tests test)
set_output_dir_if_target_exists(sprite_window_unit_tests test)
set_output_dir_if_target_exists(layer_unit_tests test)
set_output_dir_if_target_exists(layermanager_unit_tests test)
set_output_dir_if_target_exists(objectlayer_unit_tests test)
set_output_dir_if_target_exists(pixellayer_unit_tests test)
set_output_dir_if_target_exists(outil_unit_tests test)
set_output_dir_if_target_exists(outilbrosse_unit_tests test)
set_output_dir_if_target_exists(outilgomme_unit_tests test)
set_output_dir_if_target_exists(objectselectiontool_unit_tests test)
set_output_dir_if_target_exists(toolmanager_unit_tests test)
set_output_dir_if_target_exists(mainwindow_unit_tests test)
set_output_dir_if_target_exists(ws_server_unit_tests test)
set_output_dir_if_target_exists(drawing_handlers_unit_tests test)

if(TARGET main)
    add_custom_target(client DEPENDS main)
endif()

if(TARGET ws_server)
    add_custom_target(server DEPENDS ws_server)
endif()

set(ALL_TEST_TARGETS)
set(UNIT_TEST_TARGETS)

if(TARGET client_unit_tests)
    list(APPEND ALL_TEST_TARGETS client_unit_tests)
    list(APPEND UNIT_TEST_TARGETS client_unit_tests)
endif()

if(TARGET auth_unit_tests)
    list(APPEND ALL_TEST_TARGETS auth_unit_tests)
    list(APPEND UNIT_TEST_TARGETS auth_unit_tests)
endif()

if(TARGET project_repository_unit_tests)
    list(APPEND ALL_TEST_TARGETS project_repository_unit_tests)
    list(APPEND UNIT_TEST_TARGETS project_repository_unit_tests)
endif()

if(TARGET project_window_unit_tests)
    list(APPEND ALL_TEST_TARGETS project_window_unit_tests)
    list(APPEND UNIT_TEST_TARGETS project_window_unit_tests)
endif()

if(TARGET role_dialog_unit_tests)
    list(APPEND ALL_TEST_TARGETS role_dialog_unit_tests)
    list(APPEND UNIT_TEST_TARGETS role_dialog_unit_tests)
endif()

if(TARGET sprite_loader_unit_tests)
    list(APPEND ALL_TEST_TARGETS sprite_loader_unit_tests)
    list(APPEND UNIT_TEST_TARGETS sprite_loader_unit_tests)
endif()

if(TARGET sprite_window_unit_tests)
    list(APPEND ALL_TEST_TARGETS sprite_window_unit_tests)
    list(APPEND UNIT_TEST_TARGETS sprite_window_unit_tests)
endif()

if(TARGET layer_unit_tests)
    list(APPEND ALL_TEST_TARGETS layer_unit_tests)
    list(APPEND UNIT_TEST_TARGETS layer_unit_tests)
endif()

if(TARGET layermanager_unit_tests)
    list(APPEND ALL_TEST_TARGETS layermanager_unit_tests)
    list(APPEND UNIT_TEST_TARGETS layermanager_unit_tests)
endif()

if(TARGET objectlayer_unit_tests)
    list(APPEND ALL_TEST_TARGETS objectlayer_unit_tests)
    list(APPEND UNIT_TEST_TARGETS objectlayer_unit_tests)
endif()

if(TARGET pixellayer_unit_tests)
    list(APPEND ALL_TEST_TARGETS pixellayer_unit_tests)
    list(APPEND UNIT_TEST_TARGETS pixellayer_unit_tests)
endif()

if(TARGET outil_unit_tests)
    list(APPEND ALL_TEST_TARGETS outil_unit_tests)
    list(APPEND UNIT_TEST_TARGETS outil_unit_tests)
endif()

if(TARGET outilbrosse_unit_tests)
    list(APPEND ALL_TEST_TARGETS outilbrosse_unit_tests)
    list(APPEND UNIT_TEST_TARGETS outilbrosse_unit_tests)
endif()

if(TARGET outilgomme_unit_tests)
    list(APPEND ALL_TEST_TARGETS outilgomme_unit_tests)
    list(APPEND UNIT_TEST_TARGETS outilgomme_unit_tests)
endif()

if(TARGET objectselectiontool_unit_tests)
    list(APPEND ALL_TEST_TARGETS objectselectiontool_unit_tests)
    list(APPEND UNIT_TEST_TARGETS objectselectiontool_unit_tests)
endif()

if(TARGET toolmanager_unit_tests)
    list(APPEND ALL_TEST_TARGETS toolmanager_unit_tests)
    list(APPEND UNIT_TEST_TARGETS toolmanager_unit_tests)
endif()

if(TARGET mainwindow_unit_tests)
    list(APPEND ALL_TEST_TARGETS mainwindow_unit_tests)
    list(APPEND UNIT_TEST_TARGETS mainwindow_unit_tests)
endif()

if(TARGET ws_server_unit_tests)
    list(APPEND ALL_TEST_TARGETS ws_server_unit_tests)
    list(APPEND UNIT_TEST_TARGETS ws_server_unit_tests)
endif()

if(TARGET drawing_handlers_unit_tests)
    list(APPEND ALL_TEST_TARGETS drawing_handlers_unit_tests)
    list(APPEND UNIT_TEST_TARGETS drawing_handlers_unit_tests)
endif()

if(ALL_TEST_TARGETS)
    add_custom_target(tests DEPENDS ${ALL_TEST_TARGETS})
endif()

if(BUILD_TESTING AND UNIT_TEST_TARGETS)
    add_custom_target(unit_test
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -L unit
        DEPENDS ${UNIT_TEST_TARGETS}
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
        USES_TERMINAL
    )
endif()

