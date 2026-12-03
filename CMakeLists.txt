cmake_minimum_required(VERSION 3.25)

project(low_latency_order_book
    VERSION 0.3.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ============================================================
# Common headers
# ============================================================

add_library(lob_headers INTERFACE)

target_include_directories(lob_headers
    INTERFACE
        ${PROJECT_SOURCE_DIR}/include
)

# ============================================================
# Main compiled code
# ============================================================

add_library(lob_core STATIC
    src/output/trade_csv_writer.cpp
)

target_link_libraries(lob_core
    PUBLIC
        lob_headers
)

target_compile_options(lob_core
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
)

# ============================================================
# Main execution
# ============================================================
find_package(Threads REQUIRED)

add_executable(lob_engine src/main.cpp)

target_link_libraries(lob_engine
    PRIVATE
        lob_core
        lob_headers
        Threads::Threads
)

target_compile_options(lob_engine
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
)