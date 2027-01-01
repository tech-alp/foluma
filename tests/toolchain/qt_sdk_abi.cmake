cmake_minimum_required(VERSION 3.30)
include("${OVERLAY_MODULE}")

# Exercise the macOS kit layout without requiring Qt in the core test profile.
set(CMAKE_HOST_SYSTEM_NAME Darwin)
set(files
    lib/cmake/Qt6/Qt6ConfigVersionImpl.cmake
    lib/QtCore.framework/Versions/A/QtCore
    lib/QtGui.framework/Versions/A/QtGui
    lib/QtQuick.framework/Versions/A/QtQuick)
foreach(kit IN ITEMS first relocated)
    foreach(file IN LISTS files)
        cmake_path(GET file PARENT_PATH directory)
        file(MAKE_DIRECTORY "${TEST_ROOT}/${kit}/${directory}")
        file(WRITE "${TEST_ROOT}/${kit}/${file}" "fixture:${file}\n")
    endforeach()
endforeach()
foluma_qt_sdk_fingerprint("${TEST_ROOT}/first" initial)
foluma_qt_sdk_fingerprint("${TEST_ROOT}/relocated" same)
if(NOT initial STREQUAL same)
    message(FATAL_ERROR "Relocating an unchanged Qt kit should not invalidate the port ABI")
endif()
file(APPEND "${TEST_ROOT}/relocated/lib/QtQuick.framework/Versions/A/QtQuick" "different SDK binary\n")
foluma_qt_sdk_fingerprint("${TEST_ROOT}/relocated" changed)
if(initial STREQUAL changed)
    message(FATAL_ERROR "A different Qt library must change the overlay ABI key")
endif()
