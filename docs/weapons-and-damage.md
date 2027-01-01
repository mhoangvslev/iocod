# Weapons and damage

Standalone builds only, unless noted.

## Weapons
- Definitions: `code/qcommon/bg_weapon_cod1.c` reads `weapons/sp`, then `weapons/mp`; unknown keys are ignored.
- Server fire: `code/game/g_weapon_cod1.c` (hitscan, grenade, rocket, melee). Slots, pickup and drop are there too.
- Quake 3 ammo, default weapons, grapple, plasma and BFG are removed.
- Client weapon state is in [client-and-hud.md](client-and-hud.md). The server trusts reload timing within ammo limits.

## Damage
- No armour or knockback. For players the gametype script decides, friendly fire included, and applies the damage with `finishPlayerDamage` ([scripting.md](scripting.md#player-damage)). Other entities are damaged directly and keep the `g_friendlyFire` rule.
- Hit locations (`g_hitloc.c`): 19 slots from `info/mp_lochit_dmgtable`.
- Death: CoD means of death, weapon drop, no gibs, no engine scoring.
- Use key: 128 units, facing dot 0.76.

## Gaps
- Hit location is guessed from impact height for a standing player; no arms or hands, right leg only.
- Explosions appear to be scaled by a hit location taken from the blast height.
- Melee damage is fixed at 150 to 154; the weapon's `meleeDamage` is unused.
- Rocket and grenade speeds are hard-coded.
- `give <weapon>` fills no server slot.
- `g_weapon.c` holds a second fire path that appears unused.

## UO needs

- **Missing:** vehicles and mounted turrets, binoculars, artillery.
- **Unchecked:** whether all UO weapon files parse, since unknown keys are silently ignored, and whether UO damage rules differ.
