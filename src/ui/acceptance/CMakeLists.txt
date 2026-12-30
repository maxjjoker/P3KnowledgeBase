cmake_minimum_required(VERSION 3.21)

project(P3KnowledgeBaseBSprint1Acceptance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Test)

# 独立验收时复刻 A 顶层已定义的 p3_contracts 目标，指向同一份共享头文件。
# 合入 A 的仓库后由 A 的顶层 CMake 提供 p3_contracts，不会重复定义。
if(NOT TARGET p3_contracts)
    add_library(p3_contracts INTERFACE)
    target_compile_features(p3_contracts INTERFACE cxx_std_17)
    target_include_directories(p3_contracts INTERFACE
        "${CMAKE_CURRENT_SOURCE_DIR}/../../../include")
    target_link_libraries(p3_contracts INTERFACE Qt6::Core)
endif()

# 只在独立验收时把 B 的模块作为一个静态库编进来；合入 A 的仓库时，
# A 可在顶层 add_subdirectory(src/ui) 并链接 p3_ui，或直接加入 .h/.cpp。
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_BINARY_DIR}/p3_ui)

add_executable(p3_b_editor_preview
    main.cpp
    mocknote.h
)
target_link_libraries(p3_b_editor_preview PRIVATE p3_ui)
target_include_directories(p3_b_editor_preview PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(p3_b_editor_tests
    tst_noteditorpanel.cpp
    mocknote.h
)
target_link_libraries(p3_b_editor_tests PRIVATE p3_ui Qt6::Test)
target_include_directories(p3_b_editor_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(p3_b_sprint2_tests
    tst_b_sprint2.cpp
)
target_link_libraries(p3_b_sprint2_tests PRIVATE p3_ui Qt6::Test)
target_include_directories(p3_b_sprint2_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(p3_b_sprint2_demo
    sprint2_demo.cpp
)
target_link_libraries(p3_b_sprint2_demo PRIVATE p3_ui Qt6::Test)

if(MSVC)
    target_compile_options(p3_b_editor_preview PRIVATE /utf-8 /W4)
    target_compile_options(p3_b_editor_tests PRIVATE /utf-8 /W4)
    target_compile_options(p3_b_sprint2_tests PRIVATE /utf-8 /W4)
    target_compile_options(p3_b_sprint2_demo PRIVATE /utf-8 /W4)
else()
    target_compile_options(p3_b_editor_preview PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(p3_b_editor_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(p3_b_sprint2_tests PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(p3_b_sprint2_demo PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME p3_b_editor_tests COMMAND p3_b_editor_tests)
set_tests_properties(p3_b_editor_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
add_test(NAME p3_b_sprint2_tests COMMAND p3_b_sprint2_tests)
set_tests_properties(p3_b_sprint2_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_executable(p3_b_sprint3_tests tst_b_sprint3.cpp)
target_link_libraries(p3_b_sprint3_tests PRIVATE p3_ui Qt6::Test)
if(MSVC)
    target_compile_options(p3_b_sprint3_tests PRIVATE /utf-8 /W4)
else()
    target_compile_options(p3_b_sprint3_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME p3_b_sprint3_tests COMMAND p3_b_sprint3_tests)
set_tests_properties(p3_b_sprint3_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
