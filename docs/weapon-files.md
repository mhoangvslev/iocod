# Weapon files

Every attribute the stock UO game reads from a weapon file (`weapons/sp`, `weapons/mp`), and what iocod does with it. The list and its order come from the field table in the stock game module (293 rows, each a name, an offset and a type), so it includes a few that no stock file sets.

- **Parsed / used**: whether iocod's `BG_ParseWeaponDef` keeps the value, and whether other iocod code reads it. "Used" only means read somewhere, not that the behaviour matches. `tests/test_weapon_docs.py` keeps both columns and the totals right. `tests/test_weapon_docs.py` keeps both columns and the totals right.
- **Stock readers**: found by searching the stock game and client modules for the field's offset. Treat it as a lead for where to look, not as proof: a common offset can match unrelated code. `weapon state`, `reload`, `aim` and `sprint` are the shared movement code, by address range; `game` and `client` are the rest of each module. The first fields have offsets too small to search for this way.

iocod also reads `playerAnimType`, which is not in that table.

Totals: 293 attributes, 216 parsed, 186 used.

| Attribute | Parsed | Used | Stock readers |
|---|---|---|---|
| `displayName` | yes | yes | not located |
| `AIOverlayDescription` |  |  | not located |
| `modeName` | yes |  | not located |
| `gunModel` | yes | yes | not located |
| `handModel` | yes | yes | not located |
| `idleAnim` | yes | yes | not located |
| `emptyIdleAnim` | yes | yes | not located |
| `fireAnim` | yes | yes | not located |
| `holdFireAnim` | yes | yes | not located |
| `lastShotAnim` | yes | yes | not located |
| `rechamberAnim` | yes | yes | not located |
| `meleeAnim` | yes | yes | not located |
| `reloadAnim` | yes | yes | not located |
| `reloadEmptyAnim` | yes | yes | not located |
| `reloadStartAnim` | yes | yes | not located |
| `reloadEndAnim` | yes | yes | not located |
| `raiseAnim` | yes | yes | not located |
| `dropAnim` | yes | yes | not located |
| `altRaiseAnim` | yes | yes | not located |
| `altDropAnim` | yes | yes | not located |
| `adsFireAnim` | yes | yes | not located |
| `adsLastShotAnim` | yes | yes | not located |
| `adsRechamberAnim` | yes | yes | not located |
| `lmgDeployedAnim` | yes | yes | not located |
| `lmgDeployAnim` | yes | yes | not located |
| `lmgBreakdownAnim` | yes | yes | not located |
| `adsDeployedAnim` |  |  | not located |
| `adsDeployAnim` |  |  | not located |
| `adsBreakdownAnim` |  |  | not located |
| `adsUpAnim` | yes | yes | not located |
| `adsDownAnim` | yes | yes | not located |
| `script` |  |  | none found |
| `weaponType` | yes | yes | not located |
| `weaponClass` | yes | yes | weapon state, reload, aim, sprint, shared, game, client |
| `weaponSlot` | yes | yes | weapon state, reload, aim, sprint, shared, game, client |
| `slotStackable` |  |  | weapon state, reload, aim, sprint, shared, game, client |
| `ammoType` |  |  | shared, game, client |
| `viewFlashEffect` | yes | yes | shared, game, client |
| `worldFlashEffect` | yes | yes | sprint, shared, game, client |
| `pickupSound` |  |  | shared, game, client |
| `ammoPickupSound` |  |  | shared, game, client |
| `projectileSound` |  |  | shared, game, client |
| `pullbackSound` |  |  | weapon state, shared, game, client |
| `fireSound` | yes | yes | shared, game, client |
| `loopFireSound` | yes | yes | shared, game, client |
| `stopFireSound` | yes | yes | shared, game, client |
| `fireEchoSound` |  |  | shared, game, client |
| `lastShotSound` | yes | yes | shared, game, client |
| `rechamberSound` | yes | yes | shared, game, client |
| `reloadSound` | yes | yes | shared, game, client |
| `reloadEmptySound` | yes | yes | weapon state, shared, game, client |
| `reloadStartSound` | yes | yes | shared, game, client |
| `reloadEndSound` | yes | yes | shared, game, client |
| `raiseSound` | yes | yes | weapon state, reload, aim, sprint, shared, game, client |
| `altSwitchSound` |  |  | weapon state, reload, aim, sprint, shared, game, client |
| `putawaySound` | yes | yes | aim, shared, game, client |
| `deploySound` | yes | yes | weapon state, reload, aim, shared, game, client |
| `breakdownSound` | yes | yes | weapon state, reload, aim, shared, game, client |
| `noteTrackSoundA` |  |  | weapon state, shared, game, client |
| `noteTrackSoundB` |  |  | weapon state, aim, sprint, shared, game, client |
| `noteTrackSoundC` |  |  | weapon state, shared, game, client |
| `noteTrackSoundD` |  |  | weapon state, sprint, shared, game, client |
| `projectileSoundBlend1` |  |  | weapon state, aim, sprint, shared, game, client |
| `projectileSoundBlend2` |  |  | aim, shared, game, client |
| `shellEjectEffect` |  |  | reload, aim, shared, game, client |
| `lastShotEjectEffect` |  |  | aim, shared, game, client |
| `reticleCenter` | yes | yes | aim, shared, game, client |
| `reticleSide` | yes | yes | aim, shared, game, client |
| `reticleCenterSize` | yes | yes | aim, shared, game, client |
| `reticleSideSize` | yes | yes | aim, shared, game, client |
| `reticleMinOfs` | yes | yes | reload, game, client |
| `sprintMoveF` |  |  | shared, game, client |
| `sprintMoveR` |  |  | shared, game, client |
| `sprintMoveU` |  |  | shared, game, client |
| `sprintRotP` |  |  | weapon state, game, client |
| `sprintRotY` |  |  | weapon state, shared, game, client |
| `sprintRotR` |  |  | weapon state, game, client |
| `standMoveF` | yes | yes | game, client |
| `standMoveR` | yes | yes | game, client |
| `standMoveU` | yes | yes | game, client |
| `standRotP` | yes |  | weapon state, game, client |
| `standRotY` | yes |  | weapon state, shared, game, client |
| `standRotR` | yes |  | weapon state, game, client |
| `duckedOfsF` | yes | yes | game, client |
| `duckedOfsR` | yes | yes | game, client |
| `duckedOfsU` | yes | yes | game, client |
| `duckedMoveF` | yes | yes | game, client |
| `duckedMoveR` | yes | yes | game, client |
| `duckedMoveU` | yes | yes | game, client |
| `duckedRotP` | yes |  | weapon state, game, client |
| `duckedRotY` | yes |  | weapon state, game, client |
| `duckedRotR` | yes |  | weapon state, game, client |
| `proneOfsF` | yes | yes | game, client |
| `proneOfsR` | yes | yes | game, client |
| `proneOfsU` | yes | yes | game, client |
| `proneMoveF` | yes |  | client |
| `proneMoveR` | yes |  | shared, game, client |
| `proneMoveU` | yes |  | game, client |
| `proneRotP` | yes |  | weapon state, game, client |
| `proneRotY` | yes |  | weapon state, game, client |
| `proneRotR` | yes |  | weapon state, game, client |
| `posMoveRate` | yes |  | game, client |
| `posProneMoveRate` | yes |  | game, client |
| `sprintMoveMinSpeed` |  |  | game, client |
| `standMoveMinSpeed` | yes | yes | game, client |
| `duckedMoveMinSpeed` | yes | yes | game, client |
| `proneMoveMinSpeed` | yes | yes | game, client |
| `posRotRate` | yes |  | weapon state, game, client |
| `posProneRotRate` | yes |  | weapon state, game, client |
| `standRotMinSpeed` | yes |  | weapon state, game, client |
| `duckedRotMinSpeed` | yes |  | weapon state, game, client |
| `proneRotMinSpeed` | yes |  | weapon state, game, client |
| `radiantName` | yes |  | game |
| `worldModel` | yes | yes | game, client |
| `pickupModel` |  |  | game, client |
| `attachModel` |  |  | game, client |
| `hudIcon` | yes |  | game, client |
| `modeIcon` | yes |  | game, client |
| `ammoIcon` | yes | yes | game, client |
| `startAmmo` | yes | yes | game, client |
| `ammoName` | yes |  | game, client |
| `clipName` | yes |  | game, client |
| `maxAmmo` | yes | yes | game, client |
| `clipSize` | yes | yes | game, client |
| `sharedAmmoCapName` |  |  | game, client |
| `sharedAmmoCap` |  |  | game, client |
| `damage` | yes | yes | shared, game, client |
| `meleeDamage` | yes | yes | weapon state, game, client |
| `damageInnerRadius` | yes | yes | game, client |
| `damageOuterRadius` | yes | yes | shared, game, client |
| `minDamagePercent` | yes | yes | game, client |
| `fireDelay` | yes | yes | reload, game, client |
| `meleeDelay` | yes | yes | weapon state, game, client |
| `fireTime` | yes | yes | weapon state, reload, game, client |
| `rechamberTime` | yes | yes | reload, game, client |
| `rechamberBoltTime` |  |  | reload, game, client |
| `holdFireTime` | yes | yes | reload, game, client |
| `meleeTime` | yes | yes | weapon state, game, client |
| `reloadTime` | yes | yes | reload, game, client |
| `reloadEmptyTime` | yes | yes | reload, game, client |
| `reloadAddTime` | yes | yes | reload, game, client |
| `reloadStartTime` | yes | yes | reload, game, client |
| `reloadStartAddTime` | yes | yes | reload, game, client |
| `reloadEndTime` | yes | yes | reload, game, client |
| `dropTime` | yes | yes | reload, game, client |
| `raiseTime` | yes | yes | reload, game, client |
| `altDropTime` | yes |  | reload, game, client |
| `altRaiseTime` | yes |  | reload, game, client |
| `fuseTime` | yes | yes | weapon state, reload, shared, game, client |
| `moveSpeedScale` | yes | yes | shared, game, client |
| `idleCrouchFactor` | yes | yes | weapon state, game, client |
| `idleProneFactor` | yes | yes | weapon state, game, client |
| `gunMaxPitch` | yes | yes | weapon state, game, client |
| `gunMaxYaw` | yes | yes | weapon state, game, client |
| `swayMaxAngle` | yes | yes | weapon state, game, client |
| `swayLerpSpeed` | yes | yes | weapon state, game, client |
| `swayPitchScale` | yes | yes | weapon state, game, client |
| `swayYawScale` | yes | yes | weapon state, game, client |
| `swayHorizScale` | yes | yes | weapon state, game, client |
| `swayVertScale` | yes | yes | weapon state, game, client |
| `swayShellShockScale` |  |  | game, client |
| `adsSwayMaxAngle` | yes | yes | weapon state, game, client |
| `adsSwayLerpSpeed` | yes | yes | weapon state, game, client |
| `adsSwayPitchScale` | yes | yes | weapon state, game, client |
| `adsSwayYawScale` | yes | yes | weapon state, game, client |
| `adsSwayHorizScale` | yes | yes | weapon state, game, client |
| `adsSwayVertScale` | yes | yes | weapon state, game, client |
| `rifleBullet` | yes | yes | game, client |
| `twoHanded` |  |  | game |
| `semiAuto` | yes | yes | reload, game, client |
| `boltAction` | yes | yes | reload, game, client |
| `aimDownSight` | yes | yes | weapon state, aim, shared, game, client |
| `rechamberWhileAds` | yes | yes | aim, game, client |
| `adsViewErrorMin` |  |  | game, client |
| `adsViewErrorMax` |  |  | game, client |
| `clipOnly` | yes | yes | reload, aim, shared, game, client |
| `cookOffHold` | yes | yes | weapon state, reload, shared, game, client |
| `cloth` |  |  | game, client |
| `wideListIcon` |  |  | game, client |
| `adsFire` |  |  | weapon state, reload, aim, game, client |
| `doNotDrop` |  |  | game |
| `killIcon` |  |  | game, client |
| `wideKillIcon` |  |  | game, client |
| `noPartialReload` | yes | yes | reload, game, client |
| `segmentedReload` | yes | yes | reload, aim, game, client |
| `reloadAmmoAdd` | yes | yes | reload, game, client |
| `reloadStartAdd` | yes | yes | reload, game, client |
| `altWeapon` |  |  | game |
| `dropAmmoMin` | yes |  | game |
| `dropAmmoMax` | yes |  | game |
| `takedamage` |  |  | game, client |
| `vehiclescale` |  |  | game |
| `explosionRadius` | yes | yes | game |
| `explosionInnerDamage` | yes | yes | weapon state, game, client |
| `explosionOuterDamage` | yes | yes | shared, game, client |
| `projectileSpeed` | yes | yes | shared, game, client |
| `projectileSpeedUp` | yes | yes | game |
| `projectileModel` | yes | yes | game, client |
| `projExplosionType` | yes | yes | game, client |
| `projExplosionEffect` | yes | yes | game, client |
| `projExplosionSound` | yes | yes | game, client |
| `projImpactExplode` |  |  | game, client |
| `projTrailEffect` |  |  | shared, client |
| `projectileDLight` |  |  | shared, client |
| `projectileRed` |  |  | shared, game, client |
| `projectileGreen` |  |  | shared, client |
| `projectileBlue` |  |  | game |
| `projectileRadius` |  |  | game |
| `projectileCount` |  |  | game |
| `projectileDelay` |  |  | game, client |
| `projectileSpacingMin` |  |  | game, client |
| `projectileSpacingMax` |  |  | shared, game, client |
| `adsTransInTime` | yes | yes | reload, game, client |
| `adsTransOutTime` | yes | yes | reload, game, client |
| `adsIdleAmount` | yes | yes | weapon state, game, client |
| `adsZoomFov` | yes | yes | game, client |
| `adsZoomInFrac` | yes | yes | game, client |
| `adsZoomOutFrac` | yes | yes | game, client |
| `adsOverlayShader` | yes | yes | game, client |
| `adsOverlayReticle` | yes | yes | weapon state, game, client |
| `adsOverlayWidth` |  |  | game, client |
| `adsOverlayHeight` |  |  | game, client |
| `adsBobFactor` | yes | yes | weapon state, game, client |
| `adsViewBobMult` | yes |  | weapon state, game, client |
| `adsAimPitch` | yes | yes | weapon state, game, client |
| `adsCrosshairInFrac` | yes | yes | game, client |
| `adsCrosshairOutFrac` | yes | yes | game, client |
| `adsSensitivity` |  |  | game, client |
| `adsReloadTransTime` |  |  | aim, game, client |
| `adsTransBlendTime` |  |  | client |
| `adsGunKickPitchMin` | yes | yes | weapon state, game, client |
| `adsGunKickPitchMax` | yes | yes | weapon state, game, client |
| `adsGunKickYawMin` | yes | yes | weapon state, game, client |
| `adsGunKickYawMax` | yes | yes | weapon state, shared, client |
| `adsGunKickAccel` | yes | yes | weapon state, shared, client |
| `adsGunKickSpeedMax` | yes | yes | weapon state, shared, client |
| `adsGunKickSpeedDecay` | yes | yes | weapon state, shared, game, client |
| `adsGunKickStaticDecay` | yes | yes | weapon state, game, client |
| `adsViewKickPitchMin` | yes | yes | weapon state, shared, game, client |
| `adsViewKickPitchMax` | yes | yes | weapon state, shared, game, client |
| `adsViewKickYawMin` | yes | yes | weapon state, shared, client |
| `adsViewKickYawMax` | yes | yes | weapon state, shared, game, client |
| `adsViewKickCenterSpeed` | yes | yes | shared, game, client |
| `adsSpread` | yes | yes | aim, game, client |
| `adsSpreadDucked` | yes | yes | aim, shared, game, client |
| `adsSpreadProne` | yes | yes | aim, shared, game, client |
| `hipSpreadStandMin` | yes | yes | aim, game, client |
| `hipSpreadDuckedMin` | yes | yes | aim, game, client |
| `hipSpreadProneMin` | yes | yes | aim, client |
| `hipSpreadMax` | yes | yes | game, client |
| `hipSpreadDecayRate` | yes | yes | reload, game, client |
| `hipSpreadFireAdd` | yes | yes | weapon state, game, client |
| `hipSpreadTurnAdd` | yes | yes | reload, game, client |
| `hipSpreadMoveAdd` | yes | yes | reload, game, client |
| `hipSpreadDuckedDecay` | yes | yes | reload, game, client |
| `hipSpreadProneDecay` | yes | yes | reload, game, client |
| `hipReticleSidePos` |  |  | game, client |
| `hipIdleAmount` | yes | yes | weapon state, game, client |
| `hipGunKickPitchMin` | yes | yes | weapon state, game, client |
| `hipGunKickPitchMax` | yes | yes | weapon state, game, client |
| `hipGunKickYawMin` | yes | yes | weapon state, game, client |
| `hipGunKickYawMax` | yes | yes | weapon state, game, client |
| `hipGunKickAccel` | yes | yes | weapon state, client |
| `hipGunKickSpeedMax` | yes | yes | weapon state, game, client |
| `hipGunKickSpeedDecay` | yes | yes | weapon state, game, client |
| `hipGunKickStaticDecay` | yes | yes | weapon state, client |
| `hipViewKickPitchMin` | yes | yes | weapon state, game, client |
| `hipViewKickPitchMax` | yes | yes | weapon state, client |
| `hipViewKickYawMin` | yes | yes | weapon state, client |
| `hipViewKickYawMax` | yes | yes | weapon state, game, client |
| `hipViewKickCenterSpeed` | yes | yes | client |
| `leftArc` | yes | yes | game |
| `rightArc` | yes | yes | game |
| `topArc` | yes | yes | game |
| `bottomArc` | yes | yes | game |
| `accuracy` |  |  | none found |
| `vertTurnSpeed` |  |  | game |
| `horTurnSpeed` |  |  | game, client |
| `convergenceTime` |  |  | none found |
| `maxRange` |  |  | none found |
| `animHorRotateInc` |  |  | game, client |
| `playerPositionDist` |  |  | shared, client |
| `stance` | yes | yes | shared, game, client |
| `useHintString` | yes | yes | game |
| `turret_fov` |  |  | game, client |
| `minSpread` |  |  | aim, game, client |
| `maxSpread` |  |  | game, client |
| `horizViewJitter` |  |  | client |
| `vertViewJitter` |  |  | shared, client |
| `fireHeat` | yes | yes | game |
| `cooldownRate` | yes | yes | game |
| `aiEffectiveRange` |  |  | none found |
| `aiMissRange` |  |  | shared, game, client |

