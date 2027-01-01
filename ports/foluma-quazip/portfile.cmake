# The standard registry port brings another Qt; use the host SDK instead.
vcpkg_check_linkage(ONLY_DYNAMIC_LIBRARY)
if(NOT EXISTS "$ENV{Qt6_ROOT}/lib/cmake/Qt6/Qt6Config.cmake")
    message(FATAL_ERROR "Foluma QuaZip requires Qt6_ROOT pointing to the external Qt SDK")
endif()

# The pinned archive contains upstream commit 3108956647d02547615d4b9aca71b0c517f6dda1.
vcpkg_from_github(
    OUT_SOURCE_PATH
    SOURCE_PATH
    REPO
    stachenov/quazip
    REF
    "v${VERSION}"
    SHA512
    423e38def8f93c4c3e7d261227ce0d38f9048d84e2aca029e21b5d0b71915a7ab14d3836a7ed3081cf9f6d3369aaf4eec44ffe2d652cc1a011c211bb940b7e91)
vcpkg_cmake_configure(
    SOURCE_PATH
    "${SOURCE_PATH}"
    OPTIONS
    "-DQt6_ROOT=$ENV{Qt6_ROOT}"
    "-DCMAKE_PREFIX_PATH=$ENV{Qt6_ROOT}"
    -DBUILD_SHARED_LIBS=ON
    -DQUAZIP_INSTALL=ON
    -DQUAZIP_QT_MAJOR_VERSION=6
    -DQUAZIP_ENABLE_QTEXTCODEC=OFF
    -DQUAZIP_BZIP2=OFF
    -DQUAZIP_FETCH_LIBS=OFF
    -DQUAZIP_FORCE_FETCH_LIBS=OFF
    -DQUAZIP_USE_QT_ZLIB=OFF
    -DQUAZIP_ENABLE_TESTS=OFF)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME QuaZip-Qt6 CONFIG_PATH lib/cmake/QuaZip-Qt6-${VERSION})
vcpkg_copy_pdbs()
# Qt's external SDK does not provide Qt pkg-config modules.
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/lib/pkgconfig" "${CURRENT_PACKAGES_DIR}/debug/lib/pkgconfig")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING")
