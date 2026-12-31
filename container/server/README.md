# Server image

A dedicated server on Ubuntu 24.04, built from this checkout. It reads game
data from `/usr/local/share/iocod` and writes to `/var/lib/iocod`:

```
/usr/local/share/iocod      /var/lib/iocod (fs_homepath)
├── main/  CoD pk3 files    ├── main/  configs, mods, logs
└── uo/    UO pk3 files     └── uo/
```

Mount your install on the first (read-only is enough), or put a copy in
`full/game/` and build `iocod/full`, which keeps the data in the image. Do not
push that image anywhere, and never commit `full/game`.

## Building

From this folder, run `./build.sh` or `build.ps1`.

## Starting

```sh
docker run --rm -p 28960:28960/udp -v /path/to/CoD:/usr/local/share/iocod:ro \
    -v iocod-home:/var/lib/iocod iocod/base +set fs_game uo +map mp_foy
```

or `docker compose up` with `docker-compose.yaml`.
