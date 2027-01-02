# Virtual display, software OpenGL and input tools. No game files and no iocod build inside.
FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    libsdl2-2.0-0 libgl1 libgl1-mesa-dri xvfb xauth x11-utils xdotool imagemagick x11vnc novnc websockify procps

COPY entrypoint.sh still.py /usr/local/bin/
ENTRYPOINT ["bash", "/usr/local/bin/entrypoint.sh"]
