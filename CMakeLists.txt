
cmake_minimum_required(VERSION 3.20)

project(ReoriteVideo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 CONFIG REQUIRED)

set(LIBVLC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/dependencies")

find_path(LIBVLC_INCLUDE_DIR
    NAMES vlc/vlc.h
    PATHS "${LIBVLC_ROOT}/include"
    NO_DEFAULT_PATH
    REQUIRED
)

find_library(LIBVLC_LIBRARY
    NAMES libvlc
    PATHS "${LIBVLC_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED
)

set(LIBVLCPP_INCLUDE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libvlcpp-v3.0.0"
)

add_library(ReoriteVideo STATIC
    src/Video.cpp
)

target_include_directories(ReoriteVideo
    PUBLIC
        include
    PRIVATE
        "${LIBVLC_INCLUDE_DIR}"
        "${LIBVLCPP_INCLUDE_DIR}"
)

target_link_libraries(ReoriteVideo
    PUBLIC SDL2::SDL2
    PRIVATE "${LIBVLC_LIBRARY}"
)

target_compile_features(ReoriteVideo
    PUBLIC cxx_std_17
)
