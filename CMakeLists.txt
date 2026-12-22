cmake_minimum_required(VERSION 3.18)
project(xboxdroid CXX)
set(CMAKE_CXX_STANDARD 17)
add_library(xbhost STATIC core/host/HostMemory.cpp)
add_executable(host_memory_test tests/host_memory_test.cpp)
target_link_libraries(host_memory_test xbhost)
# Android: build via Gradle externalNativeBuild with -DANDROID_ABI=arm64-v8a
