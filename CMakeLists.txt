cmake_minimum_required(VERSION 3.5)
project(SandboxShooterV2 C)

set(VITA_APP_NAME "Sandbox Shooter v2.20")
set(VITA_TITLEID  "SAND00004")
set(VITA_VERSION  "02.20")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -std=gnu11 -ffast-math")

add_executable(${PROJECT_NAME} src/main.c)

target_link_libraries(${PROJECT_NAME}
    vita2d
    SceDisplay_stub
    SceGxm_stub
    SceSysmem_stub
    SceCtrl_stub
    SceAudio_stub
    ScePgf_stub
    ScePvf_stub
    SceCommonDialog_stub
    SceAppMgr_stub
    SceKernelThreadMgr_stub
    SceProcessmgr_stub
    m
)

include("$ENV{VITASDK}/share/vita.cmake")
vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME})
vita_create_vpk(${PROJECT_NAME}.vpk ${VITA_TITLEID} ${PROJECT_NAME}.self
    VERSION ${VITA_VERSION}
    NAME ${VITA_APP_NAME}
)
