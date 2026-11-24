#=============================================================================
# engine-u2 -- the portable build of Legend's Unreal II engine (UE2 build 2226, package version 126; the
# Unreal II XMP source drop) for Linux and Windows (MinGW), in place of the Visual Studio solution
# (Source/U2XMP.sln).
#=============================================================================

cmake_minimum_required(VERSION 3.21)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)

project(U2 C CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)          # gnu++14
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "" FORCE)
endif()

#-----------------------------------------------------------------------------
# Options
#-----------------------------------------------------------------------------

option(UE_ALLOW_64BIT "Build x86_64 instead of demoting to -m32 (32-bit is the default)" OFF)

# Every package is a static library: Epic's own __STATIC_LINK scheme.
set(LIB_TYPE STATIC)
add_definitions(-D__STATIC_LINK=1)

#-----------------------------------------------------------------------------
# Architecture
#-----------------------------------------------------------------------------

include(TargetArch)
target_architecture(TARGET_ARCH)

set(TARGET_IS_X86 FALSE)
set(TARGET_IS_64BIT FALSE)
if((TARGET_ARCH MATCHES "86") OR (TARGET_ARCH STREQUAL "ia64"))
  set(TARGET_IS_X86 TRUE)
  if(TARGET_ARCH MATCHES "64")
    set(TARGET_IS_64BIT TRUE)
    set(TARGET_ARCH "x86_64")
  else()
    set(TARGET_ARCH "x86")
  endif()
endif()

# The pointer width this build produces. CMAKE_SIZEOF_VOID_P does not see the -m32 demotion below.
set(UE_PTR_BYTES ${CMAKE_SIZEOF_VOID_P})
if(TARGET_IS_X86 AND NOT UE_ALLOW_64BIT)
  set(UE_PTR_BYTES 4)
endif()
message(STATUS "Target arch: ${TARGET_ARCH}; pointer width: ${UE_PTR_BYTES} bytes")

if(TARGET_IS_X86 AND TARGET_IS_64BIT AND NOT UE_ALLOW_64BIT)
  message(STATUS "Building x86 binary with x86_64 compiler (-m32)")
  set(TARGET_IS_64BIT FALSE)
  set(TARGET_ARCH "x86")
  add_compile_options(-m32)
  string(APPEND CMAKE_C_FLAGS " -m32")
  string(APPEND CMAKE_CXX_FLAGS " -m32")
  string(APPEND CMAKE_EXE_LINKER_FLAGS " -m32")
  string(APPEND CMAKE_SHARED_LINKER_FLAGS " -m32")
  string(APPEND CMAKE_MODULE_LINKER_FLAGS " -m32")
  if(NOT CMAKE_LIBRARY_ARCHITECTURE)
    set(CMAKE_FIND_LIBRARY_CUSTOM_LIB_SUFFIX 32)
  endif()
endif()

#-----------------------------------------------------------------------------
# Platform defines
#-----------------------------------------------------------------------------

if(UE_PTR_BYTES EQUAL 4)
  add_definitions(-DPLATFORM_32BIT)
endif()

if(NOT WIN32)
  add_definitions(-DLINUX=1 -D__LINUX_X86__)
endif()

if(MINGW)
  # No MinGW runtime DLL beside the exe.
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

# TCHAR is ANSI on every target (the Visual Studio projects build UNICODE; the package format reads both).
add_definitions(-DNO_UNICODE_OS_SUPPORT=1)

# Case-insensitive file lookup on case-sensitive file systems.
add_definitions(-D__FILE_NOCASE=1)

# The original projects compile everything with 4-byte struct packing (/Zp4) and the class headers generated
# from script wrap themselves in #pragma pack(push,4) when this is set. The script VM computes property
# offsets on that assumption, so it must hold on every target.
add_definitions(-DSUPPORTS_PRAGMA_PACK=1)

#-----------------------------------------------------------------------------
# Compiler flags
#-----------------------------------------------------------------------------

# -fno-delete-null-pointer-checks: the engine calls member functions through null pointers and tests `this`
# inside them (AActor::IsOwnedBy), which Visual C++ never optimised away.
add_compile_options(-pipe -fsigned-char -fno-strict-aliasing -fno-delete-null-pointer-checks)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fpermissive> -fno-lifetime-dse)
  if(UE_PTR_BYTES EQUAL 8)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Werror=int-to-pointer-cast>)
  endif()
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wno-register>)
endif()

#-----------------------------------------------------------------------------
# Third-party libraries (vendored in Thirdparty/, never under Source/)
#-----------------------------------------------------------------------------

add_definitions(-DZ_PREFIX)
add_subdirectory(Thirdparty/zlib)

# Ogg/Vorbis (music): the vendored sources of the other UE2 ports, in place of the drop's prebuilt libraries.
add_subdirectory(Thirdparty/Vorbis/ogg)
add_subdirectory(Thirdparty/Vorbis/vorbis)

# RoQ (the engine's movie decoder): the drop has only roq.lib for MSVC, so the movie code links against
# entry points that open nothing.
add_library(roq STATIC Thirdparty/RoQ/Src/roq_none.c)
target_include_directories(roq PUBLIC Thirdparty/RoQ/Inc)

# expat (the Editor's shader XML import): the system library where there is one, else entry points that
# create no parser.
if(WIN32)
  add_library(expat_none STATIC Thirdparty/expat/expat_none.c)
  set(U2_EXPAT_LIBRARY expat_none)
