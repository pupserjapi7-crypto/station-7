# ============================================================================
#  STATION 7 - First-Person-Horrorspiel (C++ / raylib)
#  Build:  cmake -S . -B build && cmake --build build --config Release
#  Windows bin: build/Release/station7.exe   Linux bin: build/station7
# ============================================================================
cmake_minimum_required(VERSION 3.20)
project(Station7 LANGUAGES C CXX VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Statische CRT projektweit (auch fuer raylib, das per FetchContent dazukommt).
# Wird nur beim Spiel gesetzt, linkt raylib gegen MSVCRT-DLLs und die EXE
# braucht das Visual-C++-Redistributable - das soll sie gerade nicht.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)
endif()

# Single-config generators ohne Build-Type -> Release (sonst laeuft das Spiel
# unoptimiert und die Shader-Beleuchtung wird auf schwacher Hardware zaeh.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
#  raylib besorgen
#  1) Systempaket (Linux: sudo apt install libraylib-dev) oder vcpkg
#  2) sonst automatisch aus dem Quellcode bauen (FetchContent, braucht Git/Netz
#     nur beim ersten Configure)
# ---------------------------------------------------------------------------
set(RAYLIB_VERSION 5.5)
set(RAYLIB_TARGET "")

find_package(raylib ${RAYLIB_VERSION} QUIET)
if(raylib_FOUND)
    set(RAYLIB_TARGET raylib)
    message(STATUS "raylib: Systempaket gefunden (${raylib_VERSION})")
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(RAYLIB_PC QUIET raylib>=5.0)
    endif()

    if(RAYLIB_PC_FOUND)
        message(STATUS "raylib: pkg-config gefunden (${RAYLIB_PC_VERSION})")
        add_library(raylib_pc INTERFACE)
        target_include_directories(raylib_pc INTERFACE ${RAYLIB_PC_INCLUDE_DIRS})
        target_link_directories(raylib_pc INTERFACE ${RAYLIB_PC_LIBRARY_DIRS})
        target_link_libraries(raylib_pc INTERFACE ${RAYLIB_PC_LIBRARIES})
        set(RAYLIB_TARGET raylib_pc)
    else()
        message(STATUS "raylib: nicht installiert -> baue ${RAYLIB_VERSION} aus dem Quellcode")
        include(FetchContent)
        # CMake 4.x lehnt project()-Aufrufe mit cmake_minimum_required < 3.5 ab.
        # raylib 5.5 nutzt noch 3.0 - diese Policy-Umgehung ist der offizielle Weg.
        if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.0)
            set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)
        endif()
        set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(BUILD_GAMES    OFF CACHE BOOL "" FORCE)
        set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
        set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(
            raylib
            URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
            DOWNLOAD_EXTRACT_TIMESTAMP ON
        )
        FetchContent_MakeAvailable(raylib)

        # GLFW im mitgelieferten raylib-Quelltext patchen: ein defektes
        # DirectInput (Gamepads) darf den Fenster-/OpenGL-Start nicht verhindern.
        set(GLFW_SOURCE_DIR "${raylib_SOURCE_DIR}")
        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/patch_glfw_dinput.cmake)

        set(RAYLIB_TARGET raylib)
    endif()
endif()

# ---------------------------------------------------------------------------
#  Spiel
# ---------------------------------------------------------------------------
set(GAME_SOURCES
    src/main.cpp
    src/game.cpp
    src/level.cpp
    src/player.cpp
    src/monster.cpp
    src/audio.cpp
    src/postfx.cpp
    src/lighting.cpp
    src/textures.cpp
    src/ui.cpp
    src/meshbuilder.cpp
    src/settings.cpp
    src/utils.cpp
)

# ---------------------------------------------------------------------------
#  Shader in die EXE einbetten
#
#  Die GLSL-Dateien unter assets/shaders bleiben die editierbare Quelle; CMake
#  macht daraus einen Header mit String-Literalen. Dadurch braucht das fertige
#  Spiel zur Laufzeit KEINE externen Dateien - eine EXE, fertig.
# ---------------------------------------------------------------------------
set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders)
file(READ ${SHADER_DIR}/world.vs SHADER_WORLD_VS)
file(READ ${SHADER_DIR}/world.fs SHADER_WORLD_FS)
file(READ ${SHADER_DIR}/post.fs  SHADER_POST_FS)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/cmake/embedded_shaders.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/generated/embedded_shaders.h @ONLY)
# Shader-Aenderungen loesen automatisch einen neuen Configure-Lauf aus.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             ${SHADER_DIR}/world.vs ${SHADER_DIR}/world.fs ${SHADER_DIR}/post.fs)

add_executable(station7 ${GAME_SOURCES})
target_include_directories(station7 PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(station7 PRIVATE ${RAYLIB_TARGET})

# Versionsnummer im Menue anzeigen (siehe project(... VERSION ...))
target_compile_definitions(station7 PRIVATE STATION7_VERSION="${PROJECT_VERSION}")

if(MSVC)
    # Umlaute/UTF-8 in Quelltexten + keine Warnungen zu "unsicheren" CRT-Funktionen
    target_compile_options(station7 PRIVATE /utf-8 /W3 /wd4996)
    target_compile_definitions(station7 PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)

    # Statische CRT und Windows-Subsystem: eine EXE ohne zusaetzliche DLLs,
    # Doppelklick startet das Spiel ohne Konsolenfenster.
    set_property(TARGET station7 PROPERTY MSVC_RUNTIME_LIBRARY
                 "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_link_options(station7 PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
else()
    target_compile_options(station7 PRIVATE -Wall -Wextra -Wno-unused-parameter)

    if(WIN32)
        # MinGW: libstdc++, libgcc und winpthread statisch einbinden, damit die
        # EXE ohne mitgelieferte DLLs laeuft. -mwindows = GUI-Subsystem.
        target_link_options(station7 PRIVATE
            -static -static-libgcc -static-libstdc++
            -mwindows -Wl,-e,mainCRTStartup)
    endif()
endif()
