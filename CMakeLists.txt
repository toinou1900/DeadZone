cmake_minimum_required(VERSION 3.24)
project(DeadZoneEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# ---------------------------------------------------------------- SDL3
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG        release-3.4.20
    GIT_SHALLOW    TRUE)

# ---------------------------------------------------------------- bgfx
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BGFX_BUILD_TOOLS    ON  CACHE BOOL "" FORCE) # shaderc, texturec... (utile pour les shaders)
set(BGFX_CUSTOM_TARGETS OFF CACHE BOOL "" FORCE)
# NB : on nomme ce package "bgfx_cmake" (et surtout pas "bgfx") : bgfx.cmake telecharge
# lui-meme bgfx/bx/bimg sous ces noms, et un conflit de nom casse la configuration.
FetchContent_Declare(bgfx_cmake
    GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake.git
    GIT_TAG        v1.168.9624-612
    GIT_SHALLOW    TRUE)

# --------------------------------------------------------------- Assimp
# Import de modeles 3D. On ne compile que les formats utiles (build plus rapide).
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF CACHE BOOL "" FORCE)
foreach(fmt FBX OBJ STL GLTF PLY COLLADA 3DS)
    set(ASSIMP_BUILD_${fmt}_IMPORTER ON CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(assimp
    GIT_REPOSITORY https://github.com/assimp/assimp.git
    GIT_TAG        v6.0.5
    GIT_SHALLOW    TRUE)

# ----------------------------------------------------------------- EnTT
# ECS (entites / composants / systemes), bibliotheque d'en-tetes.
FetchContent_Declare(EnTT
    GIT_REPOSITORY https://github.com/skypjack/entt.git
    GIT_TAG        v3.16.0
    GIT_SHALLOW    TRUE)

# On masque les avertissements du code des bibliotheques tierces (GCC/Clang recents en generent beaucoup,
# sans danger : ce n'est pas notre code). Nos propres fichiers gardent -Wall -Wextra / /W4 (voir plus bas).
set(DZ_SAVED_C_FLAGS   "${CMAKE_C_FLAGS}")
set(DZ_SAVED_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
if(NOT MSVC)
    set(CMAKE_C_FLAGS   "${CMAKE_C_FLAGS} -w")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -w")
endif()

# ------------------------------------------------------------------ stb
# stb_image : decodage des textures (PNG, JPG, TGA, BMP...), un seul fichier d'en-tete.
# Version figee sur un commit (le depot n'a pas de tags), donc pas de clone superficiel (GIT_SHALLOW).
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG        f88444a1fc5620a30c709a83e5e288bea8470d13)

# ---------------------------------------------------------------- Jolt
# Moteur physique. On ne construit que la bibliotheque (pas les exemples, tests, viewer).
set(TARGET_UNIT_TESTS       OFF CACHE BOOL "" FORCE)
set(TARGET_HELLO_WORLD      OFF CACHE BOOL "" FORCE)
set(TARGET_PERFORMANCE_TEST OFF CACHE BOOL "" FORCE)
set(TARGET_SAMPLES          OFF CACHE BOOL "" FORCE)
set(TARGET_VIEWER           OFF CACHE BOOL "" FORCE)
set(INTERPROCEDURAL_OPTIMIZATION OFF CACHE BOOL "" FORCE) # compilation beaucoup plus rapide
set(ENABLE_ALL_WARNINGS OFF CACHE BOOL "" FORCE)           # par defaut Jolt traite les avertissements comme des erreurs
set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(FLOATING_POINT_EXCEPTIONS_ENABLED OFF CACHE BOOL "" FORCE) # sinon un calcul flottant douteux peut faire planter le programme
# Windows : utiliser la meme bibliotheque C++ (DLL) que le reste du projet. Par defaut Jolt prend la version statique,
# ce qui provoque des erreurs a l'edition de liens.
set(USE_STATIC_MSVC_RUNTIME_LIBRARY OFF CACHE BOOL "" FORCE)
# Instructions CPU : on reste sur le minimum largement repandu (SSE 4.2) pour que le programme tourne sur tous les PC.
foreach(opt USE_AVX USE_AVX2 USE_AVX512 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD)
    set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(JoltPhysics
    GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
    GIT_TAG        v5.5.0
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  Build) # le CMakeLists.txt de Jolt est dans le sous-dossier Build

# ------------------------------------------------------------ miniaudio
# Audio (sons 3D) : un seul fichier d'en-tete. Il a un CMakeLists.txt, mais on n'en a pas besoin :
# SOURCE_SUBDIR pointe vers un dossier inexistant pour que CMake se contente de telecharger les sources.
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        0.11.25
    GIT_SHALLOW    TRUE
    SOURCE_SUBDIR  _no_cmake)

