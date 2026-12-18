include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

option(THAUMATURGE_USE_SYSTEM_DEPS "Prefer installed JsonCpp and Raylib packages" ON)

# Keep JsonCpp's generic build switches local to its own subdirectory.
function(thaumaturge_fetch_jsoncpp)
    set(JSONCPP_WITH_TESTS OFF)
    set(JSONCPP_WITH_POST_BUILD_UNITTEST OFF)
    set(JSONCPP_WITH_PKGCONFIG_SUPPORT OFF)
    set(JSONCPP_WITH_CMAKE_PACKAGE ON)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_STATIC_LIBS ON)
    set(BUILD_OBJECT_LIBS OFF)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    FetchContent_Declare(jsoncpp
        URL https://codeload.github.com/open-source-parsers/jsoncpp/tar.gz/refs/tags/1.9.6
        URL_HASH SHA256=f93b6dd7ce796b13d02c108bc9f79812245a82e577581c4c9aabe57075c90ea2)
    FetchContent_MakeAvailable(jsoncpp)
    # Expose the same public target as the installed JsonCpp package.
    include("${jsoncpp_SOURCE_DIR}/jsoncpp-namespaced-targets.cmake")
endfunction()

if(THAUMATURGE_USE_SYSTEM_DEPS)
    find_package(jsoncpp 1.9.5 CONFIG QUIET)
    if(NOT TARGET JsonCpp::JsonCpp)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(JSONCPP QUIET IMPORTED_TARGET jsoncpp>=1.9.5)
        endif()
    endif()
endif()

if(TARGET PkgConfig::JSONCPP AND NOT TARGET JsonCpp::JsonCpp)
    set(THAUMATURGE_JSON_TARGET PkgConfig::JSONCPP)
else()
    if(NOT TARGET JsonCpp::JsonCpp)
        thaumaturge_fetch_jsoncpp()
    endif()
    set(THAUMATURGE_JSON_TARGET JsonCpp::JsonCpp)
endif()

if(THAUMATURGE_GUI)
    if(THAUMATURGE_USE_SYSTEM_DEPS)
        find_package(raylib 6 CONFIG QUIET)
    endif()
    if(NOT TARGET raylib)
        # Raylib 6.0 includes GLFW. Respect platform overrides from the caller.
        FetchContent_Declare(raylib
            URL https://codeload.github.com/raysan5/raylib/tar.gz/dbc56a87da87d973a9c5baa4e7438a9d20121d28
            URL_HASH SHA256=81b06ce7c19cf3b634b0271c23c361ba6ad8bf45fb8b036abbfeb4260ec1e126)
        FetchContent_MakeAvailable(raylib)
    endif()
endif()
