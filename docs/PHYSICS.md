# Physics

All coefficients are starting estimates for tuning, not sourced measurements.

Two bodies exist side by side. `AFootballPlayer` is the older single-capsule player that can run, wrap and carry the ball. `AAthlete` is the realistic jointed body that will replace it, one roadmap step at a time.

## The jointed athlete

**Body.** Sixteen rigid parts and fifteen joints, listed in `BodyPlan.cpp`. Mass fractions follow the commonly used adult male segment data (de Leva, 1996). Sizes, joint ranges and strengths are estimates.

**Muscles.** Each joint pulls towards a target pose like a damped spring, never harder than its strength in N·m. `SetMuscle` divides out the 1.5 that Chaos multiplies angular drives by, so the numbers in `BodyPlan.cpp` are real torques.

**Standing.** Nothing holds the body up except its legs. It works out where its feet would need to be to come to rest (the capture point), then presses the toes down and folds at the hips to bring its weight back. If balance stays outside the feet for a quarter of a second, the muscles let go and it falls.

**How hard a shove it takes without stepping:** 25 Ns from behind, 20 Ns from either side, 35 Ns from the front, measured in 5 Ns steps. The result was the same at 30, 60 and 120 fps.

## The capsule player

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
| The capsule player is one rigid shape | No arms, legs or bending. Tackles look like colliding posts | `AAthlete`, once it can run and tackle |
| The athlete cannot step | A shove a real player would step out of knocks it over | Stumbling steps (milestone 2, step 2) |
| The athlete falls stiffly and stays down | It tips like a board, with no bracing and no getting up | Arms that brace, then a get-up (milestone 2) |
| Sideways balance is only joint stiffness | It reacts to a forward push but not actively to a sideways one | Hip and foot placement control |
| Leg force acts through the centre of mass | Footwork and stumbling steps do not exist | Real feet and foot placement |
| Lean when pushing comes from a formula | Leverage is right on average, not in detail | Contact forces on the articulated body |
| Catching is automatic within reach | No drops, no contested catches | Physical hands |
| Turf is a flat plane with one friction value | No divots, rain or slipping | Surface friction map |

## Tests

`Leverage.Body.*` checks the jointed athlete: it stands on its own legs, absorbs a 20 Ns shove from any side, goes down from a 200 Ns one, gets the same shove at any frame rate, and its knees and elbows never bend backwards.

`Leverage.Physics.*` checks outcomes: a low player drives back an equal opponent, a heavier tackler takes away more speed, a wrapped runner loses ground, running alone never causes a fumble, a throw carries a realistic distance, and a spiral holds its line while an unspun ball tumbles.
