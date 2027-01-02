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
  only compiles what changed; `clean` deletes builds no sandbox is using.
- Checkouts share Docker, so each runs an image tagged with what went into it; `iocod/sandbox`
  alone is whatever was built last.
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

## Comparing with the stock game

Only for work whose goal is parity with the stock game; nothing else needs it, and no check
requires it. `parity.py` shoots both games at one spot and compares them one layer at a time, so
that a difference or a moving part in one layer does not show up in the others.

```sh
python sandbox.py up stock --mode retail --data D:/Games/CoD --map mp_carentan \
    --res 1040x808 --still +set r_customwidth 1024 +set r_customheight 768
python sandbox.py up ours --data D:/Games/CoD --map mp_carentan --res 1024x768 --still
# join both with the same team and weapon (click and key), then:
python parity.py stock ours out --at 671 -1128 16 90 --menu
```

| Layer | What is on screen | Cut out by comparing with |
|---|---|---|
| `world` | the world and its entities | nothing, the whole picture |
| `weapon` | the first-person weapon on flat pink | the same without the weapon |
| `hud` | the HUD on flat pink | flat pink alone |
| `menu` (`--menu`) | what the in-game menu changed | the `hud` shot |

Both games draw the same flat pink when the world is off (`r_drawworld 0`, `r_clear 1`), so a
layer holds nothing of what was behind it. See-through parts are tinted pink, the same way in both.
The stock game hides its weapon with `cg_drawGun 0` and iocod with `cl_drawGun 0`.

Each `out/<layer>.png` holds stock, iocod and the difference, left to right, and
`<layer>_stock.png` and `<layer>_iocod.png` the layer on its own. In the difference, yellow is an
area whose mean colour differs, pink is single pixels (texture grain, edges) and blue moved between
two shots of one game, so it was ignored. Judge the pictures; the percentages only rank them.

- Give both sandboxes `--still`. It adds a pack, made at start from your game data and kept in
  the sandbox, that sets each weapon's `hipIdleAmount` and `adsIdleAmount` to almost nothing, so
  the weapon rests in the same place in both games. Leave it off when sway is what you are judging.
- The clock is slowed to `timescale 0.001` while shooting. Idle animations, leaves and clouds
  stop wherever they are; what still moves is ignored.
- The HUD clock differs: the games were not started at the same moment.
- The stock window has a title bar. Its screen must be larger than the game, as above, or the top
  20 rows of the picture are cut off.
- Open menus after spawning. Before that the spectator camera is picked at random.

### Cutting the layers out of one recorded frame

`layers.py` needs no flat pink, slowed clock or second shot: `up --trace` records every drawing
call with [apitrace](https://apitrace.github.io/) (15.0.1, downloaded and checked by hash when the
image is built), and one frame is replayed three times: the world, then with the weapon, then whole. A layer is what
its step changed, shown on flat pink as above.

```sh
python sandbox.py up stock --mode retail --data D:/Games/CoD --map mp_carentan \
    --res 1040x808 --still --trace +set r_customwidth 1024 +set r_customheight 768
python sandbox.py up ours --data D:/Games/CoD --map mp_carentan --res 1024x768 --still --trace
# join both with the same team and weapon, and stand at the same spot, then:
python layers.py stock ours out
```

| Layer | Drawing calls |
|---|---|
| `world` | every other one |
| `weapon` | those in the narrowed depth range that keeps the weapon out of walls (0 to 0.2 in the stock game, 0 to 0.3 in iocod) |
| `hud` | those after the switch to a 2D projection (`glOrtho` in the stock game, a matrix uniform in iocod) |

- A see-through part of the weapon or HUD keeps what was behind it in that game's own frame.
- Only the chosen frame is cut. Earlier frames are replayed whole: iocod makes textures by drawing
  at start, and its world comes out black without them.
- The game is held still while its frame is cut.
- Recordings are large: about 2 MB a second for the stock game and 10 to 20 for iocod, which is
  why `--trace` caps the frame rate (10 and 2). Menus answer slowly at 2 frames a second. Take the
  sandboxes down as soon as you have the pictures.
- A cut takes a few minutes, as the whole recording is copied and replayed for each layer.
- apitrace's own one-frame trimmer, `gltrim`, crashes on the stock recording, so it is not used.

## When you finish

Tear down every sandbox you started as soon as you no longer need it, also after
a failed test. A running one keeps using CPU, memory and, with `--gpu`, the GPU.

```sh
python sandbox.py list          # what exists
python sandbox.py down one      # remove it and everything it wrote
python sandbox.py clean         # delete builds that no sandbox is using
```

Take screenshots and logs first: `down` deletes them with the sandbox. Only take
down your own sandboxes. Imported game data is shared, so leave it in place;
`forget NAME` removes it when nobody uses it any more.

## Limits

- Rendering is done on the CPU (Mesa), so frame rates say nothing about speed.
  `--gpu` (client mode, Docker Desktop with WSL2) draws on the host GPU instead.
  `python sandbox.py logs NAME` shows the renderer in use on the `GL_RENDERER` line.
- The iocod build is the Linux one. It does not test the Windows build.
- Two sandboxes cannot reach each other yet: they have no shared network.
