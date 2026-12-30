cmake_minimum_required(VERSION 3.21)
project(P3KnowledgeBase VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_library(p3_contracts INTERFACE)
target_compile_features(p3_contracts INTERFACE cxx_std_17)
target_include_directories(p3_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(p3_contracts INTERFACE Qt6::Core)

add_subdirectory(src/ui)
add_subdirectory(src/core)
add_subdirectory(src/storage)

add_executable(P3KnowledgeBase WIN32
    include/p3/Contracts.h
    src/app/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.h
)
set_target_properties(P3KnowledgeBase PROPERTIES
    AUTOMOC ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(P3KnowledgeBase PRIVATE p3_contracts Qt6::Widgets p3_ui p3_core p3_storage)

if(MSVC)
    target_compile_options(P3KnowledgeBase PRIVATE /utf-8)
endif()
