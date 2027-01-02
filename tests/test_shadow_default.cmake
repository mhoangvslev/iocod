# The stock game draws no shadow under players: cg_shadows is a cheat cvar that
# defaults to 0. Both places that register it must say so in the standalone build.
foreach(file cgame/cg_main.c renderergl2/tr_init.c)
    file(READ ${SOURCE_DIR}/${file} text)
    if(NOT text MATCHES "\"cg_shadows\", \"0\", [A-Z_ |]*CVAR_CHEAT")
        message(SEND_ERROR "${file}: cg_shadows is not a cheat cvar that defaults to 0")
    endif()
endforeach()
