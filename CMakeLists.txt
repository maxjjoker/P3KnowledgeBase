cmake_minimum_required(VERSION 3.21)
project(P3KnowledgeBase VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

add_library(p3_contracts INTERFACE)
target_compile_features(p3_contracts INTERFACE cxx_std_17)
target_include_directories(p3_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(p3_contracts INTERFACE Qt6::Core)

add_subdirectory(src/ui)
add_subdirectory(src/core)
add_subdirectory(src/storage)

set(P3_WINDOW_SOURCES
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    src/app/SavedNoteSnapshot.cpp
    src/app/SavedNoteSnapshot.h
)

add_executable(P3KnowledgeBase WIN32
    include/p3/Contracts.h
    include/p3/Sprint2.h
    src/app/main.cpp
    ${P3_WINDOW_SOURCES}
)
set_target_properties(P3KnowledgeBase PROPERTIES
    AUTOMOC ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(P3KnowledgeBase PRIVATE p3_contracts Qt6::Widgets p3_ui p3_core p3_storage)

if(MSVC)
    target_compile_options(P3KnowledgeBase PRIVATE /utf-8)
endif()

option(P3_BUILD_APP_TESTS "Build Sprint 2 snapshot integration tests" OFF)
if(P3_BUILD_APP_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(p3_snapshot_tests
        src/app/tests/SnapshotTests.cpp
        ${P3_WINDOW_SOURCES}
    )
    target_include_directories(p3_snapshot_tests PRIVATE src/app)
    target_link_libraries(p3_snapshot_tests PRIVATE p3_ui p3_storage p3_core Qt6::Test)
    set_target_properties(p3_snapshot_tests PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(p3_snapshot_tests PRIVATE /utf-8)
    endif()
    add_test(NAME S2-05-Snapshot COMMAND p3_snapshot_tests)
    set_tests_properties(S2-05-Snapshot PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 30
    )
endif()
