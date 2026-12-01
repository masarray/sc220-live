# Source-only CMake validation of the exact production translation units.
# No private ASK-P token, compiler, or Steinberg SDK download is required.
cmake_minimum_required(VERSION 3.22)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(OUT "${CMAKE_CURRENT_BINARY_DIR}/sc220-generated-qa")
file(MAKE_DIRECTORY "${OUT}")
set(SC220_UI_SOURCE "${ROOT}/live/SC220MainComponent.cpp")
set(SC220_UI_GENERATED_SOURCE "${OUT}/SC220MainComponent_Aligned.cpp")
include("${ROOT}/cmake/GenerateSC220AlignedUi.cmake")
file(READ "${SC220_ENGINE_GENERATED_SOURCE}" ENGINE)
file(READ "${SC220_UI_MONITOR_GENERATED_SOURCE}" UI)
foreach(required IN ITEMS "voiceVst3.process (voiceBlock, voiceMidi)" "monitorOutput.push" "noiseClean.shouldCaptureProfile()" "truePeakOversampler")
  string(FIND "${ENGINE}" "${required}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "Effective engine lost required source: ${required}")
  endif()
endforeach()
foreach(required IN ITEMS "voiceFxButton" "monitorOutputBox" "musicCueButton")
  string(FIND "${UI}" "${required}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "Effective UI lost required source: ${required}")
  endif()
endforeach()
message(STATUS "PASS: SC220 canonical generated engine/UI/app sources")

# Channel material mapping must survive the complete generated UI pipeline.
foreach(required IN ITEMS
    "sc220::fader::draw (g, slider, cap, alpha)"
    "sc220::fader::capBounds (centreX, sliderPos, width, height)"
    "sc220::fader::setRole (sc220Fader, sc220::fader::Role::mic)"
    "sc220::fader::setRole (sc220MonoLeftFader, sc220::fader::Role::mic)"
    "sc220::fader::setRole (sc220MonoRightFader, sc220::fader::Role::mic)"
    "sc220::fader::setRole (pcFader, sc220::fader::Role::music)"
    "sc220::fader::setRole (streamFader, sc220::fader::Role::master)")
  string(FIND "${UI}" "${required}" found)
  if(found EQUAL -1)
    message(FATAL_ERROR "Fader material missing from effective UI: ${required}")
  endif()
endforeach()

# No duplicate parent-painted legacy scale or stock track may remain.
foreach(forbidden IN ITEMS "drawFaderScale (" "track.expanded (2.0f, 1.0f)")
  string(FIND "${UI}" "${forbidden}" found)
  if(NOT found EQUAL -1)
    message(FATAL_ERROR "Legacy fader rendering still active: ${forbidden}")
  endif()
endforeach()
string(FIND "${UI}" "sc220::fader::drawTrackAndScale (g, slider, centreX" found)
if(found EQUAL -1)
  message(FATAL_ERROR "Full SVG-derived fader surface missing")
endif()
