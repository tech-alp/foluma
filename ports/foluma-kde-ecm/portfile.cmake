set(VCPKG_POLICY_EMPTY_INCLUDE_FOLDER enabled)
set(VCPKG_BUILD_TYPE release)

vcpkg_download_distfile(
    ARCHIVE
    URLS
    "https://download.kde.org/stable/frameworks/6.33/extra-cmake-modules-${VERSION}.tar.xz"
    "https://download.kde.org/Attic/frameworks/6.33/extra-cmake-modules-${VERSION}.tar.xz"
    FILENAME
    "extra-cmake-modules-${VERSION}.tar.xz"
    SHA512
    9148f45572d624539d5d5504a85023de88fbc54d10ce42838b19c2c59b7b79f148e0a5f5bee36caba52c8476bf7f8c9370b5ce87ab855646dbaa29bfe3cdd2b2)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")
# Keep ECM relocatable and avoid colliding with the registry's ECM port.
vcpkg_replace_string("${SOURCE_PATH}/ECMConfig.cmake.in" "@CMAKE_INSTALL_PREFIX@" "\${PACKAGE_PREFIX_DIR}")
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    -DSHARE_INSTALL_DIR:STRING=share/foluma-kde-ecm
    -DBUILD_HTML_DOCS=OFF
    -DBUILD_MAN_DOCS=OFF
    -DBUILD_QTHELP_DOCS=OFF
    -DBUILD_TESTING=OFF)
vcpkg_cmake_install()
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING-CMAKE-SCRIPTS")
