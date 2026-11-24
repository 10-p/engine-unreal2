#=============================================================================
# UCC - commandlet host (ucc-bin / ucc.exe): `ucc server <map>`, `ucc make`, `ucc batchexport`, ...
#=============================================================================

project(UCC CXX)

add_executable(${PROJECT_NAME} Src/UCC.cpp)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ucc-bin)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Src
  ${CMAKE_SOURCE_DIR}/Source/Engine/Src
  ${CMAKE_SOURCE_DIR}/Source/IpDrv/Src
  ${CMAKE_SOURCE_DIR}/Source/Editor/Src
)

if(MINGW)
  # A console program; ws2_32 is IpDrv's WinSock.
  set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME ucc)
  # WinDrv and Window too: commandlets that load content ask the ini's viewport manager
  # (WinDrv.WindowsClient) for its settings, and the original ucc.exe loaded WinDrv.dll for that.
  target_link_libraries(${PROJECT_NAME} PRIVATE
    -Wl,--whole-archive WinDrv Window ${U2_LINK_PACKAGES} -Wl,--no-whole-archive
    roq zlib ${U2_EXPAT_LIBRARY}
    dinput8 dxguid dxerr8 imm32 winmm ws2_32 comctl32 comdlg32 shell32 ole32 gdi32 user32)
else()
  # SDL2Drv too: commandlets that load content ask the ini's viewport manager for its settings.
  target_link_libraries(${PROJECT_NAME} PRIVATE
    -Wl,--whole-archive SDL2Drv ${U2_LINK_PACKAGES} -Wl,--no-whole-archive
    roq zlib ${U2_EXPAT_LIBRARY} dl pthread m)
  # appGetDllHandle finds a linked-in package by looking up its G<Package>Package symbol in the program.
  target_link_options(${PROJECT_NAME} PRIVATE -Wl,-export-dynamic)
endif()
