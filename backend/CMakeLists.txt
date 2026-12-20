# ---------------------------------------------------------------------------
# Core Library: bookstore_core
#   Headers: backend/include/bookstore/...
#   Sources: backend/src/...
#   IMPORTANT: Never put `int main()` in bookstore_core so CLI, Server, and
#   GoogleTest binaries can all link against the same core library.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE BOOKSTORE_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

if(BOOKSTORE_CORE_SOURCES)
    add_library(bookstore_core STATIC ${BOOKSTORE_CORE_SOURCES})
    target_include_directories(bookstore_core
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
    target_link_libraries(bookstore_core
        PRIVATE
            bookstore_build_options
    )
else()
    # Header-only fallback while src/ has no .cpp files yet
    add_library(bookstore_core INTERFACE)
    target_include_directories(bookstore_core
        INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )
endif()

# ---------------------------------------------------------------------------
# CLI Executable: code (for OJ evaluation and local E2E testing)
# ---------------------------------------------------------------------------
add_executable(code
    cli/main.cpp
)

target_link_libraries(code
    PRIVATE
        bookstore_core
        bookstore_build_options
)

# ---------------------------------------------------------------------------
# HTTP Server Library & Executable: bookstore_server (optional, for Electron GUI bonus)
#   Enabled only when -DBOOKSTORE_BUILD_SERVER=ON so OJ offline builds stay minimal.
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_SERVER)
    include(FetchContent)

    # Fetch pinned header-only dependencies directly to stay cross-platform and avoid
    # picking up mismatched headers from auto-activated Conda environments.
    set(JSON_BuildTests OFF CACHE INTERNAL "")
    set(JSON_Install OFF CACHE INTERNAL "")
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)

    set(HTTPLIB_COMPILE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        httplib
        URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.18.3.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(httplib)

    add_library(bookstore_server_lib STATIC
        server/dto_json.cpp
        server/http_server.cpp
    )

    target_include_directories(bookstore_server_lib
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/server"
    )

    target_link_libraries(bookstore_server_lib
        PUBLIC
            bookstore_core
            nlohmann_json::nlohmann_json
            httplib::httplib
        PRIVATE
            bookstore_build_options
    )

    if(WIN32)
        target_compile_definitions(bookstore_server_lib
            PRIVATE
                WIN32_LEAN_AND_MEAN
                NOMINMAX
        )
    endif()

    add_executable(bookstore_server
        server/main.cpp
    )

    target_link_libraries(bookstore_server
        PRIVATE
            bookstore_server_lib
            bookstore_build_options
    )
endif()

# ---------------------------------------------------------------------------
# Tests (GoogleTest + CTest)
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_TESTS)
    add_subdirectory(test)
endif()
