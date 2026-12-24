# Big men, small men, and jumping

A proposal, not built. It needs a talk first: see the questions at the end. Numbers marked *guess* are estimates that nobody has looked up yet.

**The idea.** A player is a body, not a list of scores. We say how tall, heavy and strong he is, in real units. How fast he starts, how high he jumps and whom he runs over comes out by itself. There is no rating for "tackling" or "breaking tackles".

## The ratings

| Rating | Lineman, *guess* | Receiver, *guess* | Everybody now | What you see in a game |
|---|---|---|---|---|
| Height | 1.95 m | 1.83 m | 1.88 m | Longer arms and strides, but easier to get under |
| Mass | 140 kg | 85 kg | 100 kg | Hard to move, slow to start and to turn |
| Leg strength, at the knee | 375 N·m | 270 N·m | 300 N·m | First steps, driving a man back, staying up, jumping |
| Time until a muscle pulls fully | 0.12 s | 0.07 s | none | How sharp a cut is, and how soon he catches himself |
| Top leg speed | 7 m/s | 9.5 m/s | asks for 7, gets about 5.8 | Who gets caught from behind |
| Grip, both hands | 2400 N | 1700 N | 1800 N | How long he hangs on |
| Reaction to losing his balance | 0.12 s | 0.09 s | 0.10 s | A stumble, or a fall |

**On the screen:** a bar from the smallest to the largest real player, with the number and its unit beside it. Below it, what it comes to: 10 yards in so many seconds, how high he jumps, how hard a shove he takes. The game measures those by letting this body do it, so they cannot lie.

## How a body scales

- **Strength** goes with how thick a muscle is, so with mass to the power of ⅔. A longer bone gives it a longer lever, so times height. That is a starting value for all joints. Leg strength then sets one man apart from another. The heaviest players also carry more fat, which makes them weaker for their weight.
- **So a big man is stronger, but weaker for each kilo.** 130 kg gives 19% more strength for 30% more weight. That is why he starts slowly, and nobody has to write it down.
- **How hard a limb is to turn** goes with mass times height squared. A joint has to get stiffer by as much, or a heavy arm lags behind.
- **Time.** A tall body tips over more slowly, by the square root of height. His steps may take that much longer.
- **The controller** must work with "times his weight" and "share of his leg", never with fixed newtons and metres. A 1.88 m, 100 kg man then stays exactly as he is today.

## What happens today when only the mass changes

One round at 60 frames a second, with a temporary switch. Two equal rounds can differ by three falls or so.

| | 80 kg | 100 kg | 130 kg |
|---|---|---|---|
| Top speed, m/s | 6.0 to 6.1 | 5.6 to 6.0 | 4.8 to 5.5 |
| 4 m/s after | 0.6 s | 0.7 s | 1.1 s |
| Falls in 64 running drills | 9 | 2 to 5 | **27** |
| Falls from 80 shoves of 30 to 160 Ns, standing | 38 | 36 | 34 |
| *The same with the scaling above: drills, shoves* | *2, 43* | | *8, 17* |

- **130 kg cannot run:** two of four straight runs ended on the ground. With the scaling he can, at 5.4 to 5.8 m/s.
- **Being heavy does not help him stand** until his strength grows too. Then it does.
- **In tackles weight hardly shows.** At walking pace (1 m/s) a 130 kg man puts a standing carrier down in 7 of 12 tries, a 100 kg man never. From 2 m/s on nearly everybody goes down whoever hits him. A scaled 140 kg carrier hit by 85 kg stays up in 4 of 12 at 2 m/s, and in 3 at 3 m/s. Tackles have to get less deadly before weight can matter.
- **Height** is not measured yet.

## Jumping

**What it takes.** Sink about 30 cm, throw the arms up, straighten hips, knees and ankles in that order within 0.3 s, land on bent knees. The best players reach 0.7 to 0.9 m or more from standing, with their arms.

