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

## Live link

With the editor open, Claude can compile, press Play, run tests and take screenshots in it through Epic's Unreal MCP plugin. `.mcp.json` connects a Claude session started in this folder. It listens on this PC only.

- `Build.ps1` is refused while the editor is open. Use the `CompileLiveCoding` tool instead.
- It can report success when linking failed. Look for `error LNK` in its output.
- Close the editor and use `Build.ps1` after adding a file to `LeverageSim`, changing a `Build.cs` or `.uproject`, and before committing.
- `Test.ps1` tests the last full build, not live changes. For those, run the tests in the editor with `AutomationTestToolset`.
- Console commands: `lev.Lab game|body|football|block`, `lev.Shove <Ns> <degrees>` and `lev.Reset` (body lab only), `lev.Watch 1` (the computer plays both sides, from the next match: press R), `lev.Level 0..2` (how well the computer thinks: easy, normal, hard), `lev.Sound 0|1`, `lev.Replay 0|1`, `lev.Pads 0|1` (pads that give, or hard as the ground), `lev.Help 0..1` (the help the runner gets), `lev.Push 0..1` (quick feet, a push from nowhere, off by default and key B in one on one, see decision 19), and `lev.Muscle`, `lev.PressureGain`, `lev.HeightRate`, `lev.TrunkRate`, `lev.StepSeconds`, `lev.Reaction` for live tuning. They keep their values after Play stops, so put them back, or restart the editor, before running tests in it.
- These measure and freeze the editor while they run: `lev.Measure` (shoves), `lev.MeasureRun` (running drills), `lev.MeasureWeave` (how long it stays up while changing direction all the time), `lev.MeasureAnswer` (how soon he answers a key), `lev.MeasureArms` (wrapping and fumbles), `lev.MeasureStiffArm` (tacklers against a carrier with and without it, `<fps> mix <tries> <seed>` for chases from eight places), `lev.MeasureGrips` (every hand that holds, while the computer plays), `lev.MeasureTackles <matches> <seed> <fps>` (tackles from the hit to the ground), `lev.MeasureLow <fps> <rounds>` (a hit with the pads down and up), `lev.MeasureHits` (how hard and how long hits are, also with `lev.Pads 0`), `lev.MeasureRise` (getting up), `lev.MeasureShow <matches> <seed> <fps>` (how hard the hits, falls and steps are that are heard), `lev.MeasureGame <matches> <seed>` (the computer against itself), `lev.MeasureBlock` (two athletes in a block), `lev.MeasureDrill <matches> <seed> <fps>` (the computer against itself in the blocking drill). They fill the tables in `docs/PHYSICS.md`. `lev.TraceRun`, `lev.TraceArms` and `lev.TraceRise` record a drill to a file. A file name without a folder goes to `Saved\`.
- These take pictures without opening a window, for a game started with `-RenderOffscreen`: `lev.Portrait` (the athlete), `lev.FilmGame` (a carry of the computer against itself), `lev.FilmBlock` (a try of the blocking drill), `lev.FilmScreen` (the real screen, while pressing keys). Add `quit` at the end to close the program afterwards.
- `lev.SaveSounds <folder>` writes every sound of the game to a file, to look at or listen to.
- Taking a screenshot stalls the game for a moment, which makes the athlete react late. Use `slomo 0.15` while filming.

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

- `Source/LeverageSim/`: pure maths (ball flight, push limits, balance), the body plan of the athlete, and tests
- `Source/LeverageRules/`: the rules of one on one, without any body or actor. Depends on `Core` only
- `Source/Leverage/`: actors. `Athlete*` (jointed body), `Football`, `OneOnOne*` (game mode, referee, computer player), `FootballPlayer` (old capsule), and the two labs
- `Source/Leverage/Private/Look/`: the shape of the athlete and the ball, sculpted in code
- `Source/Leverage/Private/Show/`: sound (made in code), replays and the screen of one on one. It listens and looks, and must never change a body
- `Source/*/Private/Tests/`: automation tests, and the tools that measure, record and take pictures. All but `Leverage.Sim.*` and `Leverage.Rules.*` run real Chaos worlds
- `docs/PHYSICS.md`: read before changing forces. It lists the known simplifications

## When changing things

- Never weaken or delete a failing test to make a change pass.
- A physics change needs a test that checks the outcome in a simulated world, not just the formula.
- Tuning constants are estimates. Do not describe them as measured data without a source.
- Update `docs/PHYSICS.md` when a simplification is added or removed, and `docs/DECISIONS.md` for a choice that would be costly to reverse.
- `.uasset` and `.umap` files are binary: never edit them as text. Lock them first (see `docs/COLLABORATION.md`).
