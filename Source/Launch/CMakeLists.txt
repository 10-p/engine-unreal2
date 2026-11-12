#=============================================================================
# Launch - the Windows game launcher (U2XMP.exe): WinMain, the log window, the engine loop. MinGW only.
#=============================================================================

project(Launch CXX)

add_executable(${PROJECT_NAME} WIN32 Src/Launch.cpp)
set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME U2XMP)

target_include_directories(${PROJECT_NAME} PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Src
  ${CMAKE_SOURCE_DIR}/Source/Engine/Src
  ${CMAKE_SOURCE_DIR}/Thirdparty/DirectX8/Inc
)
target_compile_definitions(${PROJECT_NAME} PRIVATE _WINDOWS)

# Static link: every package whole, so the class and native registrants survive.
target_link_libraries(${PROJECT_NAME} PRIVATE
  -Wl,--whole-archive ${U2_CLIENT_PACKAGES} -Wl,--no-whole-archive
  roq zlib vorbis ogg ${U2_EXPAT_LIBRARY}
  d3d8 dinput8 dxguid dxerr8 ddraw imm32 winmm ws2_32 comctl32 comdlg32 shell32 ole32 gdi32 user32)

u2_win32_resources(${PROJECT_NAME} ${CMAKE_CURRENT_SOURCE_DIR}/Src/Res/LaunchRes.rc)
u2_link_win32_resources(${PROJECT_NAME} ${PROJECT_NAME} Window WinDrv)