endif()
if(NOT WIN32)
  if(UE_PTR_BYTES EQUAL 4)
    find_library(U2_EXPAT_LIBRARY NAMES expat libexpat.so.1 PATHS /usr/lib/i386-linux-gnu /usr/lib32 NO_DEFAULT_PATH REQUIRED)
  else()
    find_library(U2_EXPAT_LIBRARY NAMES expat libexpat.so.1 REQUIRED)
  endif()
  message(STATUS "expat: ${U2_EXPAT_LIBRARY}")
endif()

#-----------------------------------------------------------------------------
# Packages
#-----------------------------------------------------------------------------

include(U2Package)

add_subdirectory(Source/Core)
add_subdirectory(Source/Engine)

u2_package(Fire DEPS Engine)
u2_package(IpDrv DEPS Engine)
u2_package(UWeb DEPS Engine)
u2_package(Legend DEPS Engine)
u2_package(ParticleSystems DEPS Engine)
u2_package(UI DEPS Engine PUBLIC_INCLUDES ${CMAKE_SOURCE_DIR}/Thirdparty/Feast/Inc)
u2_package(U2 DEPS UI Legend ParticleSystems)
# UnMatineeTools.cpp is in no Visual Studio project. TTFontImport.cpp renders fonts through GDI.
if(WIN32)
  u2_package(Editor DEPS Engine EXCLUDE UnMatineeTools.cpp)
else()
  u2_package(Editor DEPS Engine EXCLUDE UnMatineeTools.cpp TTFontImport.cpp)
endif()

#-----------------------------------------------------------------------------
# The Windows client (MinGW): Epic's and Legend's own Win32 packages.
#-----------------------------------------------------------------------------

if(MINGW)
  include(U2Win32Resources)
  add_subdirectory(Source/Window)
  add_subdirectory(Source/WinDrv)
  # The original audio device (OpenAL, loaded from OpenAL32.dll / DefOpenAL32.dll) and Direct3D 8 renderer.
  u2_package(ALAudio DEPS Engine vorbis ogg INCLUDES ${CMAKE_SOURCE_DIR}/Thirdparty/OpenAL/Inc)
  target_compile_definitions(ALAudio PRIVATE ALAUDIO_API=)
  u2_package(D3DDrv DEPS Engine INCLUDES ${CMAKE_SOURCE_DIR}/Thirdparty/DirectX8/Inc)
  target_compile_definitions(D3DDrv PRIVATE D3DDRV_API=)
endif()

#-----------------------------------------------------------------------------
# The portable client: SDL2 windowing and input, the OpenGL renderer and OpenAL audio.
#-----------------------------------------------------------------------------

if(NOT WIN32)
  # The system's SDL2 and OpenAL of the target's word size.
  if(UE_PTR_BYTES EQUAL 4)
    set(_u2_libdirs PATHS /usr/lib/i386-linux-gnu /usr/lib32 NO_DEFAULT_PATH)
  else()
    set(_u2_libdirs)
  endif()
  find_library(U2_SDL2_LIBRARY NAMES SDL2 ${_u2_libdirs} REQUIRED)
  find_path(U2_SDL2_INCLUDE_DIR SDL.h PATH_SUFFIXES SDL2 REQUIRED)
  find_library(U2_OPENAL_LIBRARY NAMES openal ${_u2_libdirs} REQUIRED)
  message(STATUS "SDL2: ${U2_SDL2_LIBRARY}; OpenAL: ${U2_OPENAL_LIBRARY}")
  add_library(u2_sdl2 INTERFACE)
  target_include_directories(u2_sdl2 INTERFACE ${U2_SDL2_INCLUDE_DIR})
  target_link_libraries(u2_sdl2 INTERFACE ${U2_SDL2_LIBRARY})

  u2_package(SDL2Drv DEPS Engine u2_sdl2)
  target_compile_definitions(SDL2Drv PRIVATE SDL2DRV_API=)
  # No GL library is linked: the driver binds every entry point through SDL_GL_GetProcAddress.
  u2_package(OpenGLDrv DEPS Engine u2_sdl2 INCLUDES ${CMAKE_SOURCE_DIR}/Source/OpenGLDrv/Inc/linuxGL)
  target_compile_definitions(OpenGLDrv PRIVATE OPENGLDRV_API=)
  u2_package(ALAudio DEPS Engine vorbis ogg INCLUDES ${CMAKE_SOURCE_DIR}/Thirdparty/OpenAL/Inc)
  target_compile_definitions(ALAudio PRIVATE ALAUDIO_API=)
endif()

#-----------------------------------------------------------------------------
# Programs
#-----------------------------------------------------------------------------

# Static link: every package whole, so the class and native registrants survive.
set(U2_LINK_PACKAGES Editor U2 UI ParticleSystems Legend UWeb IpDrv Fire Engine Core)
add_subdirectory(Source/UCC)

if(NOT WIN32)
  set(U2_CLIENT_PACKAGES OpenGLDrv ALAudio SDL2Drv U2 UI ParticleSystems Legend UWeb IpDrv Fire Engine Core)
  add_subdirectory(Source/SDLLaunch)
endif()

if(MINGW)
  set(U2_CLIENT_PACKAGES D3DDrv ALAudio WinDrv Window U2 UI ParticleSystems Legend UWeb IpDrv Fire Engine Core)
  add_subdirectory(Source/Launch)
endif()
