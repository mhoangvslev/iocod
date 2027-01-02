# Merging

Pull requests are merged without asking the owner when they meet every condition below. One session does the merging, one stack at a time, so that stacks do not keep making each other rebase. A condition that cannot be checked is not met: the pull request waits.

## Conditions

1. The Linux and Windows MSVC builds and unit tests pass, with the branch up to date with `main`. GitHub enforces this. The other platforms build only after the merge ([build-and-test.md](build-and-test.md#platforms)).
2. The change includes its own test, shown failing before and passing after.
3. The load test passes on `mp_carentan` and `mp_foy` in the sandbox (`misc/load_test.py`, [build-and-test.md](build-and-test.md)), and the result is in the pull request. CI has no game data, so this is the only check against real maps.
4. The scoreboard shows nothing getting worse.

Whoever merges checks 2 to 4 first, and the pull request says what was seen. GitHub does not check them.

Gameplay, visual and network protocol changes do not wait for a play-test or for the owner. The owner plays them after the merge, and what they find becomes a fix.

## These wait for the owner

- New dependencies or licences.
- Changes to CI, to the repository's merge settings or to this rule.

## How to merge

Squash, one commit per pull request. The exception is a merge that brings in upstream history, which keeps a merge commit and waits for the owner.

### Stacked pull requests

GitHub's native stacks merge from the top: merging a pull request also merges every one below it, one commit each. Merge only as far up as everything meets the conditions.

The API refuses auto-merge and the ordinary merge call on a stack. Once the checks are green, merge the highest ready pull request with the asynchronous call, pinned to its head, and poll for the result:

```
gh api -X PUT repos/OWNER/REPO/pulls/NUMBER/merge-async -f merge_method=squash -f sha=HEAD_SHA
gh api repos/OWNER/REPO/pulls/NUMBER/merge-async/UUID
```

A stack that has fallen behind `main` is rebased and checked again first. Only its author rewrites its branches, or someone who has told the author.
