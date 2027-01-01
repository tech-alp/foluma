# Cforgo owns the toolchain and generates the host/target triplet. Its 0.4
# triplet does not key external Qt into a port ABI. Hash the actual native SDK
# into a file *inside* each affected overlay, before project() invokes vcpkg.
# This keeps the registry baseline and Cforgo triplet unchanged. A different
# kit cannot reuse an artifact built with another Qt binary or version.
function(foluma_qt_sdk_fingerprint sdk out)
    set(files lib/cmake/Qt6/Qt6ConfigVersionImpl.cmake)
    foreach(module Core Gui Quick)
        if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
            list(APPEND files "lib/Qt${module}.framework/Versions/A/Qt${module}")
        elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
            list(APPEND files "bin/Qt6${module}.dll")
            if(EXISTS "${sdk}/bin/Qt6${module}d.dll")
                list(APPEND files "bin/Qt6${module}d.dll")
            endif()
        elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
            list(APPEND files "lib/libQt6${module}.so")
        else()
            message(FATAL_ERROR "Qt-bound Foluma overlays require a native desktop Qt SDK")
        endif()
    endforeach()
    set(material "")
    foreach(file IN LISTS files)
        if(NOT EXISTS "${sdk}/${file}")
            message(FATAL_ERROR "Qt6_ROOT is not a complete native Foluma Qt SDK: ${file}")
        endif()
        file(SHA256 "${sdk}/${file}" hash)
        string(APPEND material "${file}=${hash}\n")
    endforeach()
    string(SHA256 fingerprint "${material}")
    set(${out} "${fingerprint}" PARENT_SCOPE)
endfunction()

function(foluma_qt_vcpkg_overlays)
    # A consumer embedding Foluma can resolve dependencies in its own project.
    if(
        NOT
        CMAKE_CURRENT_SOURCE_DIR
        STREQUAL
        CMAKE_SOURCE_DIR
        OR
        NOT
        CMAKE_TOOLCHAIN_FILE
        MATCHES
        "Cforgo(Toolchain|VcpkgBootstrap)\\.cmake$"
        OR
        CFORGO_PACKAGE_MANAGER
        STREQUAL
        "none"
        OR
        CFORGO_PACKAGE_MANAGER
        STREQUAL
        "conan")
        return()
    endif()
    if(NOT (FEATURE_SYNTAX_HIGHLIGHTING OR FEATURE_QWINDOWKIT OR FEATURE_SPELLING OR FEATURE_PROJECT_ARCHIVE))
        return()
    endif()
    if("$ENV{Qt6_ROOT}" STREQUAL "")
        message(FATAL_ERROR "Qt-bound Foluma vcpkg features require Qt6_ROOT in the preset environment")
    endif()

    set(sdk "$ENV{Qt6_ROOT}")
    foluma_qt_sdk_fingerprint("${sdk}" sdk_hash)
    set(ports "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../ports")
    # Include the source recipes in the generated directory key, so removing a
    # source file can never leave a stale recipe behind in an existing build.
    file(GLOB_RECURSE recipes RELATIVE "${ports}" "${ports}/*")
    list(SORT recipes)
    set(recipe_material "")
    foreach(recipe IN LISTS recipes)
        if(NOT IS_DIRECTORY "${ports}/${recipe}")
            file(SHA256 "${ports}/${recipe}" recipe_hash)
            string(APPEND recipe_material "${recipe}=${recipe_hash}\n")
        endif()
    endforeach()
    string(SHA256 key "${sdk_hash};${recipe_material}")
    set(root "${CMAKE_BINARY_DIR}/foluma-qt-ports/${key}")
    file(MAKE_DIRECTORY "${root}")
    file(COPY "${ports}/" DESTINATION "${root}")
    foreach(port IN ITEMS foluma-syntax-highlighting qwindowkit foluma-sonnet foluma-quazip)
        # vcpkg includes this file's contents in the package ABI. The Qt-free
        # ECM host port is unchanged and can remain shared across kits.
        file(WRITE "${root}/${port}/foluma-qt-sdk-abi.txt" "${sdk_hash}\n")
    endforeach()

    set(overlays "${VCPKG_OVERLAY_PORTS}")
    # Do not let an earlier generated path win when reconfiguring this build.
    foreach(path IN LISTS overlays)
        cmake_path(IS_PREFIX CMAKE_BINARY_DIR "${path}" NORMALIZE temporary)
        if(temporary AND path MATCHES "/foluma-qt-ports/")
            list(REMOVE_ITEM overlays "${path}")
        endif()
    endforeach()
    list(PREPEND overlays "${root}")
    list(REMOVE_DUPLICATES overlays)
    set(VCPKG_OVERLAY_PORTS "${overlays}" PARENT_SCOPE)
    set(FOLUMA_VCPKG_QT_ROOT "${sdk}" PARENT_SCOPE)
endfunction()
