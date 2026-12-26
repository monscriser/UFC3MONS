cmake_minimum_required(VERSION 3.24)
project(UFC3MONS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

option(UFC3MONS_BUILD_FRONTDOOR "Build the UFC3 / UFC3.exe frontdoor launcher" ON)
option(UFC3MONS_BUILD_RENDERER "Build NativeXRenderer (requires REXSDK_DIR and DiligentCore)" OFF)
option(UFC3MONS_BUILD_GAME "Build game executable from player-generated ReXGlue sources (requires REXSDK_DIR and UFC3_GENERATED_DIR)" OFF)

set(REXSDK_DIR "" CACHE PATH "Path to the ReXGlue SDK source tree (required for renderer and game builds)")
set(UFC3_GENERATED_DIR "" CACHE PATH "Path to the player's ReXGlue-generated PPC C++ directory (never committed to git)")
set(UFC3_OFFLINE_PATCH_TOML "" CACHE FILEPATH "Optional Xenia-format .patch.toml used to generate ufc_offline_memory.h")

include(FetchContent)

# ---------------------------------------------------------------------------------------------------
# Frontdoor launcher (UFC3 / UFC3.exe) — builds directly from this repository with no game files.
# ---------------------------------------------------------------------------------------------------
if(UFC3MONS_BUILD_FRONTDOOR)
  set(UFC3_TOML_INCLUDE_DIR "" CACHE PATH "Optional local include directory containing toml++/toml.hpp")
  if(NOT UFC3_TOML_INCLUDE_DIR)
    if(REXSDK_DIR AND EXISTS "${REXSDK_DIR}/thirdparty/tomlplusplus/include/toml++/toml.hpp")
      set(UFC3_TOML_INCLUDE_DIR "${REXSDK_DIR}/thirdparty/tomlplusplus/include")
    else()
      FetchContent_Declare(
        tomlplusplus
        GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
        GIT_TAG v3.4.0
        GIT_SHALLOW TRUE
      )
      FetchContent_MakeAvailable(tomlplusplus)
      set(UFC3_TOML_INCLUDE_DIR "${tomlplusplus_SOURCE_DIR}/include")
    endif()
  endif()

  set(UFC3_IMGUI_INCLUDE_DIR "" CACHE PATH "Optional local include directory containing imstb_truetype.h")
  if(NOT UFC3_IMGUI_INCLUDE_DIR)
    if(REXSDK_DIR AND EXISTS "${REXSDK_DIR}/thirdparty/imgui/imstb_truetype.h")
      set(UFC3_IMGUI_INCLUDE_DIR "${REXSDK_DIR}/thirdparty/imgui")
    else()
      FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.91.8
        GIT_SHALLOW TRUE
      )
      FetchContent_MakeAvailable(imgui)
      set(UFC3_IMGUI_INCLUDE_DIR "${imgui_SOURCE_DIR}")
    endif()
  endif()

  set(FRONTDOOR_SOURCES app/common/launcher_entry.cpp)
  if(WIN32)
    list(APPEND FRONTDOOR_SOURCES app/common/ufc3_windows.rc)
  endif()

  add_executable(UFC3 ${FRONTDOOR_SOURCES})
  target_compile_definitions(UFC3 PRIVATE UFC_FRONTDOOR=1)
  target_include_directories(UFC3 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/app/common")
  target_include_directories(UFC3 SYSTEM PRIVATE "${UFC3_TOML_INCLUDE_DIR}" "${UFC3_IMGUI_INCLUDE_DIR}")

  if(WIN32)
    target_compile_definitions(UFC3 PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    if(MINGW)
      target_compile_options(UFC3 PRIVATE -municode)
      target_link_options(UFC3 PRIVATE -municode -mwindows -static)
    elseif(MSVC)
      set_target_properties(UFC3 PROPERTIES WIN32_EXECUTABLE TRUE)
      target_link_options(UFC3 PRIVATE /ENTRY:wWinMainCRTStartup)
    endif()
    target_link_libraries(UFC3 PRIVATE user32 shell32 gdi32 bcrypt pdh psapi)
  else()
    find_package(Threads REQUIRED)
    target_link_libraries(UFC3 PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
  endif()
endif()

# ---------------------------------------------------------------------------------------------------
# NativeXRenderer GPU plugin (optional: requires REXSDK_DIR + DiligentCore)
# ---------------------------------------------------------------------------------------------------
if(UFC3MONS_BUILD_RENDERER)
  if(NOT REXSDK_DIR)
    message(FATAL_ERROR "UFC3MONS_BUILD_RENDERER=ON requires -DREXSDK_DIR=<path to ReXGlue SDK>")
  endif()
  add_subdirectory(renderer/nxr-ufc3)
endif()

# ---------------------------------------------------------------------------------------------------
# Game executable (optional: requires REXSDK_DIR + player's UFC3_GENERATED_DIR)
# ---------------------------------------------------------------------------------------------------
if(UFC3MONS_BUILD_GAME)
  if(NOT REXSDK_DIR OR NOT UFC3_GENERATED_DIR)
    message(FATAL_ERROR "UFC3MONS_BUILD_GAME=ON requires -DREXSDK_DIR=<path> and -DUFC3_GENERATED_DIR=<path>")
  endif()

  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(GENERATED_OFFLINE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/ufc_offline_memory.h")
  if(UFC3_OFFLINE_PATCH_TOML)
    set(_offline_args --patch-toml "${UFC3_OFFLINE_PATCH_TOML}")
  else()
    set(_offline_args --empty)
  endif()
  add_custom_command(
    OUTPUT "${GENERATED_OFFLINE_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_offline_memory.py"
            ${_offline_args} --output "${GENERATED_OFFLINE_HEADER}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_offline_memory.py"
    COMMENT "Generating ufc_offline_memory.h"
  )

  file(GLOB UFC3_PPC_SOURCES CONFIGURE_DEPENDS "${UFC3_GENERATED_DIR}/*.cpp")
  set(UFC3_APP_SOURCES
    app/common/main.cpp
    app/common/ufc_launcher_ui.cpp
    app/common/fps_overlay.cpp
    app/common/ufc_caf_diagnostics.cpp
    app/common/ufc_caf_fast_build.cpp
    app/common/ufc_caf_thumb.cpp
    app/common/ufc_career_hud.cpp
    app/common/ufc_crash_report.cpp
    app/common/ufc_cutscene_60.cpp
    app/common/ufc_language.cpp
    app/common/ufc_mods_mount.cpp
    app/common/ufc_native_hooks.cpp
    app/common/ufc_quit_panel.cpp
    app/common/ufc_reborn_caf_page.cpp
    app/common/ufc_reborn_plate.cpp
    app/common/ufc_shirt_fit.cpp
    app/common/ufc_shm_unlink.cpp
    app/common/ufc_test_input.cpp
    "${GENERATED_OFFLINE_HEADER}"
  )
  if(WIN32)
    list(APPEND UFC3_APP_SOURCES app/common/ufc3_windows.rc)
  endif()

  add_executable(ufc3 ${UFC3_APP_SOURCES} ${UFC3_PPC_SOURCES})
  target_include_directories(ufc3 PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/common"
    "${UFC3_GENERATED_DIR}"
  )
  target_link_libraries(ufc3 PRIVATE rex::runtime)
endif()
