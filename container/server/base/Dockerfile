# Build with the repository root as context: see ../build.sh
FROM ubuntu:24.04 AS build

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates git cmake ninja-build gcc g++ make libc6-dev

COPY . /tmp/iocod
RUN cmake -G Ninja -S /tmp/iocod -B /tmp/build -DBUILD_CLIENT=0 -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    && cmake --build /tmp/build \
    && mkdir -p /opt/iocod/main \
    && cp /tmp/build/*/iocod-ded /opt/iocod/ \
    && cp /tmp/build/*/main/qagame*.so /opt/iocod/main/

FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends socat
COPY --from=build /opt/iocod /usr/local/games/iocod
COPY container/server/base/entrypoint.sh container/server/base/health_check.sh /usr/local/bin/
RUN useradd -m iocod && mkdir -p /usr/local/share/iocod /var/lib/iocod && chown iocod /usr/local/share/iocod /var/lib/iocod
USER iocod

ENV GAME_PORT=28960
WORKDIR /usr/local/share/iocod
VOLUME /var/lib/iocod

HEALTHCHECK --interval=15s --timeout=20s --start-period=30s --retries=3 CMD ["bash", "/usr/local/bin/health_check.sh"]
ENTRYPOINT ["bash", "/usr/local/bin/entrypoint.sh"]
