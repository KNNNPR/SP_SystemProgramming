cmake_minimum_required(VERSION 3.16)
project(TextEditor LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets PrintSupport)

add_executable(TextEditor
    src/main.cpp
    src/EditorWindow.cpp
    headers/EditorWindow.hpp
    src/FindReplaceDialog.cpp
    headers/FindReplaceDialog.hpp
    src/SaveWorker.cpp
    headers/SaveWorker.hpp
)
set_target_properties(TextEditor PROPERTIES AUTOMOC ON)
target_include_directories(TextEditor PRIVATE headers)
target_compile_features(TextEditor PRIVATE cxx_std_17)
target_link_libraries(TextEditor PRIVATE Qt6::Widgets Qt6::PrintSupport)

if(MSVC)
    target_compile_options(TextEditor PRIVATE /utf-8)
endif()
