add_library(p3_ui STATIC
    noteditorpanel.h
    noteditorpanel.cpp
    SearchPanel.h
    SearchPanel.cpp
    BacklinksPanel.h
    BacklinksPanel.cpp
    GraphView.h
    GraphView.cpp
)

target_include_directories(p3_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(p3_ui PUBLIC p3_contracts Qt6::Widgets)
target_compile_features(p3_ui PUBLIC cxx_std_17)

set_target_properties(p3_ui PROPERTIES
    AUTOMOC ON
    AUTOUIC OFF
    AUTORCC OFF
)

if(MSVC)
    target_compile_options(p3_ui PRIVATE /utf-8 /W4)
else()
    target_compile_options(p3_ui PRIVATE -Wall -Wextra -Wpedantic)
endif()
