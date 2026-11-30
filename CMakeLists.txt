cmake_minimum_required(VERSION 3.20)
project(dungeon_finder LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Threads REQUIRED)

# Merge xpple submodule + geode overlay into the build tree (overlay wins).
set(CUBI_SRC "${CMAKE_SOURCE_DIR}/third_party/cubiomes")
set(CUBI_OVERLAY "${CMAKE_SOURCE_DIR}/third_party/cubiomes-overlay")
set(CUBI_MERGED "${CMAKE_BINARY_DIR}/cubiomes-merged")
if(NOT EXISTS "${CUBI_SRC}/noise.c")
    message(FATAL_ERROR "Missing cubiomes submodule at third_party/cubiomes (git submodule update --init)")
endif()
if(NOT EXISTS "${CUBI_OVERLAY}/cmake/CubiomesModules.cmake")
    message(FATAL_ERROR "Missing cubiomes-overlay (geode extras)")
endif()
file(REMOVE_RECURSE "${CUBI_MERGED}")
file(COPY "${CUBI_SRC}/" DESTINATION "${CUBI_MERGED}")
file(COPY "${CUBI_OVERLAY}/" DESTINATION "${CUBI_MERGED}")

include("${CUBI_MERGED}/cmake/CubiomesModules.cmake")
cubiomes_add_modules(ROOT "${CUBI_MERGED}"
    PREFIX DungeonCubiomes
    MODULES Biomes Structures Java263)

set(GEODE_T "${CMAKE_SOURCE_DIR}/vendor/geode_terrain")

add_library(terrain_biomes STATIC "${GEODE_T}/src/structure_layout/biome_bridge.c")
target_link_libraries(terrain_biomes PUBLIC DungeonCubiomes::Biomes)
target_include_directories(terrain_biomes PRIVATE "${CUBI_MERGED}")
target_compile_options(terrain_biomes PRIVATE -O3 -fwrapv -ffp-contract=off)

add_library(geode_terrain STATIC
    "${GEODE_T}/src/geode.cpp"
    "${GEODE_T}/src/terrain.cpp"
    "${GEODE_T}/src/carver.cpp"
    "${GEODE_T}/src/structures.cpp"
    "${GEODE_T}/src/overwrites.cpp"
    "${GEODE_T}/src/structure_layout/layout.cpp"
    "${GEODE_T}/src/structure_layout/climate263.cpp")
target_include_directories(geode_terrain PUBLIC
    "${GEODE_T}/src"
    "${GEODE_T}/data"
    "${GEODE_T}/src/structure_layout"
    "${CUBI_MERGED}"
    "${CUBI_MERGED}/extensions")
target_link_libraries(geode_terrain PUBLIC terrain_biomes DungeonCubiomes::Java263 Threads::Threads)
target_compile_options(geode_terrain PRIVATE -O3 -Wall -Wextra -ffp-contract=off)
target_compile_features(geode_terrain PUBLIC cxx_std_20)

add_library(mineshaft_gen STATIC vendor/mineshaft_gen/mineshaft_gen.c)
target_include_directories(mineshaft_gen PUBLIC "${CMAKE_SOURCE_DIR}/vendor/mineshaft_gen")
target_compile_options(mineshaft_gen PRIVATE -O3 -fwrapv)

add_library(mineshaft_spawner STATIC
    src/mineshaft/mineshaft_replay.cpp
    src/mineshaft/worldgen_bridge.cpp
    src/mineshaft/biome_mineshaft.c
    src/mineshaft/mineshaft_origins.c
    src/mineshaft/rng.cpp)
target_include_directories(mineshaft_spawner PUBLIC
    "${CMAKE_SOURCE_DIR}/src/mineshaft"
    "${CMAKE_SOURCE_DIR}/vendor/mineshaft_gen"
    "${GEODE_T}/src"
    "${CUBI_MERGED}")
target_link_libraries(mineshaft_spawner PUBLIC geode_terrain mineshaft_gen DungeonCubiomes::Structures)
target_compile_options(mineshaft_spawner PRIVATE -O3 -Wall -Wextra -ffp-contract=off)
target_compile_features(mineshaft_spawner PUBLIC cxx_std_20)

add_library(dungeon_core STATIC
    src/dungeon_search.cpp
    src/dungeon_multi.cpp
    src/mineshaft_search.cpp
    src/version.cpp)
target_include_directories(dungeon_core PUBLIC
    "${CMAKE_SOURCE_DIR}/include"
    "${CMAKE_SOURCE_DIR}/src"
    "${GEODE_T}/src"
    "${CUBI_MERGED}")
target_link_libraries(dungeon_core PUBLIC geode_terrain mineshaft_spawner DungeonCubiomes::Structures)
target_compile_options(dungeon_core PRIVATE -O3 -Wall -Wextra -ffp-contract=off)
add_library(MinecraftFinders::Dungeon ALIAS dungeon_core)

option(DUNGEON_BUILD_CLI "Build dungeon-finder CLI" ON)
if(DUNGEON_BUILD_CLI)
    add_executable(dungeon-finder src/main.cpp)
    target_link_libraries(dungeon-finder PRIVATE dungeon_core)
    if(NOT MSVC)
        target_link_options(dungeon-finder PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

option(DUNGEON_BUILD_JNI "Build dungeonjni shared library" OFF)
if(DUNGEON_BUILD_JNI)
    find_package(JNI REQUIRED)
    add_library(dungeonjni SHARED src/jni/dungeon_jni.cpp)
    set_target_properties(dungeonjni PROPERTIES PREFIX "" OUTPUT_NAME "dungeonjni")
    target_include_directories(dungeonjni PRIVATE ${JNI_INCLUDE_DIRS})
    target_link_libraries(dungeonjni PRIVATE dungeon_core ${JNI_LIBRARIES})
    if(WIN32 AND NOT MSVC)
        # Match LowY portable JNI: fully static MinGW runtime (no libwinpthread-1.dll).
        target_link_options(dungeonjni PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()
