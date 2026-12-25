# Decisions

## Made

**1. UE 5.9 with its built-in Chaos physics.** No third-party physics library. Chaos has what the prototype needs, and both developers can install it from the Epic launcher.

**2. Physics first, not animation first.** Animation may suggest a pose for muscles to aim at. It never moves the body or picks an outcome.

**3. C++ for logic.** It can be merged, reviewed and tested. Blueprints are binary.

**4. An original game.** Own teams, players, look and name. No licensed or copied material.

**5. The lab is built in code.** It needs no map asset, so it cannot cause merge conflicts.

**6. Local play first.** One PC, no network code for now. Physics with 22 players in contact is very hard to synchronise, so online would slow down everything else. Steering players only through `FPlayerIntent` keeps the door open.

**7. A simulation, not an arcade game.** When realism and convenience conflict, realism wins. No rubber-banding, hidden boosts or scripted drama. Assists may help the player's input, never the outcome.

**8. One realistic body before teams.** Everything is built on a single jointed athlete with human proportions, joint limits and strength. The target is as close to real human movement as we can get. Nothing that needs many players starts until this body is convincing.

**9. Both developers work through Claude.** The docs and tests are the shared memory between the two, so they must stay accurate. See [COLLABORATION](COLLABORATION.md).

**10. GitHub hosts the repository,** public, with Git LFS for assets. Check LFS storage limits before adding large art. Never commit personal details, keys or paid marketplace assets.

**11. One on one is the first real goal.** A ball carrier against a defender that is fun for a few minutes, with realistic physics. Work that does not bring that closer waits. The rules of the game are written so that they do not care which body plays, so the game and the jointed body can be built side by side.

**12. Our own balance controller.** The jointed athlete stands and steps by working out what push from the ground it needs and turning that into joint torques. It needs no recorded animation and no training, and every number in it means something physical.

**13. The athlete's looks are sculpted in code.** `Source/Leverage/Private/Look` shapes the body and uniform from smooth solids and hangs one skin on the physics parts. It only follows them and takes no part in the physics. The shapes are ours, can be merged and reviewed, and need no modelling program. Only the two materials in `Content/Look` are assets, and `Scripts/MakeLookMaterials.py` makes them. `lev.Portrait` takes pictures without opening a window, to judge a change by.

**14. The runner gets limited help for now.** Three ways to run were built side by side. The two without any help stayed on their feet but only jogged, at 2 to 4 m/s, or fell in cuts. So the game uses the third, which may push and turn its own trunk with a limited force that has no source in the real world. That bends rules 1, 2 and 7 in `CLAUDE.md`, so it is fenced in: the limits are fixed, the same for both players, the help is measured (`HelpForceN`, `HelpTorqueNm`), and it is off whenever two athletes touch, so no tackle is won or lost by it. `lev.Help 0` shows the body without it. The aim is to bring this to zero.

**15. The game runs at 60 frames a second at most.** The athlete thinks once per frame and is tuned at 60. Uncapped, a fast PC reached almost 300, where it ran differently. Thinking inside the physics step would lift the cap (open item B).

**16. One body and one set of muscles, all the time.** Running is not animated and tackling is not a separate physics mode. Switching between the two feels like two engines in one game. The price is that a cut takes as long as it takes to put a foot down. So quicker answers have to come from better footwork, not from animation and not from more of the help in decision 14.

**17. Sounds are made in code,** like the looks (decision 13): `SoundCraft` works out every wave when the game starts. Nothing to license, nothing binary to merge.

**18. Not for sale.** The game is a hobby project and will not be sold (24 December 2026). Motion recordings whose terms allow only non-commercial use may therefore be used, but are not put into the repository unless their terms allow that too. Decision 4 stays, because the repository is public.

**19. Quick feet are a switch for a comparison by hand, not part of the game.** The first person to play said the runner feels like a tugboat. Better footwork made the starts quicker, but a sharp cut at full speed needs all of the real grip or more to be as quick as he wants it. So `lev.Push`, key B in one on one, adds a second push from nowhere, off by default. That is an exception to rules 2 and 7 in `CLAUDE.md` and to decisions 14 and 16, made for this switch only. It is there to find out how quick is quick enough. It is the same for both players, limited, and zero while they touch. After the comparison one of three things happens: it goes, it stays with its price in tackling dealt with, or running gets a system of its own (open item A). Tests run with it off.

## Open

**A. How the body moves.** Muscle-driven poses from animation (Physics Control plugin, already enabled), or trained movement policies (Learning Agents plugin, experimental). Standing, stepping and running use neither (decisions 12 and 14). Keep working on the unhelped runner first, and fall back on these if it cannot get there.

**B. Fixed physics tick.** Player forces, and the ball's air forces, are currently applied per frame, so behaviour can vary slightly with frame rate. A jointed body is more sensitive to this. The jointed athlete stands and tackles about equally well at 30, 60 and 120 fps. The runner falls more at 30 and changes far above 120, which is why the game is capped at 60 (decision 15).
