vcpkg_check_linkage(ONLY_STATIC_LIBRARY)
# vcpkg does not know which Qt built this package. Name the new version below when Qt changes,
# or the cache returns a build for the old one.
if(NOT EXISTS "$ENV{Qt6_ROOT}/lib/cmake/Qt6/Qt6Config.cmake")
    message(FATAL_ERROR "Foluma syntax highlighting requires Qt6_ROOT pointing to the Qt 6.12.1 SDK")
endif()
vcpkg_download_distfile(
    ARCHIVE
    URLS
    "https://download.kde.org/stable/frameworks/6.33/syntax-highlighting-${VERSION}.tar.xz"
    "https://download.kde.org/Attic/frameworks/6.33/syntax-highlighting-${VERSION}.tar.xz"
    FILENAME
    "syntax-highlighting-${VERSION}.tar.xz"
    SHA512
    d1f930b030995cdd25b9877115b1ee7c77c617be2e1d7345b99cc33e68b80c462283fb0e5458cf627fc0fe7505577fef36f7284e3210c9046e061a87642b81c2)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    "-DQt6_ROOT=$ENV{Qt6_ROOT}"
    "-DCMAKE_PREFIX_PATH=$ENV{Qt6_ROOT}"
    "-DECM_DIR=${CURRENT_HOST_INSTALLED_DIR}/share/foluma-kde-ecm/ECM/cmake"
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
