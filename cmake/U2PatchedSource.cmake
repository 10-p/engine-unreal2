# U2PatchedSource.cmake -- a fetched library's source with this repository's patches applied, at configure time.
#
#   u2_patched_source(<out var> SOURCE <dir> DEST <dir> PATCHES <dir> PATHS <relative path>...)
#
# Copies PATHS (files or folders, relative to SOURCE) of the library's source (a FetchContent download or a local
# checkout, never written to) into a staging folder beside DEST, applies the patches PATCHES/series names, in order,
# with `git apply` (no fuzz: a hunk must match its context exactly), and brings DEST up to date from the staging copy
# file by file, writing only files whose content changed (so only those are compiled again). <out var> is DEST.
# A patch that no longer applies but whose reverse does is already in the source: it is skipped with a warning to drop
# it. A patch that does neither stops the configure. Every patch, the series and every copied source file are
# configure dependencies. Used for the recovered Karma (patches/metoolkit-karma-decomp, patches/README.md).

function(u2_patched_source out_var)
  cmake_parse_arguments(A "" "SOURCE;DEST;PATCHES" "PATHS" ${ARGN})
  find_package(Git QUIET)
  if(NOT GIT_FOUND)
    message(FATAL_ERROR "u2_patched_source: git is needed to apply ${A_PATCHES}")
  endif()
  set(_stage "${A_DEST}-stage")
  file(REMOVE_RECURSE "${_stage}")
  file(MAKE_DIRECTORY "${_stage}")
  set(_deps "${A_PATCHES}/series")
  foreach(_rel IN LISTS A_PATHS)
    if(NOT EXISTS "${A_SOURCE}/${_rel}")
      message(FATAL_ERROR "u2_patched_source: ${A_SOURCE}/${_rel} does not exist")
    endif()
    get_filename_component(_parent "${_stage}/${_rel}" DIRECTORY)
    file(COPY "${A_SOURCE}/${_rel}" DESTINATION "${_parent}")
    if(IS_DIRECTORY "${A_SOURCE}/${_rel}")
      file(GLOB_RECURSE _files LIST_DIRECTORIES false "${A_SOURCE}/${_rel}/*")
      list(APPEND _deps ${_files})
    else()
      list(APPEND _deps "${A_SOURCE}/${_rel}")
    endif()
  endforeach()

  # git apply outside any repository: the build folder may sit inside this repository's work tree, where git apply
  # would take the paths as relative to its top.
  get_filename_component(_ceiling "${_stage}" DIRECTORY)
  set(_git ${CMAKE_COMMAND} -E env --unset=GIT_DIR --unset=GIT_WORK_TREE "GIT_CEILING_DIRECTORIES=${_ceiling}"
      ${GIT_EXECUTABLE} apply --whitespace=nowarn)
  file(STRINGS "${A_PATCHES}/series" _series REGEX "^[^#]")
  set(_applied "")
  foreach(_p IN LISTS _series)
    string(STRIP "${_p}" _p)
    if(_p STREQUAL "")
      continue()
    endif()
    set(_file "${A_PATCHES}/${_p}")
    list(APPEND _deps "${_file}")
    execute_process(COMMAND ${_git} --check "${_file}" WORKING_DIRECTORY "${_stage}"
                    RESULT_VARIABLE _rc OUTPUT_QUIET ERROR_VARIABLE _err)
    if(_rc EQUAL 0)
      execute_process(COMMAND ${_git} "${_file}" WORKING_DIRECTORY "${_stage}" RESULT_VARIABLE _rc)
      if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "u2_patched_source: ${_p} passed --check but did not apply")
      endif()
      list(APPEND _applied "${_p}")
    else()
      execute_process(COMMAND ${_git} -R --check "${_file}" WORKING_DIRECTORY "${_stage}"
                      RESULT_VARIABLE _rrc OUTPUT_QUIET ERROR_QUIET)
      if(_rrc EQUAL 0)
        message(WARNING "${_p}: already in ${A_SOURCE}; skipped. Drop it from ${A_PATCHES} (series and file).")
      else()
        message(FATAL_ERROR "${_p} does not apply to ${A_SOURCE}:\n${_err}")
      endif()
    endif()
  endforeach()

  # DEST := stage, writing only what differs.
  file(GLOB_RECURSE _new LIST_DIRECTORIES false RELATIVE "${_stage}" "${_stage}/*")
  if(EXISTS "${A_DEST}")
    file(GLOB_RECURSE _old LIST_DIRECTORIES false RELATIVE "${A_DEST}" "${A_DEST}/*")
    foreach(_f IN LISTS _old)
      if(NOT EXISTS "${_stage}/${_f}")
        file(REMOVE "${A_DEST}/${_f}")
      endif()
    endforeach()
  endif()
  foreach(_f IN LISTS _new)
    get_filename_component(_dir "${A_DEST}/${_f}" DIRECTORY)
    file(MAKE_DIRECTORY "${_dir}")
    file(COPY_FILE "${_stage}/${_f}" "${A_DEST}/${_f}" ONLY_IF_DIFFERENT)
  endforeach()
  file(REMOVE_RECURSE "${_stage}")

  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_deps})
  list(LENGTH _applied _n)
  string(REPLACE ";" ", " _names "${_applied}")
  message(STATUS "Patched ${A_SOURCE} into ${A_DEST}: ${_n} patch(es) ${_names}")
  set(${out_var} "${A_DEST}" PARENT_SCOPE)
endfunction()
