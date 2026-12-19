include(FetchContent)
set(FOLUMA_QANAVA_COMMIT 9585b586ba5c07614dd5f2ffb4f44312e3d94bfe)
fetchcontent_declare(
    QuickQanava
    URL https://codeload.github.com/cneben/QuickQanava/tar.gz/${FOLUMA_QANAVA_COMMIT}
    URL_HASH SHA256=90b81ebbe9196c07aab1a924854338643daf4aff13e9fac919c917c8aab48043
    SOURCE_SUBDIR src)
# Upstream's root resets the C++ standard to 17; consume only its library.
fetchcontent_makeavailable(QuickQanava)
message(STATUS "Foluma QuickQanava 2.5.0: ${FOLUMA_QANAVA_COMMIT}")
install(FILES ${quickqanava_SOURCE_DIR}/licence.txt DESTINATION share/foluma/licenses/QuickQanava)
install(FILES ${quickqanava_SOURCE_DIR}/src/bezier/LICENSE.txt DESTINATION share/foluma/licenses/QuickQanava/bezier)