FetchContent_MakeAvailable(SDL3 bgfx_cmake assimp EnTT stb JoltPhysics miniaudio)

set(CMAKE_C_FLAGS   "${DZ_SAVED_C_FLAGS}")
set(CMAKE_CXX_FLAGS "${DZ_SAVED_CXX_FLAGS}")

# -------------------------------------------------------------- Shaders
# Les shaders (dossier shaders/) sont compiles par shaderc a chaque build, puis integres
# au code sous forme de headers (plus aucun fichier a distribuer a cote de l'exe).
include(${bgfx_cmake_SOURCE_DIR}/cmake/bgfxToolUtils.cmake)
FetchContent_GetProperties(bgfx) # -> bgfx_SOURCE_DIR (pour bgfx_shader.sh)

set(DZ_SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(DZ_SHADER_OUT ${CMAKE_CURRENT_BINARY_DIR}/generated/shaders)

# Profils : spirv = Vulkan, 430 = OpenGL, s_5_0 = Direct3D 11 (Windows uniquement)
set(DZ_SHADER_PROFILES spirv 430)
if(WIN32)
    list(APPEND DZ_SHADER_PROFILES s_5_0)
endif()

bgfx_compile_shaders(
    TYPE VERTEX
    SHADERS ${DZ_SHADER_DIR}/vs_cube.sc ${DZ_SHADER_DIR}/vs_mesh.sc
    VARYING_DEF ${DZ_SHADER_DIR}/varying.def.sc
    OUTPUT_DIR ${DZ_SHADER_OUT}
    OUT_FILES_VAR DZ_VS_FILES
    INCLUDE_DIRS ${bgfx_SOURCE_DIR}/src
    PROFILES ${DZ_SHADER_PROFILES}
    AS_HEADERS)
bgfx_compile_shaders(
    TYPE FRAGMENT
    SHADERS ${DZ_SHADER_DIR}/fs_cube.sc ${DZ_SHADER_DIR}/fs_mesh.sc
    VARYING_DEF ${DZ_SHADER_DIR}/varying.def.sc
    OUTPUT_DIR ${DZ_SHADER_OUT}
    OUT_FILES_VAR DZ_FS_FILES
    INCLUDE_DIRS ${bgfx_SOURCE_DIR}/src
    PROFILES ${DZ_SHADER_PROFILES}
    AS_HEADERS)

# -------------------------------------------------------------- Moteur
add_executable(DeadZone
    src/main.cpp
    src/engine.cpp
    src/window.cpp
    src/renderer.cpp
    src/camera.cpp
    src/model.cpp
    src/scene.cpp
    src/physics.cpp
    src/audio.cpp
    src/ai.cpp
    src/enemy_types.cpp
    src/texture.cpp
    ${DZ_VS_FILES} ${DZ_FS_FILES})
target_include_directories(DeadZone PRIVATE ${DZ_SHADER_OUT} ${stb_SOURCE_DIR} ${miniaudio_SOURCE_DIR})
find_package(Threads REQUIRED) # miniaudio (Linux : threads et chargement dynamique des pilotes audio)
target_link_libraries(DeadZone PRIVATE SDL3::SDL3 assimp::assimp EnTT::EnTT Jolt bgfx bx bimg bimg_decode
                      Threads::Threads ${CMAKE_DL_LIBS})

if(WIN32 AND MSVC)
    target_compile_options(DeadZone PRIVATE /W4 /utf-8)
else()
    target_compile_options(DeadZone PRIVATE -Wall -Wextra)
endif()
