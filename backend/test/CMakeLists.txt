# ---------------------------------------------------------------------------
# GoogleTest discovery: prefer a locally installed package, otherwise fetch
# ---------------------------------------------------------------------------
if(APPLE)
    # Prefer Homebrew over auto-activated Conda base environments on macOS
    find_package(GTest QUIET HINTS /opt/homebrew /usr/local)
else()
    find_package(GTest QUIET)
endif()

if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/releases/download/v1.16.0/googletest-1.16.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    # Prevent overriding parent project compiler/linker settings on Windows
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    # Do not install GoogleTest headers/libs alongside our project
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

include(GoogleTest)

# Helper to register a GoogleTest executable and expose all TEST() cases to CTest
function(bookstore_add_gtest target_name label)
    add_executable(${target_name} ${ARGN})
    target_link_libraries(${target_name}
        PRIVATE
            bookstore_core
            bookstore_build_options
            GTest::gtest_main
    )
    gtest_discover_tests(${target_name}
        PROPERTIES LABELS "${label}"
    )
endfunction()

# ---------------------------------------------------------------------------
# Unit Tests (test/unit/*_test.cpp)
#   Run with: ctest --test-dir build -L unit --output-on-failure
# ---------------------------------------------------------------------------
file(GLOB BOOKSTORE_UNIT_TEST_SOURCES CONFIGURE_DEPENDS
    "unit/*_test.cpp"
)

if(BOOKSTORE_UNIT_TEST_SOURCES)
    bookstore_add_gtest(bookstore_unit_tests unit ${BOOKSTORE_UNIT_TEST_SOURCES})
endif()

# ---------------------------------------------------------------------------
# Integration Tests (test/integration/*_test.cpp)
#   Run with: ctest --test-dir build -L integration --output-on-failure
# ---------------------------------------------------------------------------
file(GLOB BOOKSTORE_INTEGRATION_TEST_SOURCES CONFIGURE_DEPENDS
    "integration/*_test.cpp"
)

if(BOOKSTORE_INTEGRATION_TEST_SOURCES)
    bookstore_add_gtest(bookstore_integration_tests integration ${BOOKSTORE_INTEGRATION_TEST_SOURCES})
endif()

# ---------------------------------------------------------------------------
# HTTP Server Contract Tests (test/server/*_test.cpp)
#   Enabled when -DBOOKSTORE_BUILD_SERVER=ON (set by the `server-dev` preset).
#   Run with: ctest --preset server --output-on-failure
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_SERVER)
    file(GLOB BOOKSTORE_SERVER_TEST_SOURCES CONFIGURE_DEPENDS
        "server/*_test.cpp"
    )

    if(BOOKSTORE_SERVER_TEST_SOURCES)
        add_executable(bookstore_server_tests ${BOOKSTORE_SERVER_TEST_SOURCES})
        target_link_libraries(bookstore_server_tests
            PRIVATE
                bookstore_server_lib
                bookstore_build_options
                GTest::gtest_main
        )
        if(WIN32)
            target_compile_definitions(bookstore_server_tests
                PRIVATE
                    WIN32_LEAN_AND_MEAN
                    NOMINMAX
            )
        endif()
        gtest_discover_tests(bookstore_server_tests
            PROPERTIES LABELS "server"
        )
    endif()
endif()

# ---------------------------------------------------------------------------
# E2E Tests (test/e2e/run_tests)
#   Enabled via -DBOOKSTORE_ENABLE_E2E_TESTS=ON (set by the `dev` preset) when
#   local public testcases are present at <repo>/testcases/config.json.
#   Run with: ctest --preset e2e --output-on-failure
# ---------------------------------------------------------------------------
if(BOOKSTORE_ENABLE_E2E_TESTS AND EXISTS "${CMAKE_SOURCE_DIR}/testcases/config.json")
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_FOUND)
        add_test(
            NAME bookstore_e2e_tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/e2e/run_tests"
                    --executable "$<TARGET_FILE:code>"
                    --testcases "${CMAKE_SOURCE_DIR}/testcases"
        )
        set_tests_properties(bookstore_e2e_tests PROPERTIES LABELS "e2e")
    endif()
endif()
