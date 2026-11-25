#=============================================================================
# Core - engine foundation: object system, names, memory, file I/O, math, serialisation, the
# UnrealScript VM. Sources: tools/msvcabi/build.py --list Core (the project's list, UnRetail.cpp, and the
# POSIX platform layer UnUnix.cpp + UnGUID.cpp instead of UnVcWin32.cpp).
#=============================================================================

find_package(Threads REQUIRED)

# Loki's small-object allocator (UnRenderUtil.h, the UI and particle code) is public: Source/Core/Loki.
# Core decodes the retail game's Ogg sounds itself (UnRetail.cpp): ogg and vorbis.
u2_package(Core DEPS zlib vorbis ogg Threads::Threads PUBLIC_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/Loki)

# GCC miscompiles FFrame::Step()'s reference juggling at -O2 (seen in the other UE1/UE2 ports, same VM code).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT (CMAKE_BUILD_TYPE STREQUAL "Debug"))
  set_source_files_properties("Src/UnCorSc.cpp" "Src/UnProp.cpp" PROPERTIES COMPILE_FLAGS -Og)
endif()
