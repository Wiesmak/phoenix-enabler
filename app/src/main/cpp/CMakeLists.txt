cmake_minimum_required(VERSION 3.22.1)

project(phoenix_unlock LANGUAGES CXX)

add_library(
    phoenix_unlock
    SHARED
    phoenix_unlock.cpp
)

target_compile_features(
    phoenix_unlock PRIVATE cxx_std_20
)

target_link_libraries(
    phoenix_unlock PRIVATE log dl
)