**What his legs allow.** A side view worked out on paper, without arms: about 0.45 m, if muscles take 0.1 s to build up and get weaker the faster they move. The same legs lift 130 kg by 0.34 m and 80 kg by 0.57 m. In the game muscles do neither yet: they are at full strength at once and at any speed. That has to come first, or he could jump like nobody can.

**What is missing:** a key, the push itself, knowing that he is in the air (today he assumes that his lowest foot stands on the grass), and landing. Landing from 0.45 m takes about two and a half times his weight over 30 cm of bending.

**What it is for:** going up for a ball (only once there are passes), hurdling a man on the ground, diving for the line. **Key:** Space, or A on a gamepad. Hold it to sink, let go to jump. While running a tap takes off from the next foot, and with Ctrl held it is a dive.

**Work, guessed from what other moves took:** a dive is small, about like the stiff arm. A standing jump with a landing is medium. A jump at a run and a hurdle are large, about like getting up.

## Order of work

Each step can be played.

1. **Faster and quicker first,** with today's one body. That is what felt wrong, and every number here depends on it.
2. **Mass that works,** 80 to 130 kg at the same height, with the scaling above. *Play: choose light, medium or heavy for you and for the computer.*
3. **Muscles that need time and lose strength with speed.** Then leg strength, build-up and leg speed become ratings. *Play: a quick man against a strong one.*
4. **Height,** 1.75 to 2.00 m, with the figure to match. *Play: a lineman against a receiver.*
5. **The screen with the ratings,** and what they come to.
6. **Dive, then standing jump, then hurdle.** Catching in the air waits for passes.

## Questions only you can answer

1. **Weight first, or jumping first?** I would take weight: it changes every hit, a jump only some plays.
2. **Do you build a player freely,** or pick from bodies that exist (lineman, linebacker, receiver)? Free building needs a rule for what a kilo costs.
3. **What should a jump be for first:** the dive, the hurdle, or waiting for passes?

## For whoever builds it: numbers tied to 100 kg or 1.88 m

At commit 7114782. The left column has to follow mass or strength, the right one height.

| File | Mass and strength | Height |
|---|---|---|
| `BodyPlan.cpp` | 9 to 24: strengths and stiffnesses | 9 to 24: every size |
| `Athlete.cpp` | 37, 38: drive 800 N, ball grip 500 N | |
| `AthleteLegs.cpp` | 24: trunk 12 kg·m² | 27 to 29, 34 to 36, 40 to 46, 50, 51, 54 to 56, 288, 373: foot, steps, crouch, when he counts as fallen |
| `AthleteRun.cpp` | 59, 60, 89: shin, calf, knee. 102 to 107: the help. 513, 668, 669: trunk 12, thigh 0.25, shin 0.135 kg·m² | 19, 34 to 37, 42 to 50, 70 to 75, 90 to 93, 255, 571, 578, 620, 634, 640, 658, 659, 668, 673: speed, hips, stride, leg bones |
| `AthleteRise.cpp` | 31, 32, 34, 102, 499 to 505, 510: pushes in N, trunk 10 kg·m² | 33, 35, 57, 64 to 69, 75, 79 to 84, 87, 91, 92, 220, 582, 608 |
| `AthleteBlock.cpp` | 56 to 60, 74, 75, 81 | 22, 23, 32 to 34, 42 to 49, 61 to 64, 80, 84 to 87 |
| `AthletePads.cpp`, `AthleteGrip.cpp` | 23. 21, 22: springs | |
| Elsewhere | | `OneOnOneReferee.cpp` 21: where he appears. `Look/AthleteShape.cpp`: the whole figure |

- `lev.Muscle` is not a strength rating: it also stiffens the joints, but `AthleteLegs.cpp` 106 and `AthleteBlock.cpp` 414 do not know that and then push too hard.
- The help of a runner has fixed limits, the same for both players ([decision 14](DECISIONS.md)). A heavy man gets less of it for his weight. The scaled runs above let it grow with mass. Whether that is fair has to be decided, or better, the help has to go.
