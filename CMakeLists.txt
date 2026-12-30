cmake_minimum_required(VERSION 3.20)

project(ReoriteVideo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 CONFIG REQUIRED)

set(LIBVLC_ROOT "" CACHE PATH "libVLC SDK directory")

find_path(LIBVLC_INCLUDE_DIR
    vlc/vlc.h
    HINTS "${LIBVLC_ROOT}/include"
    REQUIRED
)

find_library(LIBVLC_LIBRARY
    NAMES libvlc vlc
    HINTS "${LIBVLC_ROOT}/lib"
    REQUIRED
)

add_library(ReoriteVideo STATIC
    src/Video.cpp
)

target_include_directories(ReoriteVideo
    PUBLIC include
    PRIVATE "${LIBVLC_INCLUDE_DIR}"
)

target_link_libraries(ReoriteVideo
    PUBLIC SDL2::SDL2
    PRIVATE "${LIBVLC_LIBRARY}"
)

target_compile_features(ReoriteVideo
    PUBLIC cxx_std_17
)