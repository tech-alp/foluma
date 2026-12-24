# Keep Qt from the existing Foluma/Cforgo SDK rather than pulling a second Qt from vcpkg.
vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
# Use the same Qt SDK as the application, including Qt Creator kit overrides.
# vcpkg does not know which Qt built this package. Name the new version below when Qt changes,
# or the cache returns a build for the old one.
if(NOT EXISTS "$ENV{Qt6_ROOT}/lib/cmake/Qt6/Qt6Config.cmake")
    message(FATAL_ERROR "QWindowKit requires Qt6_ROOT pointing to the Qt 6.12.1 SDK")
endif()

vcpkg_from_github(
    OUT_SOURCE_PATH
    SOURCE_PATH
    REPO
    stdware/qwindowkit
    REF
    35e88f3655720ed0537c7dd1dde243bf4a70c94c
    SHA512
    34bd64761dfdc289f1396c4d6ba32994b20fa081346fbfa50970e20b7be35570278cb421dd446ceacca60a8a155e937459695407a3c36c735ca5d730962c0b17)
vcpkg_from_github(
    OUT_SOURCE_PATH
    QMSETUP_PATH
    REPO
    stdware/qmsetup
    REF
    85c6c3c783be8af8d3f2fa492748a82da8ec9bad
    SHA512
    d584d9b278203cdde39c38fbb78539a604401a9ca0febc85bc9e21234cda82ed3bc300352bbe77013a3eb52228e85f8957bae2fba39e0ac716d138135898af1e)

vcpkg_from_github(
    OUT_SOURCE_PATH
    SYSCMDLINE_PATH
    REPO
    SineStriker/syscmdline
    REF
    5a67673ff96acbfd894ea653fbaca872fded758a
    SHA512
    186670c4e0d36760474c88f27f6e3bff88ff30557a0106cae64fca8c8132354c3534b716471bdd87fbd0453b7a82bbb6f7c53b5c9896b2b6be5dfa7fe8d02ae9)

# Supply the exact helper pinned by upstream; no Git/submodule fetch during configure.
file(MAKE_DIRECTORY "${SOURCE_PATH}/qmsetup")
file(COPY "${QMSETUP_PATH}/" DESTINATION "${SOURCE_PATH}/qmsetup")
file(MAKE_DIRECTORY "${SOURCE_PATH}/qmsetup/src/syscmdline")
file(COPY "${SYSCMDLINE_PATH}/" DESTINATION "${SOURCE_PATH}/qmsetup/src/syscmdline")
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    "-DQt6_ROOT=$ENV{Qt6_ROOT}"
    "-DCMAKE_PREFIX_PATH=$ENV{Qt6_ROOT}"
    -DQWINDOWKIT_BUILD_STATIC=ON
    -DQWINDOWKIT_BUILD_QUICK=ON
    -DQWINDOWKIT_BUILD_WIDGETS=OFF
    -DQWINDOWKIT_BUILD_EXAMPLES=OFF
    -DQWINDOWKIT_ENABLE_STYLE_AGENT=OFF
    -DQWINDOWKIT_INSTALL=ON)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME QWindowKit CONFIG_PATH lib/cmake/QWindowKit)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
