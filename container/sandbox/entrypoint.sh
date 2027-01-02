#!/bin/bash
# /data     game data, read-only (the stock install for the retail mode)
# /build    compiled iocod, read-only
# /session  everything the game writes
set -e
mode=$1
shift
res=${SANDBOX_RES:-1280x720}
export DISPLAY=:99
mkdir -p /session

if [ "$mode" != server ]; then
    rm -f /tmp/.X99-lock
    Xvfb :99 -screen 0 "${res}x24" -nolisten tcp >/tmp/xvfb.log 2>&1 &
    for _ in $(seq 40); do xdotool getdisplaygeometry >/dev/null 2>&1 && break; sleep 0.25; done
    if [ "${SANDBOX_WATCH:-0}" = 1 ]; then
        x11vnc -display :99 -forever -shared -nopw -localhost -quiet >/tmp/x11vnc.log 2>&1 &
        websockify --web /usr/share/novnc 6080 localhost:5900 >/tmp/novnc.log 2>&1 &
    fi
fi

if [ "$mode" = retail ]; then
    # A writable copy of the install: pk3s are links to the read-only mount.
    game=/session/game
    if [ ! -d "$game" ]; then
        mkdir -p "$game"
        cp -rs /data/. "$game/"
        find "$game" -type l ! -iname '*.pk3' -exec sh -c \
            'for f; do cp --remove-destination "$(readlink "$f")" "$f"; done' sh {} +
        # mod loaders that sit next to the stock executable
        find "$game" -maxdepth 1 \( -iname 'opengl32.dll' -o -iname 'd3d9.dll' -o -iname 'winmm.dll' \) -delete
        # left behind by a game that did not quit cleanly: it asks about safe mode in a dialog
        rm -f "$game"/__CoDUOMP "$game"/__CoDMP
    fi
    # the sound library treats a missing sound device as fatal
    pulseaudio --start --exit-idle-time=-1 >/dev/null 2>&1 || true
    pactl load-module module-null-sink >/dev/null 2>&1 || true
    # the stock engine overflows a buffer on Mesa's long extension list
    if [ -z "$MESA_EXTENSION_OVERRIDE" ]; then
        keep=" GL_ARB_multitexture GL_EXT_texture_env_add GL_ARB_texture_env_add GL_EXT_compiled_vertex_array GL_ARB_texture_compression GL_EXT_texture_compression_s3tc GL_EXT_texture_filter_anisotropic GL_SGIS_generate_mipmap GL_EXT_bgra GL_ARB_texture_env_combine GL_EXT_texture_env_combine GL_EXT_texture_lod_bias GL_ARB_texture_cube_map GL_EXT_fog_coord GL_NV_fog_distance GL_ARB_vertex_buffer_object GL_ARB_vertex_program GL_ARB_fragment_program "
        override=""
        for e in $(glxinfo | awk '/^OpenGL extensions:/{f=1;next} /^OpenGL ES/{f=0} f' | tr -d ',' | tr -s ' \n' '\n\n' | grep '^GL_'); do
            case "$keep" in *" $e "*) override="$override +$e" ;; *) override="$override -$e" ;; esac
        done
        export MESA_EXTENSION_OVERRIDE="${override# }"
    fi
    # --still: a pack that stops weapon sway, see still.py
    for name in main uo; do
        dir=$(find "$game" -maxdepth 1 -iname "$name" | head -n1)
        [ -z "$dir" ] || rm -f "$dir/zz_parity_still.pk3"
    done
    if [ -n "$SANDBOX_STILL" ]; then
        dir=$(find "$game" -maxdepth 1 -iname "$SANDBOX_STILL" | head -n1)
        python3 -B /usr/local/bin/still.py /data "$SANDBOX_STILL" "$dir/zz_parity_still.pk3"
    fi
    # --trace: apitrace's DLL next to the game records every drawing call
    rm -f "$game/opengl32.dll" /session/game.trace
    if [ -n "$SANDBOX_TRACE" ]; then
        cp /opt/apitrace/win32/lib/wrappers/opengl32.dll "$game/"
        export WINEDLLOVERRIDES="opengl32=n,b" TRACE_FILE='Z:\session\game.trace'
    fi
    cd "$game"
    exec wine "${SANDBOX_EXE:-CoDUOMP.exe}" "$@"
fi

export SDL_AUDIODRIVER=dummy
for game in main uo; do
    mkdir -p "/session/home/$game"
    # the engine loads the game modules from fs_homepath/<game folder>
    cp /build/Release/main/*.so "/session/home/$game/"
done
rm -f /session/home/*/zz_parity_still.pk3
if [ -n "$SANDBOX_STILL" ]; then
    python3 -B /usr/local/bin/still.py /data "$SANDBOX_STILL" \
        "/session/home/$SANDBOX_STILL/zz_parity_still.pk3"
fi
exe=iocod
[ "$mode" = server ] && exe=iocod-ded
cd /build/Release
trace=()
rm -f /session/game.trace
[ -z "$SANDBOX_TRACE" ] || trace=(/opt/apitrace/linux/bin/apitrace trace -o /session/game.trace)
exec "${trace[@]}" "./$exe" +set fs_basepath /data +set fs_homepath /session/home "$@"
