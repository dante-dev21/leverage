# Decisions

## Made

**1. UE 5.9 with its built-in Chaos physics.** No third-party physics library. Chaos has what the prototype needs, and both developers can install it from the Epic launcher.

**2. Physics first, not animation first.** Animation may suggest a pose for muscles to aim at. It never moves the body or picks an outcome.

**3. C++ for logic.** It can be merged, reviewed and tested. Blueprints are binary.

**4. An original game.** Own teams, players, look and name. No licensed or copied material.

**5. The lab is built in code.** It needs no map asset, so it cannot cause merge conflicts.

**6. Local play first.** One PC, no network code for now. Physics with 22 players in contact is very hard to synchronise, so online would slow down everything else. Steering players only through `FPlayerIntent` keeps the door open.

**7. A simulation, not an arcade game.** When realism and convenience conflict, realism wins. No rubber-banding, hidden boosts or scripted drama. Assists may help the player's input, never the outcome.

**8. One realistic body before teams.** Milestone 2 is a single jointed athlete with human proportions, joint limits and strength. The target is as close to real human movement as we can get. Nothing that needs many players starts until this body is convincing.

**9. Both developers work through Claude.** The docs and tests are the shared memory between the two, so they must stay accurate. See [COLLABORATION](COLLABORATION.md).

**10. GitHub hosts the repository,** public, with Git LFS for assets. Check LFS storage limits before adding large art. Never commit personal details, keys or paid marketplace assets.

## Open

**A. How the body moves.** Muscle-driven poses from animation (Physics Control plugin, already enabled), or trained movement policies (Learning Agents plugin, experimental). Start with the first. Standing uses neither: a small balance controller aims the joints directly. The choice matters once the body has to step and run.

**B. Fixed physics tick.** Player forces are currently applied per frame, so behaviour can vary slightly with frame rate. A jointed body is more sensitive to this. So far the shove limits of the jointed athlete are the same at 30, 60 and 120 fps, so this is not urgent. Measure again when it can step.
