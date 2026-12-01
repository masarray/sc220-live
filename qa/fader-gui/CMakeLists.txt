cmake_minimum_required(VERSION 3.22)
project(SC220FaderGuiPreview VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(JUCE_SOURCE_DIR "" CACHE PATH "Existing JUCE 8.0.14 source directory")
if(JUCE_SOURCE_DIR AND EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/juce")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.14 GIT_SHALLOW TRUE GIT_SUBMODULES "")
    FetchContent_MakeAvailable(JUCE)
endif()
include("${ROOT}/cmake/SC220FaderAssets.cmake")
juce_add_binary_data(FaderPreviewAssets SOURCES ${SC220_FADER_ASSETS}
    "${CMAKE_CURRENT_LIST_DIR}/fixtures/preview_before_mic.svg"
    "${CMAKE_CURRENT_LIST_DIR}/fixtures/preview_before_music.svg"
    "${CMAKE_CURRENT_LIST_DIR}/fixtures/preview_before_master.svg")
juce_add_console_app(SC220FaderGuiPreview PRODUCT_NAME "SC220 Fader GUI Preview")
target_sources(SC220FaderGuiPreview PRIVATE FaderGuiPreview.cpp)
target_include_directories(SC220FaderGuiPreview PRIVATE "${ROOT}/live")
target_link_libraries(SC220FaderGuiPreview PRIVATE FaderPreviewAssets juce::juce_gui_basics
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
target_compile_definitions(SC220FaderGuiPreview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
