# glmdump, natively: Golem alone (the native source set of build.py's GlmLibSA: no hybrid hooks, no forwarders, no
# tool stubs), FEAST (Source/Feast) and the portable Karma, and the test program (glmdump.cpp says what it does).
# The check of S2 (<work folder>/analysis/native-work/STUDY.md); not part of the game's build.
#
#   cmake -S Source/GlmLib/test -B build-glmdump && cmake --build build-glmdump -j4
#   build-glmdump/glmdump <game>/System > native.txt
#
# 32-bit by default (GLMDUMP_M32); the Karma checkout is the one the root CMakeLists uses offline (U2_DEPS_DIR).
# The builds compared for Golem at 64 bits:
#   -DGLMDUMP_M32=OFF                                  64 bits (LP64)
#   -DGLMDUMP_SSE=ON                                   32 bits with SSE math (as 64 bits: only the pointer width differs)
#   -DGLMDUMP_M32=OFF -DGLMDUMP_SANITIZE=address,undefined   64 bits under AddressSanitizer and UBSan
cmake_minimum_required(VERSION 3.16)
project(glmdump C CXX)

get_filename_component(U2_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(KARMA_DIR "${U2_REPO}/../deps/metoolkit-karma-decomp" CACHE PATH "a checkout of metoolkit-karma-decomp")
option(GLMDUMP_M32 "32-bit x86 (-m32)" ON)
option(GLMDUMP_SSE "with GLMDUMP_M32: SSE math (-msse2 -mfpmath=sse) instead of the x87" OFF)
set(GLMDUMP_SANITIZE "" CACHE STRING "sanitizers for every module (-fsanitize=<this>), e.g. address,undefined")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
if(GLMDUMP_M32)
  add_compile_options(-m32)
  add_link_options(-m32)
  if(GLMDUMP_SSE)
    add_compile_options(-msse2 -mfpmath=sse)
  endif()
endif()
if(GLMDUMP_SANITIZE)
  # (Not UBSan's vptr check: it needs the C++ type information of every class an object is used as, and a few of
  # Golem's classes the game never makes have no virtual table natively, GlmNative.cpp.)
  add_compile_options(-fsanitize=${GLMDUMP_SANITIZE} -fno-sanitize=vptr -fno-omit-frame-pointer)
  add_link_options(-fsanitize=${GLMDUMP_SANITIZE})
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8 OR NOT GLMDUMP_M32)
  # An address kept in a 32-bit integer is an error at 64 bits (as in the root CMakeLists).
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Werror=int-to-pointer-cast>)
endif()

# The sources, as the native build takes them (one list: tools/msvcabi/build.py).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
function(u2_list name out)
  execute_process(COMMAND ${Python3_EXECUTABLE} ${U2_REPO}/tools/msvcabi/build.py --list ${name}
                  OUTPUT_VARIABLE text RESULT_VARIABLE rc)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "build.py --list ${name} failed")
  endif()
  string(REGEX MATCHALL "src [^\n]+" lines "${text}")
  set(files "")
  foreach(l IN LISTS lines)
    string(SUBSTRING "${l}" 4 -1 f)
    list(APPEND files "${f}")
  endforeach()
  set(${out} ${files} PARENT_SCOPE)
endfunction()
u2_list(GlmLibSA GLM_SOURCES)
u2_list(feast FEAST_SOURCES)

add_subdirectory(${KARMA_DIR} karma)

set(GLM_FLAGS -fsigned-char -fno-strict-aliasing -fno-delete-null-pointer-checks -fno-lifetime-dse -fexcess-precision=standard)
add_library(glmfeast STATIC ${FEAST_SOURCES})
target_include_directories(glmfeast PUBLIC ${U2_REPO}/Source/Feast/Src ${U2_REPO}/Thirdparty/Feast/Inc)
target_compile_options(glmfeast PRIVATE ${GLM_FLAGS})

add_library(golem STATIC ${GLM_SOURCES})
target_include_directories(golem PUBLIC ${U2_REPO}/Source/GlmLib/Inc ${U2_REPO}/Source/GlmLib/Src
                           ${U2_REPO}/Thirdparty/Feast/Inc ${U2_REPO}/Thirdparty/metoolkit/include)
target_compile_definitions(golem PUBLIC U2_RETAIL=1 LINUX=1 WITH_KARMA=1 ME_FORCE_CDECL=1)
target_compile_options(golem PRIVATE ${GLM_FLAGS} -ftemplate-depth=8192)

add_executable(glmdump glmdump.cpp)
# (Golem registers its classes in static initialisers: every object of it is linked.)
target_link_libraries(glmdump PRIVATE -Wl,--whole-archive golem -Wl,--no-whole-archive glmfeast metoolkit_decomp m)
