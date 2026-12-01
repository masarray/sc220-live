cmake_minimum_required(VERSION 3.22)
project(SC220ConsoleGuiPreview VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(JUCE_SOURCE_DIR "" CACHE PATH "Existing JUCE source")
if(JUCE_SOURCE_DIR AND EXISTS "${JUCE_SOURCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/juce")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.14 GIT_SHALLOW TRUE GIT_SUBMODULES "")
    FetchContent_MakeAvailable(JUCE)
endif()
juce_add_binary_data(ConsolePreviewAssets SOURCES
    "${ROOT}/assets/ui/sc220_mkii_device_alpha.png"
    "${ROOT}/assets/ui/sc220_thumb_mic.svg"
    "${ROOT}/assets/ui/sc220_thumb_music.svg"
    "${ROOT}/assets/ui/sc220_thumb_master.svg"
    "${ROOT}/assets/ui/sc220_button_graphite_normal.svg"
    "${ROOT}/assets/ui/sc220_button_graphite_active.svg"
    "${ROOT}/assets/ui/sc220_button_graphite_pressed.svg"
    "${ROOT}/assets/ui/sc220_button_graphite_disabled.svg"
    "${ROOT}/assets/ui/sc220_button_ivory_normal.svg"
    "${ROOT}/assets/ui/sc220_button_ivory_active.svg"
    "${ROOT}/assets/ui/sc220_button_ivory_pressed.svg"
    "${ROOT}/assets/ui/sc220_button_ivory_disabled.svg")
juce_add_console_app(SC220ConsoleGuiPreview PRODUCT_NAME "SC220 Console Artwork Preview")
target_sources(SC220ConsoleGuiPreview PRIVATE ConsoleGuiPreview.cpp)
target_include_directories(SC220ConsoleGuiPreview PRIVATE "${ROOT}/live")
target_link_libraries(SC220ConsoleGuiPreview PRIVATE ConsolePreviewAssets juce::juce_gui_basics
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
target_compile_definitions(SC220ConsoleGuiPreview PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
