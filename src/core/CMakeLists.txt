cmake_minimum_required(VERSION 3.21)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(p3_core LANGUAGES CXX)
    find_package(Qt6 REQUIRED COMPONENTS Core Test)

    add_library(p3_contracts INTERFACE)
    target_compile_features(p3_contracts INTERFACE cxx_std_17)
    target_include_directories(p3_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../../include")
    target_link_libraries(p3_contracts INTERFACE Qt6::Core)
endif()

add_library(p3_core STATIC
    ForceDirectedLayout.cpp
    ForceDirectedLayout.h
    MarkdownLinkExtractor.cpp
    MarkdownLinkExtractor.h
    NoteGraphBuilder.cpp
    NoteGraphBuilder.h
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include/p3/Contracts.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include/p3/Sprint2.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../include/p3/Sprint3.h"
)
target_compile_features(p3_core PUBLIC cxx_std_17)
target_include_directories(p3_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(p3_core PUBLIC p3_contracts)
set_target_properties(p3_core PROPERTIES CXX_EXTENSIONS OFF)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    enable_testing()
    add_executable(p3_core_test tests/test_markdown_link_extractor.cpp)
    target_link_libraries(p3_core_test PRIVATE p3_core Qt6::Test)
    set_target_properties(p3_core_test PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(p3_core_test PRIVATE /utf-8)
    endif()
    add_test(NAME p3_core_test COMMAND p3_core_test)

    add_executable(p3_core_s2_03_test tests/test_note_graph_builder.cpp)
    target_link_libraries(p3_core_s2_03_test PRIVATE p3_core Qt6::Test)
    target_compile_definitions(p3_core_s2_03_test PRIVATE
        P3_SPRINT2_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/sprint2")
    set_target_properties(p3_core_s2_03_test PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(p3_core_s2_03_test PRIVATE /utf-8)
    endif()
    add_test(NAME p3_core_s2_03_test COMMAND p3_core_s2_03_test)

    add_executable(p3_core_layout_test tests/test_force_directed_layout.cpp)
    target_link_libraries(p3_core_layout_test PRIVATE p3_core Qt6::Test)
    target_compile_definitions(p3_core_layout_test PRIVATE
        P3_SPRINT3_LIBRARY="${CMAKE_CURRENT_SOURCE_DIR}/../../tests/fixtures/sprint3/library")
    set_target_properties(p3_core_layout_test PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(p3_core_layout_test PRIVATE /utf-8)
    endif()
    add_test(NAME S3-03-Layout COMMAND p3_core_layout_test)
    set_tests_properties(S3-03-Layout PROPERTIES TIMEOUT 30)

    add_executable(p3_core_rename_test tests/test_rewrite_links.cpp)
    target_link_libraries(p3_core_rename_test PRIVATE p3_core Qt6::Test)
    set_target_properties(p3_core_rename_test PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(p3_core_rename_test PRIVATE /utf-8)
    endif()
    add_test(NAME C4-RewriteLinks COMMAND p3_core_rename_test)
endif()