## What stock does with the attributes iocod does not act on

Read from the code of the stock UO multiplayer modules and the stock multiplayer weapon files (single player spot-checked). Nothing here was measured in the running game. "Used" in the table above does not mean ported: check behaviour against the stock module before relying on a row.

### Multiplayer infantry, most noticeable first

| Attributes | Stock behaviour |
|---|---|
| `viewFlashEffect`, `worldFlashEffect` | Muzzle flash in the view and in the world. |
| `altWeapon`, `altRaiseTime`, `altDropTime`, `altSwitchSound`, `modeName`, `modeIcon` | The fire mode key switches to `altWeapon` (BAR, FG42), timed by the `alt*Time` values. |
| `proneMove*`, `proneRot*`, `sprintMove*`, `*MinSpeed`, `pos*Rate` | The held gun moves and turns when prone or sprinting. Sprint: offset × clamp((speed − `sprintMoveMinSpeed`) / (top speed − it), 0, 1). The offset eases to its target by rate × difference each second (`posProne*` when prone). No MP file sets the stand, crouch or sprint rotations. |
| `shellEjectEffect` | Played at `tag_brass` on each shot. |
| `projectileModel`, `projTrailEffect`, `projExplosionSound`, `projectileSound`, `projectileDLight`, `cloth` | Rocket and grenade model, trail, sounds and light; `cloth` gives the satchel a soft bounce sound. |
| `adsViewBobMult`, `adsOverlayWidth/Height` | View bob while moving on the sights; the size of a scope's picture in 640×480 units. |
| `displayName`, `hudIcon`, `wideListIcon`, `killIcon`, `wideKillIcon` | Names and icons on the HUD and in obituaries; `wide*` doubles the width. |
| `ammoName`, `clipName`, `sharedAmmoCap`, `sharedAmmoCapName` | Weapons of one name share reserve or magazine; a cap across a group (grenades: 3). |
| `pullbackSound`, `pickupSound`, `ammoPickupSound` | Grenade pin or satchel cord, and pickups. |
| `adsFire`, `adsReloadTransTime` | A Panzerfaust fired from the hip raises first; the sights come back for the last part of a reload. |
| `dropAmmoMin/Max`, `doNotDrop`, `pickupModel`, `attachModel`, `radiantName` | What a dropped or placed weapon holds and looks like; the flamethrower's tank; the classname maps use. |
| `adsViewErrorMin/Max`, `rechamberBoltTime`, `swayShellShockScale` | A random view offset each time the FG42's scope appears; a delay within the bolt cycle; stronger sway when shell shocked. |
| `ammoType`, `projectile{Count,Radius,Delay,SpacingMin,SpacingMax}`, `adsDeploy*`, `adsBreakdownAnim` | Tracer odds by class; the artillery binoculars. |

### Not for multiplayer infantry

- **Turrets and vehicles:** `leftArc`, `rightArc`, `topArc`, `bottomArc`, `vertTurnSpeed`, `horTurnSpeed`, `animHorRotateInc`, `stance`, `useHintString`, `turret_fov`, `minSpread`, `maxSpread`, `fireHeat`, `cooldownRate`, `vehiclescale`, `projectileSoundBlend1/2`.
- **Single player and AI:** `accuracy`, `convergenceTime`, `maxRange`, `aiEffectiveRange`, `aiMissRange`, `twoHanded`, `slotStackable`, `script`, `AIOverlayDescription`, `projImpactExplode`.
- **No effect in stock, or set by no MP file:** `adsSensitivity`, `adsTransBlendTime`, `playerPositionDist`, `projectileRed/Green/Blue`, `takedamage`, `fireEchoSound`, `noteTrackSoundA-D`, `lastShotEjectEffect`, `hipReticleSidePos`, `horizViewJitter`, `vertViewJitter`.
