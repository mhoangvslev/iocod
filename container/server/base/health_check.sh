#!/bin/bash
# Healthy when the server answers getstatus.
reply=$(printf '\xff\xff\xff\xffgetstatus' | timeout 5 socat -t2 - "UDP:127.0.0.1:${GAME_PORT:-28960}" | tr -d '\0')
[[ $reply == *statusResponse* ]]
