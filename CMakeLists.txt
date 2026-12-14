cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  elseif(EXISTS "/opt/vitasdk/share/vita.toolchain.cmake")
    set(CMAKE_TOOLCHAIN_FILE "/opt/vitasdk/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK environment variable to point to your SDK path.")
  endif()
endif()

project(vita_hello C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Vita Hello World")
set(VITA_TITLEID  "VTHL00001")
set(VITA_VERSION  "01.00")

add_executable(${PROJECT_NAME}
  src/main.c
)

target_link_libraries(${PROJECT_NAME}
  vita2d
  SceDisplay_stub
  SceGxm_stub
  SceSysmodule_stub
  SceCtrl_stub
  ScePgf_stub
  SceCommonDialog_stub
  SceAppMgr_stub
  freetype
  png
  jpeg
  z
  m
)

vita_create_self(eboot.bin ${PROJECT_NAME})
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
)

# Build and launch straight into a Vita3K SDL window (no GUI installer dialog)
set(VITA3K_APP_DIR "$ENV{HOME}/.local/share/Vita3K/Vita3K/ux0/app/${VITA_TITLEID}")
add_custom_target(run
  COMMAND ${CMAKE_COMMAND} -E make_directory "${VITA3K_APP_DIR}"
  COMMAND unzip -oq "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.vpk" -d "${VITA3K_APP_DIR}"
  COMMAND vita3k --frontend sdl -r "${VITA_TITLEID}"
  DEPENDS ${PROJECT_NAME}.vpk-vpk
  USES_TERMINAL
  COMMENT "Staging and launching ${VITA_TITLEID} in Vita3K"
)

# Push eboot.bin (or auto-promote on first install) and relaunch on a real Vita running vitacompanion
add_custom_target(deploy
  COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/deploy.sh" "${CMAKE_CURRENT_BINARY_DIR}/eboot.bin" "${VITA_TITLEID}" "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.vpk"
  DEPENDS ${PROJECT_NAME}.vpk-vpk
  USES_TERMINAL
  COMMENT "Deploying ${VITA_TITLEID} to real PS Vita"
)
