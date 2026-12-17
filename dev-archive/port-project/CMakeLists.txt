# condemned2recomp - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(condemned2recomp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Sources
set(CONDEMNED2RECOMP_SOURCES
    src/main.cpp
    src/vr_camera_probe.cpp
    src/vr_screenfx_music.cpp
    src/vr_eye_sync.cpp
    src/vr_head_pose.cpp
    src/vr_xr_pad.cpp
    src/vr_menu_quit.cpp
    src/vr_hand_ik.cpp
    src/vr_hud.cpp
    src/vr_evp_link.cpp
    src/vr_wheel.cpp
    src/vr_wheel_logic.cpp
    src/vr_wheel_draw.cpp
    src/bridge/bridge.c
)

if(WIN32)
    add_executable(condemned2recomp WIN32 ${CONDEMNED2RECOMP_SOURCES})
else()
    add_executable(condemned2recomp ${CONDEMNED2RECOMP_SOURCES})
endif()

rexglue_setup_target(condemned2recomp)
