include(FetchContent)
fetchcontent_declare(
    foluma_toastify
    GIT_REPOSITORY https://github.com/tech-alp/QtToastify.git
    GIT_TAG 944c9ef38374435110a19d08c6f18c04771bc5e1)
block()
    set(BUILD_TESTS OFF)
    set(BUILD_PLAYGROUND OFF)
    set(BUILD_SHARED_LIBS OFF)
    fetchcontent_makeavailable(foluma_toastify)
endblock()
