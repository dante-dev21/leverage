# Big men, small men, and jumping

A proposal, not built. It needs a talk first: see the questions at the end.

**The idea.** A player is a body, not a list of scores. We say how tall, heavy and strong he is, in real units. How fast he starts, how high he jumps and whom he runs over comes out by itself. There is no rating for "tackling".

## The ratings

| Rating | Lineman, a guess | Receiver, a guess | Everybody now | What you see in a game |
|---|---|---|---|---|
| Height | 1.95 m | 1.83 m | 1.88 m | Longer arms and strides, but easier to get under |
| Mass | 140 kg | 85 kg | 100 kg | Hard to move, slow to start and to turn |
| Leg strength, at the knee | 375 N·m | 270 N·m | 300 N·m | First steps, driving a man back, staying up, jumping |
| Time until a muscle pulls fully | 0.12 s | 0.07 s | none | How sharp a cut is |
| Top leg speed | 7 m/s | 9.5 m/s | asks for 7, gets about 5.8 | Who gets caught from behind |
| Grip, both hands | 2400 N | 1700 N | 1800 N | How long he hangs on |
| Reaction to losing his balance | 0.12 s | 0.09 s | 0.10 s | A stumble, or a fall |

**On the screen:** a bar from the smallest to the largest real player, with the number and its unit. Below it what comes of it, found by letting this body do it: seconds for 10 yards, height of a jump, the shove he can take.

## Kinds of players and running styles

An idea of 24 December, not built. A position is a **body** and a **style**, both ready to pick. Two players with the same body can still run differently.

- **The body** is the table above: height, mass, strength, how soon a muscle pulls.
- **The style** is how he uses it: which foot he is willing to cut on, how low his hips go, long or short steps, how much speed he gives up for a sharper turn. It only changes what the muscles aim for. It never adds force, so a style that the body cannot carry ends in a slip or a fall.

**The first style to build: cutting on the inside foot.** To go right, most players wait until the left foot is down and push off it. Some can also turn on the right foot, crossing it under the body. He then does not have to wait for the other foot, so the key is answered up to one step sooner. It keeps more speed, but turns less sharply than a hard plant on the outside foot. What allows it is the lean, the strength at hip and ankle, and grip, so it can come from the body and need not be a special rule.

| Kind | What should feel different |
|---|---|
| Running back | Low, short steps, cuts on either foot, hard to tip over |
| Receiver | Longest stride and highest speed, sharp stops, light in a hit |
| Cornerback | Runs backwards and turns his hips quickest, light |
| Safety | Nearly as quick, heavier, arrives with speed |
| Linebacker | Between a safety and a lineman, best at holding on |
| Defensive lineman | Heavy, quick first two steps, strong hands |
| Offensive lineman | Heaviest, slow to turn, very hard to move |
| Quarterback | Average runner. What sets him apart waits for passes |

Styles describe a way to run. They are never named after or copied from a real player ([rule 8](../CLAUDE.md)).

## How a body scales

- **Strength** goes with how thick a muscle is: mass to the power of ⅔, times height, because longer bones are longer levers. That is an estimate to start from. Leg strength then sets one man apart from another.
- **So a big man is stronger, but weaker for each kilo.** 30% more weight brings 19% more strength. That makes him slow to start by itself.
- **Limbs** get harder to turn with mass times height squared, so joints have to get stiffer by as much. A tall man tips over more slowly, so his steps may take longer, by the square root of height.
- **The controller** has to count in "times his weight" and "share of his leg", not in fixed newtons and metres.

## What happens today when only the mass changes

One round each at 60 frames a second, with a switch that is not in the game. Equal rounds differ by about three falls.

| | 80 kg | 100 kg | 130 kg |
|---|---|---|---|
| Top speed, m/s | 6.0 to 6.1 | 5.6 to 6.0 | 4.8 to 5.5 |
| Reaches 4 m/s after | 0.6 s | 0.7 s | 1.1 s |
| Falls in 64 running drills | 9 | 2 to 5 | **27** |
| Falls from 80 shoves, 30 to 160 Ns, standing | 38 | 36 | 34 |
| *With the scaling above: drills, shoves* | *2, 43* | | *8, 17* |

