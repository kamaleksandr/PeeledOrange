cmake_minimum_required(VERSION 3.14)
project(peeled_orange VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Build options (disabled by default)
option(ENABLE_DEBUG "Enable debug mode (DEBUG_MODE)" OFF)
option(ENABLE_TLS "Enable TLS/SSL support (TLS_MODE)" OFF)
option(ENABLE_DATABASE "Enable database client (DATABASE_CLIENT)" OFF)
option(BUILD_SHARED_LIBS "Build shared library" OFF)
option(BUILD_DEMO "Build demo server" OFF)

# Find dependencies (only if needed)
if(ENABLE_TLS)
    find_package(OpenSSL REQUIRED)
endif()

if(ENABLE_DATABASE)
    find_package(PostgreSQL REQUIRED)
endif()

# Build the core library
add_library(peeled_orange
    src/multiplexer.cpp
    src/tcp_server.cpp
    src/types.cpp
    src/db_client.cpp
    src/common.cpp
)

target_include_directories(peeled_orange
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

# Preprocessor flags and system libraries
if(ENABLE_DEBUG)
    target_compile_definitions(peeled_orange PRIVATE DEBUG_MODE)
endif()

if(ENABLE_TLS)
    target_compile_definitions(peeled_orange PRIVATE TLS_MODE)
    target_link_libraries(peeled_orange PRIVATE OpenSSL::SSL OpenSSL::Crypto)
endif()

if(ENABLE_DATABASE)
    target_compile_definitions(peeled_orange PRIVATE DATABASE_CLIENT)
    target_link_libraries(peeled_orange PRIVATE PostgreSQL::PostgreSQL)
endif()

# System libraries (pthread, dl, rt)
find_package(Threads REQUIRED)
target_link_libraries(peeled_orange
    PRIVATE
        Threads::Threads
        ${CMAKE_DL_LIBS}
        rt
)

# Install the library
include(GNUInstallDirs)
install(TARGETS peeled_orange
    EXPORT peeled_orangeTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Export for find_package
export(EXPORT peeled_orangeTargets
    FILE "${CMAKE_CURRENT_BINARY_DIR}/peeled_orangeTargets.cmake"
)

# Example (if exists)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/examples/echo_server.cpp)
    add_executable(echo_server examples/echo_server.cpp)
    target_link_libraries(echo_server PRIVATE peeled_orange)
endif()