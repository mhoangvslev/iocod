# Networking

Script sounds travel as the server command `snd` and `ambientPlay` as `CS_MUSIC`; see [sound.md](sound.md#script-sounds).

## What is added
- **Protocol 74:** 32-bit fragment offsets (`code/qcommon/net_chan.c`), 128 KB messages, loopback queue 128, 12-bit entity numbers. Not gated; builds on older protocols cannot connect.
- **`usercmd` buttons** are sent as 21 bits (`USERCMD_BUTTON_BITS`), so melee, sights, lean and sprint reach the server. `playerState` also carries the sprint flag and fatigue.
- **Shellshock preset:** the server command `shock <preset>` to the shocked player ([client-and-hud.md](client-and-hud.md#shellshock)).
- **Head icons:** `CS_HEADICONS` configstrings and the icon in a player's `generic1` ([client-and-hud.md](client-and-hud.md#head-icons)).
- **Movement state** (lean, jump, landing and shellshock fields of `playerState_t`) is sent in standalone builds so the client can predict it. `tests/test_net_delta.c` covers both.
- **CoD1 legacy protocol 6** keeps its wire format. Parsing is partial: entity baselines stop with an error. Retail network compatibility is not a goal.

- **`CS_CHARACTERS`** configstrings, one per client, say which models a player is drawn with (see [client-and-hud.md](client-and-hud.md)). They count against `MAX_GAMESTATE_CHARS` (16000), roughly 80 characters per player.

## Snapshot size
A snapshot holds at most 256 entities (`MAX_SNAPSHOT_ENTITIES`); the rest are dropped without a warning, in entity number order. Visibility is not read on v59 maps, so every linked entity counts. Static map props and spawn points are therefore kept out (see `rendering.md`). With one `dm` test client, `mp_foy` sends about 123 entities and `mp_ponyri` about 75.

## Gaps
- `movementDir` is sent in 4 bits; see the ladder gap in [movement.md](movement.md).

## Not tested
More than one client, the legacy protocol against a retail server, old demos.

## UO needs

- **Met:** large messages exist for UO: `mp_foy` `dm` sends a gamestate of about 63 KB.
- **Unknown:** what vehicles will need to send, and the size on larger maps or other gametypes.
