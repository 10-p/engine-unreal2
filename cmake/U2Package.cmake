# u2_package(<Name> [SOURCES <files>...] [EXCLUDE <files>...] [DEPS <targets>...] [INCLUDES <dirs>...]
#            [PUBLIC_INCLUDES <dirs>...])
#
# A script package as a static library: Source/<Name>/Src/*.cpp unless SOURCES lists them, with
# Source/<Name>/Inc public. GPackage names the package's G<Name>Package (Core/Inc/UnObjBas.h, __STATIC_LINK).
function(u2_package name)
  cmake_parse_arguments(P "" "" "SOURCES;EXCLUDE;DEPS;INCLUDES;PUBLIC_INCLUDES" ${ARGN})
  set(dir ${CMAKE_SOURCE_DIR}/Source/${name})
  if(P_SOURCES)
    set(src)
    foreach(f IN LISTS P_SOURCES)
      list(APPEND src ${dir}/${f})
    endforeach()
  else()
    file(GLOB src CONFIGURE_DEPENDS "${dir}/Src/*.cpp")
  endif()
  foreach(f IN LISTS P_EXCLUDE)
    list(REMOVE_ITEM src ${dir}/Src/${f})
  endforeach()
  add_library(${name} ${LIB_TYPE} ${src})
  target_include_directories(${name} PUBLIC ${dir}/Inc ${P_PUBLIC_INCLUDES} PRIVATE ${dir}/Src ${P_INCLUDES})
  target_compile_definitions(${name} PRIVATE GPackage=G${name}Package ThisPackage=${name})
  target_link_libraries(${name} PUBLIC ${P_DEPS})
endfunction()
