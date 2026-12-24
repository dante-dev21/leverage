# Working together

Two people, each working through their own Claude. The two Claudes cannot see each other's conversations. **GitHub, the docs and the tests are the only shared memory.** If something matters, it goes in one of those.

## Every session

1. `git switch main`, then `git pull`.
2. Check open pull requests and issues, so you don't start work the other side already has.
3. Create a branch: `body/...`, `ai/...`, `rules/...`, `art/...` or `docs/...`.
4. Open a **draft pull request** early. It tells the other side which files are taken.
5. Before finishing: build, run `Scripts\Test.ps1`, update the docs, commit and push.

Never commit straight to `main`, and never force-push a shared branch.

## Who owns what

| Area | Files |
|---|---|
| A: the body and contact | `LeverageSim`, `Athlete*`, `BrokenLink`, `Look/`, `Content/Look/`, `FootballPlayer`, `Football`, and their tests and measuring tools |
| B: the game around it | `LeverageRules`, `OneOnOne*`, `Block*`, `Show/`, `ChaseCamera`, `HumanControl`, `Lab*`: rules, AI, playbook, camera, sound, replays, UI, field |

Work in your own area. If you need a change in the other one, open an issue or ask first. `FPlayerIntent` and `FAthleteProfile` are the boundary: change them only in a small pull request of their own that both people have agreed to.

## Pull requests

- Keep them small, and merge every day or two. Two large AI-written changes to the same files are painful to combine.
- Say what changed, why, and what was not tested.
- For physics changes, include before and after numbers from `Scripts\Test.ps1`.
- The other **person** plays it before it merges. Tests cannot tell you whether it feels right.
- Never weaken or delete a failing test to get a merge. Fix the cause, or explain in the pull request why the test was wrong.

## Unreal assets

`.uasset` and `.umap` files are binary and cannot be merged. If two people edit the same one, one person's work is lost.

1. Lock before editing: `git lfs lock Content/Path/File.uasset`. Unlock after merging. Assets are read-only until locked.
2. Keep logic in C++ and config, where changes can be merged. Use Blueprints for assets and visuals.
