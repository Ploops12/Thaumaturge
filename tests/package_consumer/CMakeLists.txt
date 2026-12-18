cmake_minimum_required(VERSION 3.20)
project(ThaumaturgePackageConsumer LANGUAGES CXX)

find_package(Thaumaturge 0.1 CONFIG REQUIRED)

add_executable(thaumaturge_package_consumer main.cpp)
target_link_libraries(thaumaturge_package_consumer PRIVATE Thaumaturge::Core)
target_compile_definitions(thaumaturge_package_consumer PRIVATE
    THAUMATURGE_DATA_DIR="${Thaumaturge_DATA_DIR}")
