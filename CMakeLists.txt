cmake_minimum_required(VERSION 3.10)
set(CMAKE_VERBOSE_MAKEFILE OFF)

set(VERSION_MAJOR 1)
set(VERSION_MINOR 00)
option(BUILD_CDROM_TESTS "Build CD-ROM backend tests" OFF)
option(BUILD_DISPLAY_TESTS "Build automatic display geometry tests" OFF)
option(BUILD_HDF_TESTS "Build HDF backend tests" OFF)
option(BUILD_LIBRARY_TESTS "Build game library index tests" OFF)

set(BUILD_PSP2 ON)
if (NOT DEFINED ENV{VITASDK})
    set(ENV{VITASDK} "C:/msys64/usr/local/vitasdk")
endif()
if (NOT DEFINED VITASDK)
    set(VITASDK "C:/msys64/usr/local/vitasdk")
endif()

if(BUILD_PSP2)
if (NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "C:/msys64/usr/local/vitasdk/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
endif ()
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(BUILD_DEBUG true CACHE BOOL "Build with psp2shell support")
endif()
endif(BUILD_PSP2)

string(TIMESTAMP BUILD_DATE "%Y.%m.%d")

project(amiganexus)

if(BUILD_PSP2)
  enable_language(ASM)

  include("${VITASDK}/share/vita.cmake" REQUIRED)
endif(BUILD_PSP2)

set(TITLEID "AMGNXS001")

set(SRC_FILES
        src/psp2/psp2_input.c
        src/vkbd/vkbd.cpp
        src/audio.cpp
        src/autoconf.cpp
        src/blitfunc.cpp
        src/blittable.cpp
        src/blitter.cpp
        src/cfgfile.cpp
        src/cia.cpp
        src/savedisk.cpp
        src/savestate.cpp
        src/custom.cpp
        src/disk.cpp
        src/dms.cpp
        src/drawing.cpp
        src/ersatz.cpp
        src/expansion.cpp
        src/filesys.cpp
        src/fsdb.cpp
        src/fsdb_unix.cpp
        src/fsusage.cpp
        src/gfxutil.cpp
        src/hardfile.cpp
        src/rdb.cpp
        src/keybuf.cpp
        src/main.cpp
        src/memory.cpp
        src/missing.cpp
        src/native2amiga.cpp
        src/gui.cpp
        src/od-joy.cpp
        src/scsi-none.cpp
        src/sdlgfx.cpp
        src/writelog.cpp
        src/unzip.c
        src/ioapi.c
        src/zfile.cpp
        src/menu/fade.cpp
        src/gp2x/gp2x.cpp
        src/gp2x/inputmode.cpp
        src/gp2x/menu/menu_helper.cpp
        src/gp2x/menu/menu_config.cpp
        src/gp2x/menu/menu.cpp
        src/gp2x/menu/menu_fileinfo.cpp
        src/gp2x/menu/menu_load.cpp
        src/gp2x/menu/menu_main.cpp
        src/gp2x/menu/menu_savestates.cpp
        src/gp2x/menu/menu_misc.cpp
        src/gp2x/menu/menu_controls.cpp
        src/gp2x/menu/menu_display.cpp
        src/gp2x/menu/menu_memory_disk.cpp
        src/sound_sdl_new.cpp
        src/disk_sound.cpp
        src/midi_synth.cpp
        src/cdrom.cpp
        src/osd.cpp
        src/akiko.cpp
        src/capsimg/CAPSImg/CapsAPI.cpp
        src/capsimg/CAPSImg/CapsFDCEmulator.cpp
        src/capsimg/CAPSImg/CapsFile.cpp
        src/capsimg/CAPSImg/CapsFormatMFM.cpp
        src/capsimg/CAPSImg/CapsImage.cpp
        src/capsimg/CAPSImg/CapsImageStd.cpp
        src/capsimg/CAPSImg/CapsLoader.cpp
        src/capsimg/CAPSImg/DiskImage.cpp
        src/capsimg/CAPSImg/DiskImageFactory.cpp
        src/capsimg/CAPSImg/StreamCueImage.cpp
        src/capsimg/CAPSImg/StreamImage.cpp
        src/capsimg/Codec/CTRawCodec.cpp
        src/capsimg/Codec/CTRawCodecDecompressor.cpp
        src/capsimg/Codec/DiskEncoding.cpp
        src/capsimg/Core/BaseFile.cpp
        src/capsimg/Core/BitBuffer.cpp
        src/capsimg/Core/CRC.cpp
        src/capsimg/Core/DiskFile.cpp
        src/capsimg/Core/MemoryFile.cpp
        src/m68k/fame/famec.cpp
        src/m68k/fame/m68k_intrf.cpp
        src/m68k/m68k_cmn_intrf.cpp
)

include_directories(
        ../common/include
        include
        src
        src/psp2
        src/switch
        src/gp2x
        src/menu
        src/include
        src/gp2x/menu
        src/vkbd
        src/capsimg/CAPSImg
        src/capsimg/Codec
        src/capsimg/Core
        src/capsimg/Device
        src/capsimg/LibIPF
        src/libchdr/include
)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
set(INSTALL_STATIC_LIBS OFF CACHE BOOL "" FORCE)
set(WITH_SYSTEM_ZLIB OFF CACHE BOOL "" FORCE)
set(WITH_SYSTEM_ZSTD OFF CACHE BOOL "" FORCE)
add_subdirectory(src/libchdr EXCLUDE_FROM_ALL)

if(BUILD_PSP2)
  set(PSP2_SRC_FILES
    src/psp2/uae_gui_vita.cpp
    src/psp2/ipf_disk.cpp
    src/psp2/uae_gui_views.cpp
    src/psp2/uae_gui_browser.cpp
    src/psp2/hdf_manager.cpp
    src/psp2/whdload_manager.cpp
    src/psp2/library_manager.cpp
    src/psp2/vita_filters.cpp
    src/psp2/vita_updater.cpp
    src/psp2/cover_downloader.cpp
    src/psp2/ftp_server.cpp
    src/psp2/psp2-dirent.c
    src/psp2/psp2_touch.c
    src/psp2/psp2_kbdvita.c
    src/neon_helper.s
    src/gp2x/memset.s
    src/gp2x/memcpy.s
  )  
  set(SRC_FILES ${PSP2_SRC_FILES} ${SRC_FILES})

  include_directories(
    ${VITASDK}/arm-vita-eabi/include/SDL
  )

  set(FLAGS
          -fno-lto
          -Wno-write-strings
          -Wno-psabi
          -fno-strict-aliasing
          -DVERSION=\"${BUILD_DATE}\"
          -DGP2X -DPANDORA -D__PSP2__ -DUSE_AUTOCONFIG -DUSE_ZFILE -DUSE_FAME_CORE -DWITH_TESTMODE
          -DUSE_SDL -DGCCCONSTFUNC="__attribute__\(\(const\)\)" -DUSE_UNDERSCORE
          -DSHM_SUPPORT_LINKS=0 -DUNALIGNED_PROFITABLE -DOPTIMIZED_FLAGS -DOS_WITHOUT_MEMORY_MANAGEMENT
          -DROM_PATH_PREFIX=\"ux0:/data/amiganexus/roms/\" -DDATA_PREFIX=\"app0:/data/\" -DSAVE_PREFIX=\"ux0:/data/amiganexus/saves/\" -DTHUMB_PREFIX=\"ux0:/data/amiganexus/thumbs/\" -DTMP_PREFIX=\"ux0:/data/amiganexus/tmp/\"
          -DUSE_UAE4ALL_VKBD
          -DUSE_ARMV7
          -DUSE_ARMNEON
          -DVERSION_MAJOR=\"${VERSION_MAJOR}\"
          -DVERSION_MINOR=\"${VERSION_MINOR}\"
          -marm -mfpu=neon -mtune=cortex-a9 -mfloat-abi=hard -ffast-math
          -fno-asynchronous-unwind-tables
          -mword-relocations -fno-unwind-tables -fno-optimize-sibling-calls
          -mlittle-endian -mno-unaligned-access
  )

  set(LDFLAGS
          -fno-lto
          SDL SDL_image SDL_ttf freetype bz2 harfbuzz vorbisfile vorbis ogg
          ${CMAKE_SOURCE_DIR}/src/psp2/vita2d_fbo/lib/libvita2d.a
          ${CMAKE_SOURCE_DIR}/src/psp2/vita-shader-collection/lib/libvitashaders.a
          SceSysmodule_stub SceDisplay_stub SceGxm_stub
          SceCtrl_stub ScePgf_stub ScePower_stub SceCommonDialog_stub SceRtc_stub
          SceAudio_stub SceShellSvc_stub SceHid_stub SceTouch_stub png jpeg webp archive curl ssl crypto pthread z m c
          SceAppUtil_stub SceAppMgr_stub
          SceHttp_stub SceNet_stub SceNetCtl_stub SceSsl_stub ftpvita
  )

  if (BUILD_DEBUG)
      list(APPEND FLAGS -DDEBUG -DDEBUG_UAE4ALL -DUAE_CONSOLE)
      list(APPEND LDFLAGS psp2shell SceSysmodule_stub SceNetCtl_stub
              SceNet_stub SceAppUtil_stub SceAppMgr_stub
      )
      set(UNSAFE_FLAG UNSAFE)
  else ()
      list(APPEND FLAGS -O2)
  endif (BUILD_DEBUG)

  add_executable(${PROJECT_NAME} ${SRC_FILES})
  set_source_files_properties(src/m68k/fame/famec.cpp PROPERTIES COMPILE_FLAGS "-O1 -fno-unroll-loops -fno-inline")
  target_compile_options(${PROJECT_NAME} PRIVATE ${FLAGS})
  target_link_libraries(${PROJECT_NAME} chdr-static ${LDFLAGS})

  vita_create_self(${PROJECT_NAME}.self ${PROJECT_NAME} UNSAFE)
  add_custom_target(${PROJECT_NAME}.vpk
          DEPENDS ${PROJECT_NAME}.self-self
          COMMAND ${CMAKE_COMMAND} -E echo "[VPK] Generating param.sfo"
          COMMAND ${VITASDK}/bin/vita-mksfoex -d ATTRIBUTE2=12 -s TITLE_ID=${TITLEID} -s APP_VER=01.00 "AmigaNexus" param.sfo
          COMMAND ${CMAKE_COMMAND} -E echo "[VPK] Packaging AmigaNexus.vpk"
          COMMAND ${VITASDK}/bin/vita-pack-vpk -s param.sfo -b ${PROJECT_NAME}.self -a ${CMAKE_SOURCE_DIR}/psp2data/data=data -a ${CMAKE_SOURCE_DIR}/psp2data/sce_sys=sce_sys AmigaNexus.vpk
          COMMAND ${CMAKE_COMMAND} -E copy_if_different AmigaNexus.vpk ${CMAKE_SOURCE_DIR}/AmigaNexus.vpk
  )
  add_custom_target(AmigaGame.vpk DEPENDS ${PROJECT_NAME}.vpk)
endif(BUILD_PSP2)
