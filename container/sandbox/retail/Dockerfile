# The sandbox image plus 32-bit Wine, to run the stock game.
ARG BASE=iocod/sandbox
FROM ${BASE}

ENV WINEARCH=win32 WINEPREFIX=/wine WINEDEBUG=-all
RUN dpkg --add-architecture i386 && apt-get update && apt-get install -y --no-install-recommends \
    wine wine32 libwine:i386 libgl1:i386 libgl1-mesa-dri:i386 libasound2-plugins:i386 pulseaudio pulseaudio-utils libpulse0:i386 mesa-utils

# Create the Wine prefix now: at start it takes about 15 s.
RUN (Xvfb :99 -screen 0 640x480x16 >/dev/null 2>&1 &) && sleep 2 \
    && DISPLAY=:99 WINEDLLOVERRIDES="mscoree,mshtml=" wineboot -u >/dev/null 2>&1; wineserver -w; test -d /wine/drive_c
