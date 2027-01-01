# Preserve the shared Core library and dynamically discovered native provider.
vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)
if(NOT EXISTS "$ENV{Qt6_ROOT}/lib/cmake/Qt6/Qt6Config.cmake")
    message(FATAL_ERROR "Foluma Sonnet requires Qt6_ROOT pointing to the external Qt SDK")
endif()

# The pinned archive contains upstream commit d7fa8d4c9fddc6dbab3a749ac37b6f25c9e2ed02.
vcpkg_from_github(
    OUT_SOURCE_PATH
    SOURCE_PATH
    REPO
    KDE/sonnet
    REF
    "v${VERSION}"
    SHA512
    e0f1854b2d1369162dfcefe01820b022edcf8f770abced9b6ce78bb155f988c462f9ee83df7961149ba6d35d49a4ee3c2f7b9d7e964c1c03c58882aac73f7c95)
set(macho_options)
if(VCPKG_TARGET_IS_OSX)
    # KDE's default install-name setting points at the producer's prefix.
    # Disable that setting so CMake's portable @rpath install name is retained.
    list(APPEND macho_options "-DKDE_SKIP_RPATH_SETTINGS=ON" "-DCMAKE_INSTALL_NAME_DIR=@rpath")
    # vcpkg's Mach-O fixup scans shared libraries and executables, not Qt
    # MODULE bundles. Give the native plugin its installed relative RPATH
    # while building it so a cached package never refers to the staging dir.
    vcpkg_replace_string(
        "${SOURCE_PATH}/src/plugins/nsspellchecker/CMakeLists.txt"
        [=[set_target_properties(sonnet_nsspellchecker PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${SONNET_PLUGIN_OUTPUT_DIRECTORY})]=]
        [=[set_target_properties(sonnet_nsspellchecker PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${SONNET_PLUGIN_OUTPUT_DIRECTORY} INSTALL_RPATH "@loader_path/../../../lib" INSTALL_RPATH_USE_LINK_PATH OFF)]=]
    )
endif()
set(disable_hunspell ON)
if(VCPKG_TARGET_IS_LINUX)
    set(disable_hunspell OFF)
endif()
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    ${macho_options}
    "-DQt6_ROOT=$ENV{Qt6_ROOT}"
    "-DCMAKE_PREFIX_PATH=$ENV{Qt6_ROOT}"
    "-DECM_DIR=${CURRENT_HOST_INSTALLED_DIR}/share/foluma-kde-ecm/ECM/cmake"
    -DBUILD_SHARED_LIBS=ON
    -DBUILD_TESTING=OFF
    -DSONNET_USE_WIDGETS=OFF
    -DSONNET_USE_QML=OFF
    -DSONNET_NO_BACKENDS=OFF
    -DKDE_INSTALL_PLUGINDIR=plugins
    -DCMAKE_DISABLE_FIND_PACKAGE_ASPELL=ON
    -DCMAKE_DISABLE_FIND_PACKAGE_HSPELL=ON
    "-DCMAKE_DISABLE_FIND_PACKAGE_HUNSPELL=${disable_hunspell}"
    -DCMAKE_DISABLE_FIND_PACKAGE_VOIKKO=ON)
vcpkg_cmake_install()
if(VCPKG_TARGET_IS_OSX)
    find_program(otool NAMES otool REQUIRED)
    set(native_plugins "${CURRENT_PACKAGES_DIR}/plugins/kf6/sonnet/sonnet_nsspellchecker.dylib"
        "${CURRENT_PACKAGES_DIR}/debug/plugins/kf6/sonnet/sonnet_nsspellchecker.dylib")
    if(NOT EXISTS "${CURRENT_PACKAGES_DIR}/plugins/kf6/sonnet/sonnet_nsspellchecker.dylib")
        message(FATAL_ERROR "The native macOS Sonnet provider is missing")
    endif()
    foreach(plugin IN LISTS native_plugins)
        if(NOT EXISTS "${plugin}")
            continue()
        endif()
        execute_process(COMMAND "${otool}" -L "${plugin}" OUTPUT_VARIABLE links COMMAND_ERROR_IS_FATAL ANY)
        execute_process(COMMAND "${otool}" -l "${plugin}" OUTPUT_VARIABLE commands COMMAND_ERROR_IS_FATAL ANY)
        # The first otool line is the inspected path, not a load command.
        foreach(output IN ITEMS links commands)
            string(FIND "${${output}}" "\n" header)
            math(EXPR first "${header} + 1")
            string(SUBSTRING "${${output}}" ${first} -1 ${output})
        endforeach()
        if(
            NOT
            links
            MATCHES
            "@rpath/libKF6SonnetCore"
            OR
            NOT
            commands
            MATCHES
            "@loader_path/../../../lib"
            OR
            links
            MATCHES
            "/packages/foluma-sonnet"
            OR
            commands
            MATCHES
            "/packages/foluma-sonnet")
            message(FATAL_ERROR "The installed Sonnet plugin must not depend on its vcpkg staging prefix")
        endif()
    endforeach()
endif()
vcpkg_cmake_config_fixup(PACKAGE_NAME KF6Sonnet CONFIG_PATH lib/cmake/KF6Sonnet)
vcpkg_copy_pdbs()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(
    FILE_LIST
    "${SOURCE_PATH}/LICENSES/BSD-3-Clause.txt"
    "${SOURCE_PATH}/LICENSES/CC0-1.0.txt"
    "${SOURCE_PATH}/LICENSES/LGPL-2.0-or-later.txt"
    "${SOURCE_PATH}/LICENSES/LGPL-2.1-or-later.txt")
