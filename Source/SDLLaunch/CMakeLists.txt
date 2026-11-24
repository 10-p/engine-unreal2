#=============================================================================
# SDLLaunch - the game on SDL2 (u2xmp-bin): the engine loop over SDL2Drv, OpenGLDrv and ALAudio.
#=============================================================================

project(SDLLaunch CXX)

add_executable(${PROJECT_NAME} Src/SDLLaunch.cpp)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME u2xmp-bin)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Src
  ${CMAKE_SOURCE_DIR}/Source/Engine/Src
)

# Static link: every package whole, so the class and native registrants survive.
target_link_libraries(${PROJECT_NAME} PRIVATE
  -Wl,--whole-archive ${U2_CLIENT_PACKAGES} -Wl,--no-whole-archive
  roq zlib vorbis ogg ${U2_EXPAT_LIBRARY} u2_sdl2 ${U2_OPENAL_LIBRARY} dl pthread m)
# appGetDllHandle finds a linked-in package by looking up its G<Package>Package symbol in the program.
target_link_options(${PROJECT_NAME} PRIVATE -Wl,-export-dynamic)
