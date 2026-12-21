cmake_minimum_required(VERSION 3.20)
project(PortalOS VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PORTAL_TARGET_TG5050 "Build for Trimui Smart Pro S (TG5050 / DRM-KMS)" OFF)
option(PORTAL_TARGET_TG5040 "Build for Trimui Smart Pro (TG5040 / Allwinner A133P)" OFF)
option(PORTAL_TARGET_TG3040 "Build for Trimui Brick (TG3040 / Allwinner A133P)" OFF)
option(PORTAL_TARGET_RG40XXV "Build for Anbernic RG40XXV (Allwinner H700 / Mali-G31 MP2 / 640x480)" OFF)

add_library(portal_core STATIC
  src/apps/apps.cpp
  src/core/config.cpp
  src/core/hardware.cpp
  src/core/i18n.cpp
  src/core/json.cpp
  src/core/network.cpp
  src/core/sha256.cpp
  src/media/psp_scanner.cpp
  src/media/retro_scanner.cpp
  src/media/media_scanner.cpp
  src/ui/theme_store.cpp
)

find_package(ZLIB REQUIRED)
target_include_directories(portal_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(portal_core PUBLIC ZLIB::ZLIB)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
  target_link_libraries(portal_core PUBLIC stdc++fs)
endif()
if(PORTAL_TARGET_TG5050)
  target_compile_definitions(portal_core PUBLIC PORTAL_TARGET_TG5050=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_TG5040)
  target_compile_definitions(portal_core PUBLIC PORTAL_TARGET_TG5040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_TG3040)
  target_compile_definitions(portal_core PUBLIC PORTAL_TARGET_TG3040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_RG40XXV)
  target_compile_definitions(portal_core PUBLIC PORTAL_TARGET_RG40XXV=1 PORTAL_TARGET_H700=1 PORTAL_TARGET_4X3=1)
endif()
target_compile_options(portal_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(portal-core-tests
  tests/test_core.cpp
)
target_compile_definitions(portal-core-tests PRIVATE
  SOURCE_DIR_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets"
  SOURCE_DIR_TARGET="${CMAKE_CURRENT_SOURCE_DIR}/target/tg5050"
)
target_compile_options(portal-core-tests PRIVATE -UNDEBUG)
target_link_libraries(portal-core-tests PRIVATE portal_core)

find_package(Threads REQUIRED)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(SDL2 QUIET sdl2)
  pkg_check_modules(SDL2_TTF QUIET SDL2_ttf)
  pkg_check_modules(SDL2_IMAGE QUIET SDL2_image)
  pkg_check_modules(SDL2_MIXER QUIET SDL2_mixer)
  pkg_check_modules(GLESV2 QUIET glesv2)
endif()

# Fallback for cross-compile sysroots (e.g. TG5040) that ship libSDL2_ttf/image without .pc files
if(SDL2_FOUND AND NOT SDL2_TTF_FOUND)
  find_library(SDL2_TTF_LIB NAMES SDL2_ttf)
  if(SDL2_TTF_LIB)
    set(SDL2_TTF_FOUND TRUE)
    set(SDL2_TTF_LIBRARIES ${SDL2_TTF_LIB})
    set(SDL2_TTF_INCLUDE_DIRS ${SDL2_INCLUDE_DIRS})
  endif()
endif()
if(SDL2_FOUND AND NOT SDL2_IMAGE_FOUND)
  find_library(SDL2_IMAGE_LIB NAMES SDL2_image)
  if(SDL2_IMAGE_LIB)
    set(SDL2_IMAGE_FOUND TRUE)
    set(SDL2_IMAGE_LIBRARIES ${SDL2_IMAGE_LIB})
    set(SDL2_IMAGE_INCLUDE_DIRS ${SDL2_INCLUDE_DIRS})
  endif()
endif()

if(SDL2_FOUND AND SDL2_TTF_FOUND AND GLESV2_FOUND)
  add_executable(portal-xmb
    src/main.cpp
    src/core/input.cpp
    src/media/mp3_player.cpp
    src/ui/renderer.cpp
    src/ui/vsh_menu.cpp
    src/ui/xmb.cpp
    src/ui/xmb_apps.cpp
    src/ui/xmb_update.cpp
    src/ui/xmb_brick.cpp
    src/ui/xmb_brick_media.cpp
    src/ui/brick_theme.cpp
  )

  target_include_directories(portal-xmb PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SDL2_INCLUDE_DIRS}
    ${SDL2_TTF_INCLUDE_DIRS}
    ${GLESV2_INCLUDE_DIRS}
  )

  target_link_libraries(portal-xmb PRIVATE
    portal_core
    Threads::Threads
    ${SDL2_LIBRARIES}
    ${SDL2_TTF_LIBRARIES}
    ${GLESV2_LIBRARIES}
  )

  if(SDL2_IMAGE_FOUND)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_HAS_SDL_IMAGE=1)
    target_include_directories(portal-xmb PRIVATE ${SDL2_IMAGE_INCLUDE_DIRS})
    target_link_libraries(portal-xmb PRIVATE ${SDL2_IMAGE_LIBRARIES})
  endif()

  if(SDL2_MIXER_FOUND)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_HAS_SDL_MIXER=1)
    target_include_directories(portal-xmb PRIVATE ${SDL2_MIXER_INCLUDE_DIRS})
    target_link_libraries(portal-xmb PRIVATE ${SDL2_MIXER_LIBRARIES})
  endif()

  if(PORTAL_TARGET_TG5050)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_TARGET_TG5050=1 PORTAL_TARGET_TRIMUI=1)
  elseif(PORTAL_TARGET_TG5040)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_TARGET_TG5040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
  elseif(PORTAL_TARGET_TG3040)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_TARGET_TG3040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
  elseif(PORTAL_TARGET_RG40XXV)
    target_compile_definitions(portal-xmb PRIVATE PORTAL_TARGET_RG40XXV=1 PORTAL_TARGET_H700=1 PORTAL_TARGET_4X3=1)
  endif()

  target_compile_options(portal-xmb PRIVATE -Wall -Wextra -Wpedantic)
  message(STATUS "PortalOS: building portal-xmb GUI + portal-core-tests")
else()
  message(STATUS "PortalOS: SDL2/SDL2_ttf/GLESv2 dev packages not found — building portal-core-tests only")
endif()

add_executable(portal-powerd src/tools/powerd.cpp)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.0)
  target_link_libraries(portal-powerd PRIVATE stdc++fs)
endif()
if(PORTAL_TARGET_TG5050)
  target_compile_definitions(portal-powerd PRIVATE PORTAL_TARGET_TG5050=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_TG5040)
  target_compile_definitions(portal-powerd PRIVATE PORTAL_TARGET_TG5040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_TG3040)
  target_compile_definitions(portal-powerd PRIVATE PORTAL_TARGET_TG3040=1 PORTAL_TARGET_A133P=1 PORTAL_TARGET_TRIMUI=1)
elseif(PORTAL_TARGET_RG40XXV)
  target_compile_definitions(portal-powerd PRIVATE PORTAL_TARGET_RG40XXV=1 PORTAL_TARGET_H700=1 PORTAL_TARGET_4X3=1)
endif()
target_compile_options(portal-powerd PRIVATE -Wall -Wextra -Wpedantic)
