#=============================================================================
# UCC - the commandlet host, ucc-bin: `ucc-bin verifyclasses`, `layoutdump`, `u2sdump`, `server <map>`, ...
# Sources: tools/msvcabi/build.py --list UCC.
#=============================================================================

u2_sources(UCC UCC_SRC UCC_INC)
add_executable(UCC ${UCC_SRC})
set_target_properties(UCC PROPERTIES OUTPUT_NAME ucc-bin)
target_include_directories(UCC PRIVATE ${UCC_INC})

# Every package whole (the registration: root CMakeLists), SDL2Drv too: commandlets that load content ask the
# ini's viewport manager for its settings.
target_link_libraries(UCC PRIVATE
  -Wl,--whole-archive SDL2Drv ${U2_GAME_PACKAGES} -Wl,--no-whole-archive
  ${U2_LINK_LIBRARIES} SDL2::SDL2-static dl pthread m)
# appGetDllHandle finds a linked-in package by looking up its GLoaded<Package> symbol in the program; '.' finds the
# libraries beside the program when it runs from System/.
target_link_options(UCC PRIVATE -Wl,-export-dynamic -Wl,-rpath,.)
