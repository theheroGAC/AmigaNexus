cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    if(DEFINED ENV{VITASDK})
        set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "VitaSDK toolchain")
    else()
        message(FATAL_ERROR "Please define VITASDK")
    endif()
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

project(amiganexus C CXX ASM)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "AmigaNexus")
set(VITA_TITLEID "AMGNXS001")
set(VITA_VERSION "01.04")

set(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/..")
get_filename_component(REPOSITORY "${ROOT_DIR}" ABSOLUTE)
set(EMU_DIR "${ROOT_DIR}/src")
set(LIBRETRO_DIR "${ROOT_DIR}/libretro")

set(CORE
    akiko ar aros.rom audio autoconf blitfunc blittable blitter blkdev blkdev_cdimage
    bsdsocket calc cd32_fmv cd32_fmv_genlock cdrom cdtv cfgfile cia crc32 custom
    def_icons devices disk diskutil dlopen drawing events expansion fdi2raw filesys
    flashrom fpp fsdb fsdb_unix fsusage gayle gfxboard gfxutil hardfile hrtmon.rom ide
    inputdevice isofs keybuf main memory native2amiga rommgr rtc savestate scsi scsiemul
    statusline traps uaelib uaeresource zfile zfile_archive
    newcpu newcpu_common readcpu cpudefs cpustbl
    cpuemu_0 cpuemu_4 cpuemu_11 cpuemu_40 cpuemu_44
    jit/compemu jit/compemu_fpp jit/compstbl jit/compemu_support
    caps/caps_win32 md-pandora/support
    od-pandora/cda_play od-pandora/charset od-pandora/fsdb_host
    od-pandora/hardfile_pandora od-pandora/keyboard
    od-pandora/pandora_input od-pandora/writelog od-pandora/pandora
    od-pandora/pandora_filesys od-pandora/retro_gfx od-pandora/pandora_mem
    od-pandora/pandora_gui od-pandora/picasso96
    sd-retro/sound_retro_new
)
list(TRANSFORM CORE PREPEND "${EMU_DIR}/")
list(TRANSFORM CORE APPEND ".cpp")

set(ARCHIVERS
    7z/7zAlloc.cpp 7z/7zBuf.cpp 7z/7zCrc.cpp 7z/7zCrcOpt.cpp 7z/7zDec.cpp
    7z/7zIn.cpp 7z/7zStream.cpp 7z/Bcj2.cpp 7z/Bra.cpp 7z/Bra86.cpp
    7z/BraIA64.c 7z/Delta.c 7z/Lzma2Dec.cpp 7z/LzmaDec.cpp 7z/Sha256.c
    7z/Xz.cpp 7z/XzCrc64.c 7z/XzDec.c dms/crc_csum.cpp dms/getbits.cpp
    dms/maketbl.cpp dms/pfile.cpp dms/tables.cpp dms/u_deep.cpp dms/u_heavy.cpp
    dms/u_init.cpp dms/u_medium.cpp dms/u_quick.cpp dms/u_rle.cpp lha/crcio.cpp
    lha/dhuf.cpp lha/header.cpp lha/huf.cpp lha/larc.cpp lha/lhamaketbl.cpp
    lha/lharc.cpp lha/shuf.cpp lha/slide.cpp lha/uae_lha.cpp lha/util.cpp
    lzx/unlzx.cpp mp2/kjmp2.cpp wrp/warp.cpp zip/unzip.cpp
)
list(TRANSFORM ARCHIVERS PREPEND "${EMU_DIR}/archivers/")

set(VITA_BACKEND_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/threads.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/uae_threads.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/jit_memory.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/blockfile.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/bsdsocket_vita.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/stubs.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/touchpad.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/machine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/library.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/whdload.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/lang.cpp"
)

set(CAPSIMG_DIR "${ROOT_DIR}/capsimg")
set(CAPSIMG_SOURCES
    "${CAPSIMG_DIR}/CAPSImg/CapsAPI.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsFDCEmulator.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsFile.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsFormatMFM.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsImage.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsImageStd.cpp"
    "${CAPSIMG_DIR}/CAPSImg/CapsLoader.cpp"
    "${CAPSIMG_DIR}/CAPSImg/DiskImage.cpp"
    "${CAPSIMG_DIR}/CAPSImg/DiskImageFactory.cpp"
    "${CAPSIMG_DIR}/CAPSImg/StreamCueImage.cpp"
    "${CAPSIMG_DIR}/CAPSImg/StreamImage.cpp"
    "${CAPSIMG_DIR}/Codec/CTRawCodec.cpp"
    "${CAPSIMG_DIR}/Codec/CTRawCodecDecompressor.cpp"
    "${CAPSIMG_DIR}/Codec/DiskEncoding.cpp"
    "${CAPSIMG_DIR}/Core/BaseFile.cpp"
    "${CAPSIMG_DIR}/Core/BitBuffer.cpp"
    "${CAPSIMG_DIR}/Core/CRC.cpp"
    "${CAPSIMG_DIR}/Core/DiskFile.cpp"
    "${CAPSIMG_DIR}/Core/MemoryFile.cpp"
)

add_library(capsimage_static STATIC ${CAPSIMG_SOURCES})
target_include_directories(capsimage_static PRIVATE
    "${CAPSIMG_DIR}/CAPSImg"
    "${CAPSIMG_DIR}/Codec"
    "${CAPSIMG_DIR}/Core"
    "${CAPSIMG_DIR}/Device"
    "${CAPSIMG_DIR}/LibIPF"
    "${CAPSIMG_DIR}/Compatibility/Posix"
    "${CAPSIMG_DIR}/Compatibility/GCC4x"
)
target_compile_definitions(capsimage_static PRIVATE
    _GNU_SOURCE _LARGEFILE_SOURCE _LARGEFILE64_SOURCE
)
target_compile_options(capsimage_static PRIVATE
    -O2 -marm -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -w
)
set_target_properties(capsimage_static PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS ON
)

set(NEXUS_UI_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_platform.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_lang.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_library.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_whdload.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_ftp.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_caps.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_vkbd.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_bubble.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_ui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/nexus_main.cpp"
)

set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/nexus_caps.cpp" PROPERTIES
    INCLUDE_DIRECTORIES "${CAPSIMG_DIR}/LibIPF;${CAPSIMG_DIR}/Core"
)

