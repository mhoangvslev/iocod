# The sandbox or the retail image plus apitrace, to record every drawing call ('up --trace').
ARG BASE=iocod/sandbox
FROM ${BASE}

ADD --checksum=sha256:ab3f284edbb1752f45f1c8e01e687ffb01c364dbae1194bb6fa07c0fcf40992f \
    https://github.com/apitrace/apitrace/releases/download/15.0.1/apitrace-15.0.1-Linux.tar.bz2 /tmp/linux.tar.bz2
# the stock game is a Windows program: its wrapper is a DLL next to it
ADD --checksum=sha256:7d30a4a402605892a6ca929be6240c0e9a78b92a9c57cb88fc61f6d746fb1c84 \
    https://github.com/apitrace/apitrace/releases/download/15.0.1/apitrace-15.0.1-win32.7z /tmp/win32.7z

RUN apt-get update && apt-get install -y --no-install-recommends bzip2 p7zip-full \
    && mkdir -p /opt/apitrace/linux \
    && tar xjf /tmp/linux.tar.bz2 -C /opt/apitrace/linux --strip-components=1 \
    && 7z x -y -o/opt/apitrace /tmp/win32.7z >/dev/null \
    && mv /opt/apitrace/apitrace-15.0.1-win32 /opt/apitrace/win32 \
    && rm /tmp/linux.tar.bz2 /tmp/win32.7z
