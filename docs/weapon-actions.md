# Weapon actions

Everything the stock United Offensive multiplayer game does for each thing a player does with a weapon, and where iocod stands. Read from the code of the retail modules, the weapon files, the sound aliases and `mp/playeranim.script`; not watched in the running game. "Done" means written in iocod, not compared side by side with stock.

"Others" are players nearby: they hear a weapon sound from the player. Weapon effects (`.efx`), and what others see of a soldier (animation, world weapon, tracers), are listed here only where they belong to an action.

| Action | Stock | iocod lacks |
|---|---|---|
| Fire | `fireSound`, `lastShotSound`; view and world muzzle flash; `shellEjectEffect` on `tag_brass` (`lastShotEjectEffect` for the last); `adsFireAnim` / `adsLastShotAnim` when more than 0.75 up; bullet impact effect and sound by surface; tracers; torso animation by weapon | shell ejection, tracers of others |
| Bolt | `rechamberSound`; `rechamberAnim` or `adsRechamberAnim`; the case leaves after `rechamberBoltTime`; a cut bolt is worked again; no third-person animation | the case itself |
| Reload | `reloadSound`, `reloadEmptySound`, `reloadStartSound`, `reloadEndSound`; sights drop until `adsReloadTransTime` before the end; one third-person animation by weapon | done |
| Melee | `melee_swing_large` or `_small`, `melee_hit`; nothing on a wall | done |
| Raise, put away | `raiseSound` and `putawaySound` (default `weap_raise`, silent `weap_putaway`); a pull-out pose for others | pull-out pose |
| Sights | overlay sized `adsOverlayWidth`×`Height`, shown in the last `adsZoomInFrac`; no sound; others see ads poses and hear walking steps | overlay size and timing not checked |
| Fire mode | `altSwitchSound`, `altDropAnim`, `altRaiseAnim`; sound only for others | others hearing it (needs an event) |
| Grenade, satchel | `pullbackSound` and `holdFireAnim`; cooking plays `us_grenade_lever` and pulses the crosshair; bounce (a satchel, `cloth 1`, plays `satchel_bounce`) and explosion by surface (`grenade_explode_*`, the satchel `rocket_explode_*`, the smoke its own `projExplosionSound`, falling back to `_default`); the RGD-33 and Stielhandgranate have no pin sound; `projectileModel`; 3 grenades and 3 smokes shared | crosshair pulse |
| Rocket, Panzerfaust | projectile model, trail, light, `projectileSound` (silent in stock's files), gone after 15 s; the Panzerfaust's next weapon comes up with no put away | trail, light (the model is drawn) |
| Dry trigger | `player_out_of_ammo` every 500 ms while held, then a switch | done |
| Bullets passing | `whizby` at the closest point of a path within 140 units of the view | done in the soldier work (tracers and whizby), not in this stack |
| Picking up | see [weapons-and-damage.md](weapons-and-damage.md#picking-up): prompt with icon, `pickupSound`, `ammoPickupSound`, "Picked up ammo for..." messages | other hints (health, doors, ladders), the health message |
| 1P animation notes | `noteTrackSoundA` to `D` play the file's fields of those names | all of it (no stock multiplayer file sets them) |

Stock has no indicator for a nearby grenade and no throwing one back, as far as a search of both modules shows.