add_executable(${PROJECT_NAME}
    ${CORE}
    ${ARCHIVERS}
    "${EMU_DIR}/od-pandora/neon_helper.s"
    "${LIBRETRO_DIR}/core/libretro-core.cpp"
    "${LIBRETRO_DIR}/core/core-mapper.cpp"
    "${LIBRETRO_DIR}/core/graph.cpp"
    "${LIBRETRO_DIR}/core/vkbd.cpp"
    ${VITA_BACKEND_SOURCES}
    ${NEXUS_UI_SOURCES}
)

target_include_directories(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/compat"
    "${CMAKE_CURRENT_SOURCE_DIR}/vita"
    "${EMU_DIR}"
    "${EMU_DIR}/od-pandora"
    "${EMU_DIR}/include"
    "${EMU_DIR}/archivers"
    "${LIBRETRO_DIR}/include"
    "${LIBRETRO_DIR}/core"
    "${LIBRETRO_DIR}/libco"
    "${LIBRETRO_DIR}"
    "${ROOT_DIR}"
    "${ROOT_DIR}/deps"
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    _GNU_SOURCE __LIBRETRO__ CPU_arm PANDORA ARMV6T2 ARMV6_ASSEMBLY USE_ARMNEON PICASSO96
    WITH_INGAME_WARNING WITH_LOGGING
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -O2 -marm -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -w
    -ffile-prefix-map=${ROOT_DIR}/= -ffile-prefix-map=${REPOSITORY}/=
    $<$<COMPILE_LANGUAGE:C,CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/compat/vita_prefix.h>
    $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>
)

set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 11 CXX_EXTENSIONS ON)

target_link_libraries(${PROJECT_NAME}
    capsimage_static
    vita2d
    ftpvita
    archive
    curl
    ssl
    crypto
    vorbisfile
    vorbis
    ogg
    freetype
    png
    jpeg
    bz2
    z
    pthread
    m
    SceDisplay_stub
    SceGxm_stub
    SceSysmodule_stub
    SceCtrl_stub
    SceTouch_stub
    ScePgf_stub
    ScePvf_stub
    SceCommonDialog_stub
    SceAppMgr_stub
    SceAppUtil_stub
    ScePromoterUtil_stub
    ScePower_stub
    SceAudio_stub
    SceNet_stub
    SceNetCtl_stub
    SceRtc_stub
    SceIme_stub
)

execute_process(COMMAND ${CMAKE_LINKER} --verbose OUTPUT_VARIABLE LD_SCRIPT ERROR_QUIET)
string(REGEX REPLACE ".*\n====+\n(.*)\n====+.*" "\\1" LD_SCRIPT "${LD_SCRIPT}")
string(REPLACE ". = DATA_SEGMENT_ALIGN" ". += 0x4000; . = DATA_SEGMENT_ALIGN" LD_GAP "${LD_SCRIPT}")
if(LD_GAP STREQUAL LD_SCRIPT)
    string(REPLACE ". = ALIGN(0x10000);" ". += 0x4000; . = ALIGN(0x10000);" LD_GAP "${LD_SCRIPT}")
endif()
if(NOT LD_GAP STREQUAL LD_SCRIPT)
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/uae4arm.ld" "${LD_GAP}")
    target_link_libraries(${PROJECT_NAME} -Wl,-T,${CMAKE_CURRENT_BINARY_DIR}/uae4arm.ld)
endif()

set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d PARENTAL_LEVEL=1 -d ATTRIBUTE2=12")

vita_create_self(amiganexus.self ${PROJECT_NAME} UNSAFE)
vita_create_vpk(AmigaNexus.vpk ${VITA_TITLEID} amiganexus.self
    VERSION ${VITA_VERSION}
    NAME ${VITA_APP_NAME}
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png" sce_sys/icon0.png
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/bg.png" sce_sys/livearea/contents/bg.png
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/startup.png" sce_sys/livearea/contents/startup.png
    FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/template.xml" sce_sys/livearea/contents/template.xml
    FILE "${ROOT_DIR}/data/sounds/floppy_drive.ogg" data/sounds/floppy_drive.ogg
    FILE "${ROOT_DIR}/data/FreeSans.ttf" data/FreeSans.ttf
    FILE "${ROOT_DIR}/data/fonts/NimbusSans-Bold.otf" data/fonts/NimbusSans-Bold.otf
    FILE "${ROOT_DIR}/data/fonts/DejaVuSans.ttf" data/fonts/DejaVuSans.ttf
    FILE "${ROOT_DIR}/data/fonts/DejaVuSansMono.ttf" data/fonts/DejaVuSansMono.ttf
    FILE "${ROOT_DIR}/data/fonts/DejaVuSerif.ttf" data/fonts/DejaVuSerif.ttf
)

add_custom_command(TARGET AmigaNexus.vpk-vpk POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/AmigaNexus.vpk"
        "${ROOT_DIR}/AmigaNexus.vpk"
)