- **130 kg cannot run:** two of four straight runs ended on the ground. With the scaling it was one of four, and he reached 5.4 to 5.8 m/s.
- **Being heavy does not help him stand** until his strength grows too. Then it helps a lot.
- **Height breaks running as well:** at 100 kg he fell in 22 of 64 drills when 1.99 m tall, and in 15 when 1.77 m.
- **In tackles weight hardly shows.** From 2 m/s on most carriers go down, whoever hits them. What does show, with the scaling: hit at 4 m/s, an 85 kg carrier is pushed back 1.5 m by a 140 kg man, and 1.1 m the other way round. Tackles have to get less deadly before weight can decide them.

## Jumping

**What it takes.** Sink 30 to 40 cm, swing the arms up, straighten both legs within about 0.3 s, land on bent knees. The best real players get 0.7 to 0.9 m from standing.

**What his legs allow.** A test let this body push off with its leg joints only, each within its strength, without the arms. With muscles that take 0.1 s to build up and pull less the faster they move, he rose **0.57 m** at best and landed on his feet. With the same legs 80 kg rose 0.67 m and 130 kg 0.47 m. He stayed up in only 9 of 54 ways to time the push. **With today's muscles, at full strength at once and at any speed, he rose 1.66 m.** So real muscles have to come before jumping.

**What is missing:** a key, the push, balance in the air, and landing. Today he always thinks that his lower foot stands on the grass. My guess at the work: a dive is small, like the stiff arm was, a standing jump medium, a hurdle at a run large, like getting up was.

**What it is for:** diving for the line, hurdling a man on the ground, going up for a ball once there are passes. **Key:** Space, or A on a gamepad. Hold to sink, let go to jump. On the run a tap takes off from the next foot, and with Ctrl held it is a dive.

## Order of work, each step playable

1. **Faster and quicker first,** with today's body. That is what felt wrong, and all numbers here depend on it.
2. **Mass that works,** 80 to 130 kg at the same height. Play light, medium or heavy.
3. **Real muscles,** then leg strength, build-up and leg speed as ratings. Play a quick man against a strong one.
4. **Height,** 1.75 to 2.00 m, with a figure to match. Play a lineman against a receiver. Then the screen with the ratings.
5. **Dive, standing jump, hurdle.** Catching in the air waits for passes.

## Questions only you can answer

1. **Weight first, or jumping first?** I would take weight: it changes every hit, a jump only some plays.
2. **Do you build a player freely as well,** or only pick a kind? (24 December: kinds by position are wanted.)
3. **What is the first jump for:** the dive, the hurdle, or waiting for passes?

## For whoever builds it: numbers tied to 100 kg or 1.88 m

Lines at commit 7114782.

| File | Mass and strength | Height |
|---|---|---|
| `BodyPlan.cpp` | 7 to 22 | 7 to 22 |
| `Athlete.cpp` | 37, 38 | |
| `AthleteLegs.cpp` | 24 | 27 to 29, 34 to 36, 40 to 45, 50, 51, 54 to 56, 288, 373 |
| `AthleteRun.cpp` | 59, 60, 89, 102 to 107 (the help), 513, 668, 669 | 19, 34 to 37, 43 to 50, 70 to 75, 90, 91, 93, 255, 571, 578, 620, 634, 640, 658, 659, 668, 673 |
| `AthleteRise.cpp` | 31, 32, 34, 102, 499 to 505, 510 | 33, 35, 57, 64 to 69, 75, 79 to 84, 87, 91, 92, 220, 582, 608 |
| `AthleteBlock.cpp` | 56 to 60, 74, 75, 81 | 22, 23, 32 to 34, 42 to 49, 61 to 64, 80, 84 to 87 |
| Others | `AthletePads.cpp` 23, `AthleteGrip.cpp` 21, 22 | `OneOnOneReferee.cpp` 21, all of `AthleteShape.cpp` |

- `lev.Muscle` is no strength rating. It also stiffens the joints, but `AthleteLegs.cpp` 106 and `AthleteBlock.cpp` 414 do not know that and push too hard.
- The help for a runner has the same fixed limits for both players ([decision 14](DECISIONS.md)), so a heavy man gets less for his weight. In the scaled runs it grew with mass, which that decision does not allow yet.
