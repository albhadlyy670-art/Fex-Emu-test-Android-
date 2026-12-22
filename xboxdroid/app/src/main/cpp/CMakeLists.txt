cmake_minimum_required(VERSION 3.18)
project(xboxdroid CXX)
set(CMAKE_CXX_STANDARD 17)
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../../../core)
add_library(xboxdroid SHARED
    jni_bridge.cpp
    diag.cpp
    ${CORE}/host/HostMemory.cpp)
target_include_directories(xboxdroid PRIVATE ${CORE})
target_link_libraries(xboxdroid vulkan log android)
