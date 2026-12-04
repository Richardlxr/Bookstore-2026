# ---------------------------------------------------------------------------
# Core Library: bookstore_core
#   Headers: backend/include/bookstore/...
#   Sources: backend/src/...
#   IMPORTANT: Never put `int main()` in bookstore_core so CLI, Server, and
#   GoogleTest binaries can all link against the same core library.
# ---------------------------------------------------------------------------
set(BOOKSTORE_CORE_SOURCES
    # Add your .cpp implementation files under src/ here as you build modules, e.g.:
    # src/storage/block_list.cpp
    # src/account/account_manager.cpp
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
# HTTP Server Executable: bookstore_server (optional, for Electron GUI bonus)
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_SERVER)
    add_executable(bookstore_server
        server/main.cpp
    )

    target_link_libraries(bookstore_server
        PRIVATE
            bookstore_core
            bookstore_build_options
    )
endif()

# ---------------------------------------------------------------------------
# Tests (GoogleTest + CTest)
# ---------------------------------------------------------------------------
if(BOOKSTORE_BUILD_TESTS)
    add_subdirectory(test)
endif()
