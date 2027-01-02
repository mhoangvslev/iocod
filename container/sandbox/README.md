# Sandbox

Run iocod, or the stock game, in a container: it has its own display, mouse,
keyboard and (silent) sound, so a test never takes over your desktop. Needs
Docker (Docker Desktop on Windows) and Python 3.

```sh
python sandbox.py up one --data D:/Games/CoD --map mp_foy   # builds, then starts
python sandbox.py shot one shot.png
python sandbox.py cmd one "cg_drawFPS 1"                    # console command
python sandbox.py hold one w 2                              # walk for 2 seconds
python sandbox.py key one Escape
python sandbox.py click one 300 85                  # a menu item, at screenshot coordinates
python sandbox.py logs one
python sandbox.py down one
```

| Mode | Runs |
|---|---|
| `--mode client` (default) | the iocod client, with a listen server when `--map` is given |
| `--mode server` | `iocod-ded` |
| `--mode retail` | the stock `CoDUOMP.exe` under Wine; `--data` is the stock install |

- `up` compiles the checkout that holds this script, or `--source DIR`. Uncommitted
  edits are included. Sandboxes of one checkout share the build, so a later `up`
  only compiles what changed, as long as one of them is still up.
- The game folder is mounted read-only. Everything the game writes goes to the
  sandbox's own volume, and `down` deletes it.
- On Docker Desktop, copy the game folder into a volume once and use its name; maps
  then load several times faster than from a Windows folder:

  ```sh
  python sandbox.py import uo --from D:/Games/CoD
  python sandbox.py up one --data uo --map mp_foy
  ```

  `list` shows the imported folders and `forget uo` deletes one. Import again after
  the game files change.
- Sandboxes have no network and publish no ports, so several can run at once.
  `--watch` adds a browser view on a random localhost port.
- Extra `+set name value` arguments after `up NAME` reach the engine.
- `--data` defaults to `IOCOD_DATA`, or `IOCOD_RETAIL` for the retail mode.
  A retail folder with mods installed is not a stock comparison: use a clean copy.

## When you finish

Tear down every sandbox you started as soon as you no longer need it, also after
a failed test. A running one keeps using CPU, memory and, with `--gpu`, the GPU.

```sh
python sandbox.py list          # what exists
python sandbox.py down one      # remove it, its screenshots and its build
python sandbox.py clean         # delete builds that no sandbox is using
```

Everything a run leaves is temporary; the proof of a change is its unit test.
`down` deletes the sandbox's volume and logs, the screenshots `shot` saved for it,
and the build, unless another sandbox uses that build. `down one --keep` leaves the
screenshots and the build. Delete what you made beside the sandbox yourself, such
as a source clone, a git worktree or raw frames. Only take down your own sandboxes. Imported game data is shared, so leave it in place;
`forget NAME` removes it when nobody uses it any more.

## Limits

- Rendering is done on the CPU (Mesa), so frame rates say nothing about speed.
  `--gpu` (client mode, Docker Desktop with WSL2) draws on the host GPU instead.
  `python sandbox.py logs NAME` shows the renderer in use on the `GL_RENDERER` line.
- The iocod build is the Linux one. It does not test the Windows build.
- Two sandboxes cannot reach each other yet: they have no shared network.
