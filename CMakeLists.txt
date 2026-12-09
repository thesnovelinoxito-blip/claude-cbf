cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 20)
project(MyCBFAndroid VERSION 0.3.0)

add_library(${PROJECT_NAME} SHARED src/main.cpp src/jni_bridge.cpp)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Define la variable de entorno GEODE_SDK")
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
setup_geode_mod(${PROJECT_NAME})
