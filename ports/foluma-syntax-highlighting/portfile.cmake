vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
if(NOT EXISTS "$ENV{Qt6_ROOT}/lib/cmake/Qt6/Qt6Config.cmake")
    message(FATAL_ERROR "Foluma syntax highlighting requires Qt6_ROOT pointing to the Qt SDK")
endif()
vcpkg_download_distfile(
    ARCHIVE
    URLS
    "https://download.kde.org/Attic/frameworks/6.14/syntax-highlighting-${VERSION}.tar.xz"
    FILENAME
    "syntax-highlighting-${VERSION}.tar.xz"
    SHA512
    9763f778d1bc9635a2ca2f7515c2d2a59948775751781c9fc5abe3acbd5a63fc4123024fafb56fd4a1be174af1fae0ddf23dec78e15713db5805dfe51e176547)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    "-DQt6_ROOT=$ENV{Qt6_ROOT}"
    "-DCMAKE_PREFIX_PATH=$ENV{Qt6_ROOT}"
    "-DECM_DIR=${CURRENT_HOST_INSTALLED_DIR}/share/ecm"
    -DBUILD_TESTING=OFF
    -DCMAKE_DISABLE_FIND_PACKAGE_XercesC=ON
    -DCMAKE_DISABLE_FIND_PACKAGE_Qt6Quick=ON
    -DNO_STANDARD_PATHS=ON)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME KF6SyntaxHighlighting CONFIG_PATH lib/cmake/KF6SyntaxHighlighting)
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(
    FILE_LIST
    "${SOURCE_PATH}/LICENSES/MIT.txt"
    "${SOURCE_PATH}/LICENSES/LGPL-2.0-or-later.txt"
    "${SOURCE_PATH}/LICENSES/LGPL-2.1-or-later.txt"
    "${SOURCE_PATH}/LICENSES/CC0-1.0.txt"
    "${SOURCE_PATH}/LICENSES/GPL-2.0-only.txt")
