#=============================================================================
# SDLLaunch - the game, unreal2-bin: the engine loop over SDL2Drv, OpenGLDrv and ALAudio. On Android the same game as
# libUnreal2.so, which SDLActivity loads and whose SDL_main it calls (Src/SDLLaunchAndroid.cpp).
# Sources: tools/msvcabi/build.py --list SDLLaunch.
#=============================================================================

u2_sources(SDLLaunch SDLLAUNCH_SRC SDLLAUNCH_INC)
if(ANDROID)
  add_library(SDLLaunch SHARED ${SDLLAUNCH_SRC})
  # libUnreal2.so: GameActivity.getLibraries()'s last entry.
  set_target_properties(SDLLaunch PROPERTIES OUTPUT_NAME Unreal2 PREFIX "lib" SUFFIX ".so")
else()
  add_executable(SDLLaunch ${SDLLAUNCH_SRC})
  set_target_properties(SDLLaunch PROPERTIES OUTPUT_NAME unreal2-bin)
endif()
target_include_directories(SDLLaunch PRIVATE ${SDLLAUNCH_INC})

if(ANDROID)
  # Every package whole (the registration: root CMakeLists), SDL2 (libSDL2.so) and the system libraries SDL and the
  # driver need (bionic has pthread and m in libc). libopenal.so is packaged, never linked: ALAudio loads it once the
  # engine's allocator exists. -export-dynamic keeps the GLoaded<Package> lookup's symbols and SDL_main exported.
  target_link_libraries(SDLLaunch PRIVATE
    -Wl,--whole-archive ${U2_CLIENT_PACKAGES} -Wl,--no-whole-archive
    ${U2_LINK_LIBRARIES} SDL2::SDL2-static GLESv2 EGL log android dl m)
  target_link_options(SDLLaunch PRIVATE -Wl,-export-dynamic)
  return()
endif()

# Every package whole (the registration: root CMakeLists).
target_link_libraries(SDLLaunch PRIVATE
  -Wl,--whole-archive ${U2_CLIENT_PACKAGES} -Wl,--no-whole-archive
  ${U2_LINK_LIBRARIES} SDL2::SDL2-static dl pthread m)
# appGetDllHandle finds a linked-in package by looking up its GLoaded<Package> symbol in the program; '.' finds
# libopenal.so beside the program when it runs from System/.
target_link_options(SDLLaunch PRIVATE -Wl,-export-dynamic -Wl,-rpath,.)

# The bundled openal-soft beside the binary, copied, never linked (DT_NEEDED would load it before the engine's
# allocator exists): libopenal.so (engine-ut2004's name) and libopenal.so.1 (the name ALAudio's AL_DLL asks for).
if(UE_LINUX_OPENALSOFT)
  add_dependencies(SDLLaunch OpenAL)
  add_custom_command(TARGET SDLLaunch POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:OpenAL> $<TARGET_FILE_DIR:SDLLaunch>/libopenal.so
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:OpenAL> $<TARGET_FILE_DIR:SDLLaunch>/libopenal.so.1
    COMMENT "Copying libopenal.so (openal-soft, EAX) beside unreal2-bin; ALAudio loads it")
endif()
