# Sandbox

Run iocod, or the stock game, in a container: it has its own display, mouse,
keyboard and (silent) sound, so a test never takes over your desktop. Needs
Docker (Docker Desktop on Windows) and Python 3. The idea comes from
CoD-Remastered's `codsandbox`.

```sh
python sandbox.py up one --data D:/Games/CoD --map mp_foy   # builds, then starts
python sandbox.py shot one shot.png
python sandbox.py cmd one "cg_drawFPS 1"                    # console command
python sandbox.py hold one w 2                              # walk for 2 seconds
python sandbox.py key one Escape
python sandbox.py logs one
python sandbox.py down one
```

| Mode | Runs |
|---|---|
| `--mode client` (default) | the iocod client, with a listen server when `--map` is given |
| `--mode server` | `iocod-ded` |
| `--mode retail` | the stock `CoDUOMP.exe` under Wine; `--data` is the stock install |

- `up` compiles the checkout that holds this script, or `--source DIR`, into a
  volume of its own. Uncommitted edits are included.
- The game folder is mounted read-only. Everything the game writes goes to the
  sandbox's own volume, and `down` deletes it.
- Sandboxes have no network and publish no ports, so several can run at once.
  `--watch` adds a browser view on a random localhost port.
- Extra `+set name value` arguments after `up NAME` reach the engine.
- `--data` defaults to `IOCOD_DATA`, or `IOCOD_RETAIL` for the retail mode.
  A retail folder with mods installed is not a stock comparison: use a clean copy.

## Limits

- Rendering is done on the CPU (Mesa), so frame rates say nothing about speed.
  `--gpu` (client mode, Docker Desktop with WSL2) draws on the host GPU instead.
  It has not been run on real hardware yet. `python sandbox.py logs NAME` shows
  the renderer in use on the `GL_RENDERER` line.
- The iocod build is the Linux one. It does not test the Windows build.
- Two sandboxes cannot reach each other yet: they have no shared network.
