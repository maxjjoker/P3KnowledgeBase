cmake_minimum_required(VERSION 3.21)
project(P3KnowledgeBase VERSION 0.5.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)
if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(p3_contracts INTERFACE)
target_compile_features(p3_contracts INTERFACE cxx_std_17)
target_include_directories(p3_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(p3_contracts INTERFACE Qt6::Core)

add_subdirectory(src/ui)
add_subdirectory(src/core)
add_subdirectory(src/storage)

add_library(p3_snapshot STATIC src/app/SavedNoteSnapshot.cpp)
target_include_directories(p3_snapshot PUBLIC src/app)
target_link_libraries(p3_snapshot PUBLIC p3_contracts)
add_executable(P3Server src/server/Server.cpp src/server/Protocol.h)
target_link_libraries(P3Server PRIVATE p3_snapshot p3_storage p3_core Qt6::Network)
add_library(p3_client STATIC src/server/Client.cpp src/server/Client.h src/server/Protocol.h)
target_include_directories(p3_client PUBLIC src/server src/storage)
target_link_libraries(p3_client PUBLIC p3_snapshot Qt6::Network)

add_library(p3_window STATIC
    src/app/BackendPanel.cpp
    src/app/WorkspaceStyle.cpp
    src/app/WorkspaceStyle.h
    src/app/MainWindow.cpp
    src/app/NoteManagement.cpp
    src/app/SqlDiagnostics.cpp src/app/SqlDiagnostics.h
    src/app/MainWindow.h
    src/app/SavedNoteSnapshot.h
)
target_include_directories(p3_window PUBLIC src/app)
target_link_libraries(p3_window PUBLIC p3_contracts Qt6::Widgets p3_ui p3_core p3_client)
set_target_properties(p3_window PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)

add_executable(P3KnowledgeBase WIN32
    include/p3/Contracts.h
    include/p3/Sprint2.h
    include/p3/Sprint3.h
    src/app/main.cpp
)
target_link_libraries(P3KnowledgeBase PRIVATE p3_window)
add_dependencies(P3KnowledgeBase P3Server)
set_target_properties(P3KnowledgeBase PROPERTIES CXX_EXTENSIONS OFF)

option(P3_BUILD_APP_TESTS "Build shared contract and window integration tests" OFF)
if(P3_BUILD_APP_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)

    add_executable(p3_s3_contract_tests tests/Sprint3Contracts.cpp)
    target_link_libraries(p3_s3_contract_tests PRIVATE p3_contracts)
    add_test(NAME S3-00-Contracts COMMAND p3_s3_contract_tests)

    function(p3_add_test target name source module)
        add_executable(${target} src/app/tests/${source})
        target_link_libraries(${target} PRIVATE ${module} p3_storage Qt6::Test)
        set_target_properties(${target} PROPERTIES AUTOMOC ON CXX_EXTENSIONS OFF)
        add_test(NAME ${name} COMMAND ${target})
        set_tests_properties(${name} PROPERTIES
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            TIMEOUT 45
        )
    endfunction()
    p3_add_test(p3_snapshot_tests S2-05-Snapshot SnapshotTests.cpp p3_window)
    p3_add_test(p3_service_tests S3-01-Services ServiceTests.cpp p3_contracts)
    p3_add_test(p3_sprint3_tests S3-Integration Sprint3Tests.cpp p3_window)
    p3_add_test(p3_management_tests Note-Management NoteManagementTests.cpp p3_window)
    p3_add_test(p3_sql_tests SQLite-Check SqlCheckTests.cpp p3_window)
    add_executable(p3_refresh_benchmark EXCLUDE_FROM_ALL src/app/tests/RefreshBenchmark.cpp)
    target_link_libraries(p3_refresh_benchmark PRIVATE p3_window p3_storage)
    p3_add_test(p3_backend_tests Backend-IPC BackendTests.cpp p3_window)
    add_dependencies(p3_backend_tests P3Server)
endif()
