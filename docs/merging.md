# Merging

A pull request is merged by the owner unless it meets every condition below. Only then may auto-merge be turned on for it. If a condition cannot be checked, it waits for the owner.

## Conditions

1. All platform builds and unit tests pass, with the branch up to date with `main`. GitHub enforces this.
2. The change includes its own test, shown failing before and passing after.
3. The load test passes on `mp_carentan` and `mp_foy` in the sandbox (`misc/load_test.py`, [build-and-test.md](build-and-test.md)), and the result is in the pull request. CI has no game data, so this is the only check against real maps.
4. The scoreboard shows nothing getting worse.

Whoever turns auto-merge on checks 2 to 4 first and says in the pull request what they saw. GitHub does not check them.

## These wait for the owner

- Gameplay feel: movement, weapons and vehicles.
- Visible HUD or rendering changes.
- Network protocol changes.
- New dependencies or licences.
- Changes to CI, to the repository's merge settings or to this rule.
