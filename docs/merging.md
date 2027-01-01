# Merging

A pull request is merged by the owner unless it meets every condition below. Only then may auto-merge be turned on for it. If a condition cannot be checked, it waits for the owner.

## Conditions

1. All platform builds and unit tests that run on pull requests pass, with the branch up to date with `main`. GitHub enforces this. The macOS job is skipped on pull requests (it shows as passed) and runs after the merge, so check the `main` build afterwards. A macOS break there is fixed before the next merge that touches the same code.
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

## How to merge

Squash. Auto-merge is turned on with the squash method (`-f merge_method=squash`). The exception is a merge that brings in upstream history, which keeps a merge commit and waits for the owner.

### Stacked pull requests

A pull request built on another branch does not get auto-merge while its base is not `main`. After the lower one is squash-merged, `main` holds its changes as one new commit that the upper branch does not know about:

1. Change the upper pull request's base to `main` before deleting the lower branch.
2. Run `git rebase --onto origin/main <last commit of the lower branch> <upper branch>`, so only the upper commits remain. This rewrites the branch, so only its author does it.
3. Check the diff, then run the conditions again.
