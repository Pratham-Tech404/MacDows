cmake_minimum_required(VERSION 3.24)

project(MacDows
    VERSION 0.1.0
    DESCRIPTION "Independent Apple Silicon macOS compatibility research for Windows"
    LANGUAGES CXX
)

add_executable(MacDows WIN32
    src/main.cpp
)

target_compile_features(MacDows PRIVATE cxx_std_20)
target_compile_definitions(MacDows PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

target_link_libraries(MacDows PRIVATE
    ole32
    shell32
)
