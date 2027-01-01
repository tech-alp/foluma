include(FetchContent)

# Preserve the previously tested Foluma pin. Only the Storyboard feature links the renderer.
set(storyboard_qanava_commit 9585b586ba5c07614dd5f2ffb4f44312e3d94bfe)
fetchcontent_declare(
    QuickQanava
    URL https://codeload.github.com/cneben/QuickQanava/tar.gz/${storyboard_qanava_commit}
    URL_HASH SHA256=90b81ebbe9196c07aab1a924854338643daf4aff13e9fac919c917c8aab48043
    SOURCE_SUBDIR src)
fetchcontent_makeavailable(QuickQanava)
install(FILES ${quickqanava_SOURCE_DIR}/licence.txt DESTINATION share/foluma/licenses/QuickQanava)
install(FILES ${quickqanava_SOURCE_DIR}/src/bezier/LICENSE.txt DESTINATION share/foluma/licenses/QuickQanava/bezier)
