# Architecture

```
Human input ─┐
Computer ────┼─> FPlayerIntent ─> AAthlete ─> forces ─> Chaos ─> outcome ─> rules
Network ─────┘                       │
                                LeverageSim (body plan, balance, limits, air forces)
```

| Module | Contains | May depend on |
|---|---|---|
| `LeverageSim` | Pure functions in SI units | `Core` |
| `LeverageRules` | The rules of one on one: calls, yards, score. They see an `FView` and know nothing of bodies | `Core` |
| `Leverage` | Actors, input, camera, the computer player, the labs | `LeverageSim`, `LeverageRules`, `Engine` |

AI, playbook and UI should each become their own module when they grow. Rules watch the simulation and report (down, out of bounds, score). They never steer it.

## Main types

- `FPlayerIntent`: direction, effort, pad level, wrap, stiff arm, block. The only way to control a player.
- `FAthleteProfile`: ratings in physical units. The jointed athlete reads top speed (its legs manage no more than 7 m/s yet), drive force, the two grips and the friction of its cleats from it. His weight is `AAthlete::MassKg`, his joint strengths are in `BodyPlan`, and `BalanceTorqueNm` is for the capsule player only.
- `AFootballPlayer`: the older capsule player. Only the football lab still uses it.
- `AFootball`: rigid body with air drag, lift, overturning torque and gyroscopic spin.
- `AAthlete`: the jointed body that plays the game. Reads its parts, joints and strengths from `BodyPlan` in `LeverageSim`. Its code is split over `Athlete.cpp` (parts, joints, muscles), `AthleteLegs.cpp` (standing, stepping), `AthleteRun.cpp`, `AthletePosture.cpp` (head, trunk, arm swing), `AthleteArms.cpp` (ball, reaching, wrapping), `AthleteGrip.cpp` (hands that hold and slip), `AthletePads.cpp` (pads and flesh that give), `AthleteStiffArm.cpp`, `AthleteBlock.cpp`, `AthleteRise.cpp` (falling and getting up) and `AthleteLook.cpp`.
- `AOneOnOneGameMode`: what Play opens. Paints the lane and reads the human's keys.
- `AOneOnOneReferee`: sets up each carry with fresh bodies, passes intent to both players, and asks `LeverageRules` for the call. It works without a screen, so tests play whole matches.
- `FOneOnOneBrain`: the computer player. It sees places and speeds, a little late (a fifth of a second on normal), and writes intent like a human does. Each carry it draws a different plan. It gets no other advantage. The level of difficulty changes that delay and how early it goes for the tackle, nothing else.
- `AChaseCamera`: behind the player you steer. It also says which way your keys point, because a held key must not change its meaning while the view swings round.
- `AMatchShow`: everything around one on one that is only there to be seen and heard. It takes its turn after physics and never changes a body. The one thing it asks of the referee is a longer or shorter pause.
  - `UHitWatch` tells blows, falls and steps from the contacts that physics reports, with their impulse.
  - `UMatchSound` plays them. `SoundCraft` makes the waves from numbers when the game starts, so there are no sound files.
  - `AReplay` keeps the last seconds of every body part and shows them on copies that have no physics. The real bodies are hidden meanwhile, and lie where they lie.
  - `AMatchHud` draws the board, the calls, the help and the end.
- `ABlockLabGameMode` and `ABlockReferee`: the blocking drill, split like one on one. Its rules are `BlockDrill` in `LeverageRules`.
- `ABodyLabGameMode`: one athlete to shove around.
- `ALabGameMode`: the football lab. A real match will get its own game mode.
- `LabField`: the field and light that everything shares, built in code.

## Frame order

Players apply forces in `TG_PrePhysics`. The game runs at no more than 60 frames a second, which is what the running athlete is tuned for. The ball applies its air forces at the same moment. Chaos then runs in substeps of up to 1/240 s. All these forces are constant across the substeps of one frame, so behaviour can change slightly with frame rate. Moving to a fixed physics tick is an open item in [DECISIONS](DECISIONS.md).
