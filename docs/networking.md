# Networking

## What is added
- **Protocol 72:** 32-bit fragment offsets (`code/qcommon/net_chan.c`), 128 KB messages, loopback queue 128, 12-bit entity numbers. Not gated; builds on 71 cannot connect.
- **CoD1 legacy protocol 6** keeps its wire format. Parsing is partial: entity baselines stop with an error. Retail network compatibility is not a goal.

## Gaps
- `usercmd` buttons are sent as 16 bits (`msg.c` ~667), but melee, sights and lean are bits 16 to 19. The server cannot receive them.
- `leanf`, `jumpTime`, `landTime`, `shellshockTime` and the other new player state fields are not in `msg.c`, so clients can only predict them.

## Not tested
More than one client, the legacy protocol against a retail server, old demos.

## UO needs

- **Met:** protocol 72 exists for UO: `mp_foy` `dm` sends a gamestate of about 63 KB.
- **Unknown:** what vehicles will need to send, and the size on larger maps or other gametypes.
