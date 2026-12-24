# Leverage

Original American football game, UE 5.9, C++. Physics decides outcomes; animation never does. A realistic simulation, not an arcade game. Local play only for now.

Two people work on this, each through their own Claude. Neither Claude sees the other's conversation.

## Start of every session

1. Pull `main`, then check open pull requests and issues for work in progress.
2. Work on a branch, never on `main`. Follow `docs/COLLABORATION.md`.
3. Read `docs/ROADMAP.md` for the current milestone and `docs/DECISIONS.md` before proposing a different approach.

## Commands

Run from the project root in PowerShell. Close the editor before building.

- Build: `powershell -ExecutionPolicy Bypass -File Scripts\Build.ps1`
- Test everything: `powershell -ExecutionPolicy Bypass -File Scripts\Test.ps1`
- Test one group: `powershell -ExecutionPolicy Bypass -File Scripts\Test.ps1 -Filter Leverage.Physics`
- Open the editor: `powershell -ExecutionPolicy Bypass -File Scripts\Edit.ps1`

`Scripts\Find-Engine.ps1` locates the engine version named in `Leverage.uproject`. Never hardcode an engine path.
- To change engine version: update `EngineAssociation` in `Leverage.uproject` and the two `Source\*.Target.cs` files, then the docs.

## Rules

1. **Outcomes come from forces.** No code may decide that a tackle, block, catch or fumble succeeds. No dice rolls, no paired animations, no snapping players together. If a result looks wrong, fix the forces or the limits.
2. **Every force has a limit** that comes from `FAthleteProfile` or from traction. Ratings are physical units (kg, N, N·m, m/s), never 0 to 99 scores.
3. **Steer players only through `FPlayerIntent`.** Human input, AI and networking all write intent. None of them applies forces.
4. **Never set velocity or transform on a simulating body.** Allowed exceptions: spawning, `AFootball::Launch`, and moving the ball into or out of a hand.
5. **Units:** `LeverageSim` is SI. Unreal is cm. Convert at the actor boundary with `SimUnits.h` only.
6. **`LeverageSim` depends on `Core` only.** Never add `Engine` to it.
7. **Realism wins.** When realism and convenience conflict, choose realism. No rubber-banding or hidden boosts.
8. **Original work only.** No NFL, NCAA or EA names, logos, uniforms, players, playbooks, audio or assets.

## Where things are

- `Source/LeverageSim/`: pure maths (ball flight, push limits) and its tests
- `Source/Leverage/`: actors. `Football`, `FootballPlayer`, `LabGameMode` (the test lab, built in code)
- `Source/*/Private/Tests/`: automation tests. `Leverage.Physics.*` run real Chaos worlds
- `docs/PHYSICS.md`: read before changing forces. It lists the known simplifications

## When changing things

- Never weaken or delete a failing test to make a change pass.
- A physics change needs a test that checks the outcome in a simulated world, not just the formula.
- Tuning constants are estimates. Do not describe them as measured data without a source.
- Update `docs/PHYSICS.md` when a simplification is added or removed, and `docs/DECISIONS.md` for a choice that would be costly to reverse.
- `.uasset` and `.umap` files are binary: never edit them as text. Lock them first (see `docs/COLLABORATION.md`).
