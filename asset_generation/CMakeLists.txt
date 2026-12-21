cmake_minimum_required(VERSION 3.16)
project(dungeon_asset_generation LANGUAGES CXX)

add_library(dungeon_assets
    src/exporter.cpp
    src/generator.cpp
    src/mesh.cpp
    src/noise.cpp
)
target_include_directories(dungeon_assets PUBLIC include)
target_compile_features(dungeon_assets PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(dungeon_assets PRIVATE /W4)
else()
    target_compile_options(dungeon_assets PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(dungeon_asset_generator src/main.cpp)
target_link_libraries(dungeon_asset_generator PRIVATE dungeon_assets)

include(CTest)
if(BUILD_TESTING)
    add_executable(dungeon_assets_tests tests/test_main.cpp)
    target_link_libraries(dungeon_assets_tests PRIVATE dungeon_assets)
    add_test(NAME dungeon_assets_tests COMMAND dungeon_assets_tests)
endif()
