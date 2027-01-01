# AI, navigation and skeletons

The plan for bots (MP) and soldiers (SP). Of the AI itself only the interface below is built, plus the server-side posing of multiplayer players described under Skeleton. See [single-player.md](single-player.md) for the order of work.

## Decisions
- **One AI module for SP and MP (maintainer, 2027-01-01).** Bots and soldiers share behaviour and animations, with a navigation mesh and Jolt, neither of which retail has.
- **One skeleton (maintainer, 2027-01-01).** An animation made for one mode should play on the other.
- **Retail soldier behaviour first, then trees (maintainer, 2027-01-01).** Soldiers first run the stock `animscripts`; equivalent XML behaviour trees are then produced from that behaviour.
- **Navigation mesh code (maintainer, 2027-01-01).** The maintainer offers their own navigation mesh code under GPL-2.0-or-later.

## Proposed design
Not decided yet.

- A server-side core for sight, pathing, movement and shooting. Bots take goals from the gametype, soldiers from mission scripts.
- AI produces the same movement input as a player, so both move under the same physics. Animation drives movement only for vaults and scripted moments.
- The module is C++ behind a C interface, and no exception crosses it.
- A Recast/Detour mesh built from the engine's own collision, so that it matches what physics sees. Generate it when a map is first loaded and cache it; commit no mesh. Use Detour's tile cache for what moves or breaks (doors, bunkers, wrecks).
- Keep the retail path and cover nodes beside the mesh, because mission scripts refer to them. MP maps have none, so cover points there have to be generated, possibly seeded from SP nodes where two maps share geometry.
- Behaviour trees with [BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP) (MIT, C++17, XML trees loaded at run time). The tree decides what to do; seeing, pathing and aiming stay in ordinary code. Before adopting it: build it on every CI platform, with the editor connection, SQLite logging, tools and examples off, and time 64 agents on one map.
- Recast/Detour (zlib licence) and BehaviorTree.CPP are new dependencies and need the maintainer's approval.

## Interface
`code/game/g_ai.h` is the C interface between the game and the AI module (`tests/test_ai.c`).

- **In:** a goal per agent (`G_AI_SetGoal`) and, each frame, the actor's body (`G_AI_Think`).
- **Out:** the angles, moves and buttons of a `usercmd_t`, as a player would send, plus whether the goal is idle, busy or done. The caller sets `serverTime` and `weapon`.
- An agent is any number below `MAX_GENTITIES`, so soldiers that are not clients can use it.
- The header holds no game internals and no exception may cross it, so the code behind it can become C++.

Two goals exist: walk to a point and face a point. Both are carried out directly, in a straight line, with no pathfinding, sight or combat, so a walk that runs into something stays busy until the goal is dropped. `testclient <n> walk <x> <y>` drives a server-side player through it. Goal types for targets, cover or scripted actions, and what the agent sees of the world, are added with the behaviour that needs them.

## Retail soldier behaviour
SP behaviour is written in the stock `animscripts`. It is carried over in two steps:

1. **Run the stock `animscripts`** as retail does. This gives the reference to compare against. They do not run yet ([single-player.md](single-player.md#what-iocod-has-today)).
2. **Produce equivalent XML behaviour trees**, on the shared module, so that bots can use the behaviour too. A tree replaces a script once the same scenario gives the same behaviour under both.

The stock scripts are game data and this repository is public: commit no copy of them. How to produce the trees without carrying over their text (written from observed behaviour, or converted on the player's machine from their own files) is open.

## References
- [Unvanquished](https://github.com/Unvanquished/Unvanquished): Recast mesh generation inside the game (`src/shared/navgen`, GPL-2.0-or-later headers), tile cache, behaviour trees as text files. Its engine, Daemon, does not hold the bot code.
- [Omni-bot](https://github.com/jswigart/omni-bot): one bot core with a thin interface per game, map goals, sensory memory. For the design only: its license file holds a title and no terms.

## Skeleton
Measured on the stock player and soldier models on 2027-01-01, from bone names, parents and bind positions in `xmodelparts`. Rest rotations were not compared.

- The usual SP body has 73 bones. The MP player bodies have 80: the same names plus `torso_stabilizer`, `back_low`, `back_mid`, `back_up`, `pelvis`, `neck` and `head`, placed between the shared bones. Some SP characters have other variants (56, 58, 59 and 74 bones).
- 177 of 265 MP body animations key `torso_stabilizer`; no SP body animation does. Animations bind to bones by name.

Proposed: use the MP skeleton for both, adding the seven bones to SP bodies when they load, without changing any asset. SP animations are expected to play unchanged, since the added bones stay at rest. This has not been tried.

The game module poses multiplayer players for bullet hits ([weapons-and-damage.md](weapons-and-damage.md#bullets-against-players)), with the model and animation reading it shares with the renderer (`qcommon/xmodel_file.c`, `xanim_file.c`). AI will need the same for single player bodies.
