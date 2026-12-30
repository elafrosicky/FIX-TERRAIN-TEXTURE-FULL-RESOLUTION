cmake_minimum_required(VERSION 3.21)
project(FullLandTextures VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CommonLibSSE CONFIG REQUIRED)

add_library(${PROJECT_NAME} SHARED src/plugin.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /permissive-)
