cmake_minimum_required(VERSION 3.20)

project(rpg_creator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_CLIENT "Build the Qt client" ON)
option(BUILD_SERVER "Build the WebSocket server" ON)
option(BUILD_TESTS  "Build the protocol tests" ON)

include(GNUInstallDirs)
include(CTest)

message(STATUS "Configuring ${PROJECT_NAME}")
message(STATUS "  BUILD_CLIENT = ${BUILD_CLIENT}")
message(STATUS "  BUILD_SERVER = ${BUILD_SERVER}")
message(STATUS "  BUILD_TESTS  = ${BUILD_TESTS}")
message(STATUS "  BUILD_TESTING = ${BUILD_TESTING}")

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
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${subdir}"
            LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${subdir}"
            ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/${subdir}"
        )
    endif()
endfunction()

# Keep the same binary layout that the README and CI already use.
set_output_dir_if_target_exists(main client)
set_output_dir_if_target_exists(ws_server server)
set_output_dir_if_target_exists(ws_protocol_tests test)

if(TARGET main)
    add_custom_target(client DEPENDS main)
endif()

if(TARGET ws_server)
    add_custom_target(server DEPENDS ws_server)
endif()

if(TARGET ws_protocol_tests)
    add_custom_target(tests DEPENDS ws_protocol_tests)
endif()

# Linux/Unix integration test: start the server, run the protocol tests, then stop the server.
if(BUILD_TESTING AND TARGET ws_server AND TARGET ws_protocol_tests AND UNIX)
    find_program(BASH_PROGRAM bash)
    find_program(TIMEOUT_PROGRAM timeout)

    if(BASH_PROGRAM AND TIMEOUT_PROGRAM)
        add_test(
            NAME ws_protocol_integration
            COMMAND ${BASH_PROGRAM} -c
                "\"$<TARGET_FILE:ws_server>\" > server.log 2>&1 & \
                 SERVER_PID=$!; \
                 trap 'kill $SERVER_PID 2>/dev/null || true' EXIT; \
                 sleep 1; \
                 ${TIMEOUT_PROGRAM} 45s \"$<TARGET_FILE:ws_protocol_tests>\""
        )

        set_tests_properties(ws_protocol_integration PROPERTIES
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/test"
        )

        add_custom_target(integration_test
            COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -R "^ws_protocol_integration$"
            DEPENDS ws_server ws_protocol_tests
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
            USES_TERMINAL
        )
    else()
        message(WARNING "bash and/or timeout not found: the integration_test target will not be available.")
    endif()
endif()
