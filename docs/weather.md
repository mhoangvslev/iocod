# Weather

Snow can come over a running map and go again. Rain is not built. Nothing like this is in the stock
multiplayer game.

## Turning it on
- Server console: `set g_weather snow` or `set g_weather clear`. It takes `g_weatherTime` seconds
  (30) to come or go; set before the map loads, the map starts that way.
- Map script: `setWeather("snow", seconds)` or `setWeather("clear", seconds)`.

The server puts `"<from> <to> <start> <duration>"` in `CS_WEATHER` (`code/qcommon/bg_weather.h`,
`tests/test_weather.c`), so late joiners see the same amount of snow as everyone else.

## What changes
| Part | How | Renderer |
|---|---|---|
| fog | the map's fog moves toward a grey fog from 300 to 5000 units | both |
| sky | a flat grey laid over the map's sky; no sun flare past half | OpenGL |
| falling snow | up to 2000 flakes (`snow/snow_flake_a` to `c`) in a box about the eye, drawn where they can see the sky | both |
| wind | the stock alias `ambient_mp_hurtgen` replaces the map's ambient sound | both |
| light | sun down to 12%, sky an even grey | ray tracing |
| snow cover | `textures/belgium/ground/snow@1024lightfill.dds` on faces that look up and see the sky, in patches that grow | ray tracing |

Without `r_rayTracing` the ground stays as the map's baked lighting has it, sunny shadows and all.

The snow cover is worked out for each pixel in `rt_world.comp` (`snowOn`): one ray straight up
keeps roofs covered and floors indoors bare. Soldiers, vehicles and weapons carry none.

## How retail does weather
Read from the stock files and, for the roof test, the disassembled executable; not run.

- No stock multiplayer map script makes rain or snow. They set fog and ambient sound.
- Single player plays an effect on the player every 0.05 s (`maps/_atmosphere.gsc`,
  `playfxonplayer`), for example `fx/atmosphere/snow_light.efx`.
- Roofs stop it because each particle with `usePhysics` is traced against the world and
  `impactKills` removes it.

## Known gaps
- Rain, lightning, `setwind`, `playloopedfx`, `playfxonplayer`.
- The stock `.efx` snow is not used: iocod's effects do not collide yet.
- No snow on footsteps or bullet impacts, and the trees and grass stay summer ones.
- Bounced light does not yet see the snow, so shade is darker than it would be.
