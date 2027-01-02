# One UI API for more than one UI

The goal is a game that looks and behaves as retail does by default, with code that lets another UI (for example one built on RmlUi, not a dependency today) take over one screen at a time. Both the stock menu code and any other UI sit on the same API. Neither reads the other's data, and the network protocol and the server scripts do not change.

**Status:** the screen router and the first part of the player state exist. The rest is a plan and may change.

## Shape

The API lives in the client, because that is the one place the `ui` module, the `cgame` module and an optional built-in UI can all reach. The modules use syscalls; a built-in UI would call the same functions directly.

| Part | Carries | Today |
|---|---|---|
| State | what is read every frame about the local player | `hudState_t` (`qcommon/bg_hud_state.h`): health and ammo |
| Lists | rows that change now and then, each with a revision number so a reader knows when to redraw | in `cgame` and `ui` globals |
| Events | things that happen once, each with a sequence number | server commands parsed by `cgame` |
| Actions | everything a UI may ask the game to do | `uiScript` names inside `ui_main.c`, console commands |
| Screens | drawing and input | `client/cl_screen_router.c`: draw and keys, every stock menu |

### State

- Ammo, clip-only flag, health (done); then weapon name, fire mode icon, stance, sprint fatigue, view yaw and map north, the use prompt, the vehicle seat and its angles, the spectated player.
- Values only. The 640 x 480 layout, text baselines, `ownerdraw` ids (United Offensive numbers them differently) and `cvarTest` conditions belong to the stock drawer and stay out of the API.

### Lists and events

- Lists: script HUD elements, scoreboard rows, objectives, vote, and the server, map, player and mod lists that menus show through feeders.
- Events: open or close a menu, hint, kill, chat and bold messages, damage, shellshock.
- `cgame` already parses these from server commands and configstrings. It publishes the result to the client; the parsing does not move.

### Actions

- Reply to a script menu, run a console command, set a cvar, bind a key, select a list row.
- Named actions for what menu scripts do: refresh, sort, filter and join servers, favourites, start a server, votes, mods, CD key, video and sound restarts, quit.
- The logic moves out of `ui_main.c` into these functions, and the stock `uiScript` names call them. This is the largest part of the work.

### Screens

A screen is a stock menu, by the name in its `menuDef` (`main`, `ingame`, `team_americangerman`, `weaponinfo`, `Health`, ...), or `scoreboard`. It has no `.menu` ending. An override registers for a name, and the router asks it before stock does anything visible with that screen; if there is none, or it returns false, stock carries on. Nothing registers one yet.

The switch is in `ui/ui_shared.c`, which draws every menu and gives it its keys, in both the `ui` and `cgame` modules. So it covers menus however they are opened (a script, Esc, another menu, a mod), HUD menus included.

- **Draw:** asked each frame the menu would be painted. There are no open and close calls to keep in step: a screen is up while it is asked to draw.
- **Keys:** asked for each key, mouse buttons included, that the menu would get.
- Stock still keeps which menus are open and focused, and still runs their `onOpen`, `onClose` scripts.

Not covered yet:

- Mouse movement: stock hover still runs on the hidden items, so their sounds and `mouseEnter` scripts can fire.
- Text fields and key binding that stock is already editing.
- What is drawn outside menus: the scoreboard's keys, the text over the connect screen, the loading screen, console and chat input, reticle, scope, use prompt and script HUD elements.

## Order

Each step leaves the stock screens as they were.

1. Router for every stock menu, health and ammo.
2. The rest of the player state.
3. Mouse movement, and what is drawn outside menus.
4. Actions, starting with script menu replies.
5. Lists and events.
6. A second UI. This adds a dependency, which needs the owner's approval ([merging.md](merging.md)).
