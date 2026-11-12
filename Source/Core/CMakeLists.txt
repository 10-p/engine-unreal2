#=============================================================================
# Core - engine foundation: object system, names, memory, file I/O, math, serialisation, the
# UnrealScript VM.
#=============================================================================

project(Core CXX)

set(SRC_FILES
  "Src/Core.cpp"
  "Src/FTimerManager.cpp"
  "Src/UExporter.cpp"
  "Src/UFactory.cpp"
  "Src/UnAnsi.cpp"
  "Src/UnBits.cpp"
  "Src/UnCache.cpp"
  "Src/UnClass.cpp"
  "Src/UnCorSc.cpp"
  "Src/UnCoreNative.cpp"
  "Src/UnCoreNet.cpp"
  "Src/UnExec.cpp"
  "Src/UnGUID.cpp"
  "Src/UnLinker.cpp"
  "Src/UnMath.cpp"
  "Src/UnMem.cpp"
  "Src/UnMisc.cpp"
  "Src/UnName.cpp"
  "Src/UnObj.cpp"
  "Src/UnProp.cpp"
  # Platform layer for every non-MSVC target (replaces UnVcWin32.cpp).
  "Src/UnUnix.cpp"
  # Loki's small-object allocator (UnRenderUtil.h, the UI and particle code).
  "Loki/SmallObj.cpp"
)

# GCC miscompiles FFrame::Step()'s reference juggling at -O2 (seen in the other UE1/UE2 ports, same VM code).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND NOT (CMAKE_BUILD_TYPE STREQUAL "Debug"))
  set_source_files_properties("Src/UnCorSc.cpp" "Src/UnProp.cpp" PROPERTIES COMPILE_FLAGS -Og)
endif()

add_library(${PROJECT_NAME} ${LIB_TYPE} ${SRC_FILES})

target_include_directories(${PROJECT_NAME}
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc ${CMAKE_CURRENT_SOURCE_DIR}/Loki
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Src
)

# Under __STATIC_LINK, IMPLEMENT_PACKAGE(pkg) defines G<pkg>Package; GPackage must name it so that
# Localize()'s default package argument resolves per library, as it did per DLL.
target_compile_definitions(${PROJECT_NAME} PRIVATE GPackage=GCorePackage)

target_link_libraries(${PROJECT_NAME} PUBLIC zlib)

if(NOT WIN32)
  find_package(Threads REQUIRED)
  target_link_libraries(${PROJECT_NAME} PUBLIC Threads::Threads)
endif()
