# FastGox Client
cmake_minimum_required(VERSION 3.16)
project(FastGoxClient 
    VERSION 1.0.0
    DESCRIPTION "FastGox C++ Client"
    LANGUAGES CXX
)

# C++20 standard (needed for std::span and std::expected)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Include current directory for headers
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# Source files (now in root directory)
set(CLIENT_SOURCES
    nano_client.cpp
    protocol.cpp
    tcp_socket.cpp
    tcp_connection.cpp
    message_handler.cpp
    main.cpp
)

# Create main executable
add_executable(fastgox_client ${CLIENT_SOURCES})

# Compile options
foreach(TARGET fastgox_client)
    target_compile_options(${TARGET} PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W3>
        $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>>:-Wall -Wextra>
    )
    
    # Windows needs ws2_32 library
    if(WIN32)
        target_link_libraries(${TARGET} PRIVATE ws2_32)
    endif()
endforeach()

# Using embedded nlohmann/json (single header version)
# No additional configuration needed, directly use json.hpp in include directory