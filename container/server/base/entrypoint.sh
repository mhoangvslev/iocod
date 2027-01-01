#!/bin/bash
# The engine loads the game module from fs_homepath/<game folder>.
for game in main uo; do
    mkdir -p "/var/lib/iocod/$game"
    cp /usr/local/games/iocod/main/qagame*.so "/var/lib/iocod/$game/"
done

exec /usr/local/games/iocod/iocod-ded +set fs_basepath /usr/local/share/iocod \
    +set fs_homepath /var/lib/iocod +set vm_game 0 +set dedicated 1 \
    +set net_port "${GAME_PORT:-28960}" "$@"
