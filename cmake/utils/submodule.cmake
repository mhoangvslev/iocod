include_guard(GLOBAL)

# Third party sources under code/thirdparty/ are git submodules. Stop with the
# command to run when one has not been checked out.
function(require_submodule DIR)
    file(GLOB CONTENTS ${DIR}/*)
    if(NOT CONTENTS)
        message(FATAL_ERROR "${DIR} is empty. Run: git submodule update --init")
    endif()
endfunction()

# Collect the parts of a submodule that the engine compiles. Upstream trees also
# hold tests, tools and other platforms, so name the folders with GLOBS and drop
# files with EXCLUDE, a regex matched against the path inside the submodule.
function(submodule_sources OUT_VAR DIR EXCLUDE)
    set(GLOBS ${ARGN})
    list(TRANSFORM GLOBS PREPEND ${DIR}/)
    file(GLOB SOURCES RELATIVE ${DIR} ${GLOBS})
    if(EXCLUDE)
        list(FILTER SOURCES EXCLUDE REGEX "${EXCLUDE}")
    endif()
    list(TRANSFORM SOURCES PREPEND ${DIR}/)
    set(${OUT_VAR} ${SOURCES} PARENT_SCOPE)
endfunction()
