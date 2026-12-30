cmake_minimum_required(VERSION 3.21)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(p3_storage LANGUAGES CXX)
    find_package(Qt6 REQUIRED COMPONENTS Core Sql)

    add_library(p3_contracts INTERFACE)
    target_compile_features(p3_contracts INTERFACE cxx_std_17)
    target_include_directories(p3_contracts INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/../../include")
    target_link_libraries(p3_contracts INTERFACE Qt6::Core)
endif()

# 顶层构建时 A 可能只 find_package 了 Core。全文索引需要 Qt6::Sql，
# 这里在模块内部自足补齐，不要求修改顶层 CMakeLists.txt。
if(NOT TARGET Qt6::Sql)
    find_package(Qt6 REQUIRED COMPONENTS Sql)
endif()

add_library(p3_storage STATIC
    FileNoteStore.cpp FileNoteStore.h FileNoteManagement.cpp
    FileAttachmentStore.cpp FileAttachmentStore.h
    SqliteSearchIndex.cpp SqliteSearchIndex.h
    SqlCheck.cpp SqlCheck.h)
target_include_directories(p3_storage PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(p3_storage PUBLIC p3_contracts Qt6::Sql)
set_target_properties(p3_storage PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(p3_storage PRIVATE /utf-8)
endif()

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    enable_testing()
    add_executable(FileNoteStoreTests tests/FileNoteStoreTests.cpp)
    add_executable(FixturesCheck tests/FixturesCheck.cpp)
    add_executable(SearchIndexTests tests/SearchIndexTests.cpp)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(AttachmentTests tests/AttachmentTests.cpp)
    target_link_libraries(AttachmentTests PRIVATE Qt6::Test)
    set_target_properties(AttachmentTests PROPERTIES AUTOMOC ON)
    add_executable(NoteManagementTests tests/NoteManagementTests.cpp)
    target_link_libraries(NoteManagementTests PRIVATE Qt6::Test)
    set_target_properties(NoteManagementTests PROPERTIES AUTOMOC ON)
    add_test(NAME NoteManagement COMMAND NoteManagementTests)
    set_tests_properties(NoteManagement PROPERTIES TIMEOUT 45)
    foreach(test_target IN ITEMS FileNoteStoreTests FixturesCheck SearchIndexTests AttachmentTests NoteManagementTests)
        target_link_libraries(${test_target} PRIVATE p3_storage)
        set_target_properties(${test_target} PROPERTIES CXX_EXTENSIONS OFF)
        if(MSVC)
            target_compile_options(${test_target} PRIVATE /utf-8)
        endif()
    endforeach()
    add_test(NAME S1-04-FileNoteStore COMMAND FileNoteStoreTests "${CMAKE_CURRENT_BINARY_DIR}")
    add_test(NAME S1-04-Fixtures COMMAND FixturesCheck)
    set_tests_properties(S1-04-Fixtures PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")
    # S2-04：三篇样例固定放在仓库根的 tests/fixtures/sprint2，测试只复制到临时目录，不写回原件。
    add_test(NAME S2-04-SearchIndex COMMAND SearchIndexTests "${CMAKE_CURRENT_BINARY_DIR}")
    set_tests_properties(S2-04-SearchIndex PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")
    add_test(NAME S3-04-06-Attachments COMMAND AttachmentTests)
    set_tests_properties(S3-04-06-Attachments PROPERTIES
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../.." TIMEOUT 45)
endif()
