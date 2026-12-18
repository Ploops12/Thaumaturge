cmake_minimum_required(VERSION 3.20)
project(ThaumaturgeCharacterCreator VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(THAUMATURGE_RULE_DATA_FILES
    game.json races.json classes.json equipment.json traits.json thaumaturgy.json potions.json languages.json)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/data" "${CMAKE_CURRENT_BINARY_DIR}/rule-data-config-test")
foreach(data_file IN LISTS THAUMATURGE_RULE_DATA_FILES)
    configure_file("data/${data_file}" "${CMAKE_CURRENT_BINARY_DIR}/data/${data_file}" COPYONLY)
    configure_file("data/${data_file}" "${CMAKE_CURRENT_BINARY_DIR}/rule-data-config-test/${data_file}" COPYONLY)
endforeach()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(THAUMATURGE_GUI "Build the desktop character creator" ON)
include(cmake/Dependencies.cmake)

add_library(thaumaturge_core
    src/core/character.cpp
    src/core/game.cpp
    src/core/crafting.cpp
    src/core/session.cpp
    src/core/creation.cpp
    src/core/serialization.cpp)
add_library(Thaumaturge::Core ALIAS thaumaturge_core)
set_target_properties(thaumaturge_core PROPERTIES EXPORT_NAME Core)
target_include_directories(thaumaturge_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(thaumaturge_core PUBLIC cxx_std_20)
target_link_libraries(thaumaturge_core PUBLIC ${THAUMATURGE_JSON_TARGET})
target_compile_definitions(thaumaturge_core PRIVATE
    THAUMATURGE_DEFAULT_DATA_DIR="${CMAKE_CURRENT_BINARY_DIR}/data")
target_compile_options(thaumaturge_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(thaumaturge src/cli/main.cpp)
target_link_libraries(thaumaturge PRIVATE thaumaturge_core)
target_compile_definitions(thaumaturge PRIVATE
    THAUMATURGE_INSTALL_DATA_RELATIVE="${CMAKE_INSTALL_DATADIR}/thaumaturge")

enable_testing()
add_executable(thaumaturge_core_tests tests/core_tests.cpp)
target_link_libraries(thaumaturge_core_tests PRIVATE thaumaturge_core)
add_test(NAME thaumaturge_core_tests COMMAND thaumaturge_core_tests)

add_executable(thaumaturge_rule_data_config_tests tests/rule_data_config_tests.cpp)
target_link_libraries(thaumaturge_rule_data_config_tests PRIVATE thaumaturge_core)
target_compile_definitions(thaumaturge_rule_data_config_tests PRIVATE
    THAUMATURGE_TEST_DATA_DIR="${CMAKE_CURRENT_BINARY_DIR}/rule-data-config-test")
add_test(NAME thaumaturge_rule_data_config_tests COMMAND thaumaturge_rule_data_config_tests)

install(TARGETS thaumaturge_core
    EXPORT ThaumaturgeTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(TARGETS thaumaturge RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY data/ DESTINATION "${CMAKE_INSTALL_DATADIR}/thaumaturge" FILES_MATCHING PATTERN "*.json")

set(THAUMATURGE_INSTALL_CMAKEDIR "${CMAKE_INSTALL_LIBDIR}/cmake/Thaumaturge")
configure_package_config_file(
    cmake/ThaumaturgeConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/ThaumaturgeConfig.cmake"
    INSTALL_DESTINATION "${THAUMATURGE_INSTALL_CMAKEDIR}"
    PATH_VARS CMAKE_INSTALL_DATADIR)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/ThaumaturgeConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion)
install(EXPORT ThaumaturgeTargets
    FILE ThaumaturgeTargets.cmake
    NAMESPACE Thaumaturge::
    DESTINATION "${THAUMATURGE_INSTALL_CMAKEDIR}")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/ThaumaturgeConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/ThaumaturgeConfigVersion.cmake"
    DESTINATION "${THAUMATURGE_INSTALL_CMAKEDIR}")

add_executable(thaumaturge_game_tests tests/game_tests.cpp)
target_link_libraries(thaumaturge_game_tests PRIVATE thaumaturge_core)
add_test(NAME thaumaturge_game_tests COMMAND thaumaturge_game_tests)

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND AND UNIX)
    foreach(matrix IN ITEMS all-races all-tier-one gear)
        add_test(NAME cli-${matrix} COMMAND "${CMAKE_COMMAND}" -E env
            "THAUMATURGE_CLI=$<TARGET_FILE:thaumaturge>"
            "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/cli_acceptance_sweep.py" "--${matrix}")
    endforeach()
endif()

if(THAUMATURGE_GUI)
    add_executable(thaumaturge_gui src/gui/main.cpp src/gui/icons.cpp src/gui/ui.cpp src/gui/editor.cpp src/gui/shop.cpp src/gui/workshop.cpp src/gui/crafting.cpp src/gui/folio.cpp)
    target_link_libraries(thaumaturge_gui PRIVATE Thaumaturge::Core raylib)
    add_executable(thaumaturge_icon_tests tests/icon_tests.cpp)
    target_link_libraries(thaumaturge_icon_tests PRIVATE Thaumaturge::Core)
    add_test(NAME icon-catalog COMMAND thaumaturge_icon_tests)
    target_compile_options(thaumaturge_gui PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_definitions(thaumaturge_gui PRIVATE THAUMATURGE_GUI_DATA="${CMAKE_INSTALL_DATADIR}/thaumaturge")
    file(COPY assets/fonts DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/data")
    install(DIRECTORY assets/fonts DESTINATION "${CMAKE_INSTALL_DATADIR}/thaumaturge")
    install(TARGETS thaumaturge_gui RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
add_executable(thaumaturge_session_tests tests/session_tests.cpp)
target_link_libraries(thaumaturge_session_tests PRIVATE Thaumaturge::Core)
add_test(NAME creation-session COMMAND thaumaturge_session_tests)
