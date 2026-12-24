# Architecture

```
Human input ─┐
AI ──────────┼─> FPlayerIntent ─> AFootballPlayer ─> forces ─> Chaos ─> outcome
Network ─────┘                          │
                                   LeverageSim (limits and air forces)
```

| Module | Contains | May depend on |
|---|---|---|
| `LeverageSim` | Pure functions in SI units | `Core` |
| `Leverage` | Actors, input, the lab | `LeverageSim`, `Engine` |

Rules, AI, playbook and UI should each become their own module when they start. Rules watch the simulation and report (down, out of bounds, score). They never steer it.

## Main types

- `FPlayerIntent`: direction, effort, pad level, wrap. The only way to control a player.
- `FAthleteProfile`: mass, top speed, drive force, balance, grip. The only place ratings live.
- `AFootballPlayer`: turns intent into limited forces.
- `AFootball`: rigid body with air drag, lift, overturning torque and gyroscopic spin.
- `AAthlete`: the jointed body. Reads its parts, joints and strengths from `BodyPlan` in `LeverageSim`. It does not take intent yet.
- `ABodyLabGameMode`: one athlete to shove around. This is what Play opens.
- `ALabGameMode`: the football lab. A real match will get its own game mode.
- `LabField`: the field and light both labs share, built in code.

## Frame order

Players apply forces in `TG_PrePhysics`. The ball applies air forces on every substep, because it spins too fast for per-frame forces. Chaos then runs in substeps of up to 1/240 s. Player forces are constant across the substeps of one frame, so behaviour can change slightly with frame rate. Moving to a fixed physics tick is an open item in [DECISIONS](DECISIONS.md).
