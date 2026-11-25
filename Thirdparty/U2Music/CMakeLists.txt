# U2Music: a portable player for the DirectMusic containers of Unreal II (MIT license, LICENSE).
# A static library with no dependencies; the tools and checks build when this is the top project or when
# U2MUSIC_TOOLS is on.
cmake_minimum_required(VERSION 3.10)
project(U2Music CXX)

add_library(u2music STATIC
	src/Adpcm.cpp
	src/Container.cpp
	src/Player.cpp
	src/Script.cpp)
target_include_directories(u2music PUBLIC include)
set_target_properties(u2music PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON POSITION_INDEPENDENT_CODE ON)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	target_compile_options(u2music PRIVATE -fno-exceptions -fno-rtti -Wall -Wno-unused-function)
endif()
if(NOT WIN32 AND NOT EMSCRIPTEN)
	find_library(U2MUSIC_LIBM m)
	if(U2MUSIC_LIBM)
		target_link_libraries(u2music PUBLIC ${U2MUSIC_LIBM})
	endif()
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
	set(U2MUSIC_TOOLS_DEFAULT ON)
else()
	set(U2MUSIC_TOOLS_DEFAULT OFF)
endif()
option(U2MUSIC_TOOLS "Build u2music-render and the checks" ${U2MUSIC_TOOLS_DEFAULT})
if(U2MUSIC_TOOLS)
	add_executable(u2music-render tools/u2music-render.cpp)
	target_link_libraries(u2music-render u2music)
	add_executable(u2music-tests tests/u2music-tests.cpp)
	target_link_libraries(u2music-tests u2music)
	target_include_directories(u2music-tests PRIVATE src)
	enable_testing()
	# The checks need the game's Music folder: U2MUSIC_GAME_MUSIC=<retail>/Music.
	add_test(NAME u2music-tests COMMAND u2music-tests)
endif()
