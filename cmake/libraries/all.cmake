include(utils/submodule)

# The script engine, compiled into the client, server and game
require_submodule(${SOURCE_DIR}/thirdparty/libgsc)

include(libraries/curl)
include(libraries/freetype)
include(libraries/jpeg)
include(libraries/mpg123)
include(libraries/ogg)
include(libraries/opus)
include(libraries/openal)
include(libraries/sdl)
include(libraries/vorbis)
include(libraries/zlib)
