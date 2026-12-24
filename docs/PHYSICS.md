# Physics

All coefficients are starting estimates for tuning, not sourced measurements.

## What is simulated

**Legs.** A damped spring holds the centre of mass at a target height. Getting low shortens it.

**Running.** The player pushes towards a target velocity. The push is limited by muscle, which fades with speed, and by traction. Braking and cutting are limited by traction alone, so heavy players cannot stop quickly.

**Pushing.** In contact, the push is also limited by leverage:

```
max push = weight × lean ÷ contact height   (never more than traction)
```

A low player leans further and pushes lower, so they win against an equal opponent who stands tall.

**Balance.** A limited torque holds the player upright. Past 50 degrees of tilt the player is down and the muscles switch off.

**Wrapping up.** A tackler's arms act as a damped spring that pulls no harder than their grip force. If the runner gets 45 cm away from the hold, the tackler slips off. A tackler who falls still hangs on.

**Ball carrying.** The ball is held by a link that breaks above the carrier's ball grip. A break is a fumble.

**Ball flight.** Drag depends on the angle between the nose and the airflow. Air also tries to tip the nose over, and only spin resists it, so a wobbly throw falls short. The ball uses the inertia of a hollow shell, set directly in `AFootball::BeginPlay`. The inertia Chaos derives from the collision spheres is too far off for a spiral to be stable.

## What is still faked

| Simplification | Consequence | Replace with |
|---|---|---|
| The body is one capsule | No arms, legs or bending. Tackles look like colliding posts | Articulated body with muscle-driven joints |
| Leg force acts through the centre of mass | Footwork and stumbling steps do not exist | Real feet and foot placement |
| Lean when pushing comes from a formula | Leverage is right on average, not in detail | Contact forces on the articulated body |
| Catching is automatic within reach | No drops, no contested catches | Physical hands |
| Turf is a flat plane with one friction value | No divots, rain or slipping | Surface friction map |

## Tests

`Leverage.Physics.*` checks outcomes: a low player drives back an equal opponent, a heavier tackler takes away more speed, a wrapped runner loses ground, running alone never causes a fumble, a throw carries a realistic distance, and a spiral holds its line while an unspun ball tumbles.
