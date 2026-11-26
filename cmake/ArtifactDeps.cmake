# The fetched libraries the web artifact's meta.json records (engine-ut2004's), from the same cache variables the
# FetchContent_Declare calls read, so the descriptor cannot name another source than the one fetched: a remote as
# <repo>@<branch|tag>, a local checkout (FETCHCONTENT_SOURCE_DIR_<NAME>, U2_DEPS_DIR) as local:<path>.
#
#   ufront_artifact_dep(<list-var> <label> <fetchcontent-name> <repo> <ref>)
#     appends "--dep-<label>=<repo>@<ref>" or "--dep-<label>=local:<dir>" to <list-var>, the argument form
#     tools/web/emit-artifact-meta.mjs takes.
function(ufront_artifact_dep out label fcname repo ref)
  string(TOUPPER "${fcname}" _u)
  set(_local "${FETCHCONTENT_SOURCE_DIR_${_u}}")
  if(_local)
    set(_spec "local:${_local}")
  else()
    set(_spec "${repo}@${ref}")
  endif()
  list(APPEND ${out} "--dep-${label}=${_spec}")
  set(${out} "${${out}}" PARENT_SCOPE)
endfunction()
