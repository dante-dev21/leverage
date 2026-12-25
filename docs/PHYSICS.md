# Physics

Coefficients are starting estimates for tuning unless a source is given.

Two bodies exist side by side. `AAthlete` is the realistic jointed body that plays one on one. `AFootballPlayer` is the older single-capsule player, which only the football lab still uses.

## The jointed athlete

**Body.** Sixteen rigid parts and fifteen joints, listed in `BodyPlan.cpp`. Mass fractions follow the commonly used adult male segment data (de Leva, 1996). Leg and trunk strengths are rounded from the studies below. Sizes, most joint ranges, arm and neck strengths and all stiffnesses are estimates.

**Muscles.** Each joint pulls towards a target like a damped spring, never harder than its strength in N·m. A joint can be stronger one way than the other: an ankle pushes the toes down about three times harder than it lifts them. `AimJoint` divides out the 1.5 that Chaos multiplies angular drives by, so the numbers in `BodyPlan.cpp` are real torques.

**Standing.** Nothing holds the body up except its legs. Every frame it works out the capture point, the spot where its feet would have to be for it to coast to a stop. It then decides what push from the ground would bring it back while keeping its height and levelling its trunk, and each planted leg turns its share of that push into joint torques. The push can only act under the feet, so a big enough shove cannot be stood out.

**Stepping.** When the capture point stays outside the feet for 0.1 s, the body swings a leg to where the capture point will be when the foot lands. It can take several steps. Once steady, it shifts its weight and brings its feet back together.

**Waiting.** Someone who stands and has an opponent on his feet 2 to 25 m away, in any direction, gets ready: knees and hips bend, the hips drop by 4 cm, the hands come up in front unless he has the ball, and he shifts his weight from foot to foot now and then. The lower stance also catches shoves with fewer steps than the straight one.

**Getting low.** With the pads down, a standing body holds its hips 15 cm lower and bends its trunk forward.

**Falling.** When the hips drop below 65 cm (50 cm for someone who got low on purpose) or tip past 60 degrees, it stops trying to stand. It bends its legs and reaches for the ground with its arms. Falling backwards it also curls up and tucks its chin. After two seconds it goes limp.

**Getting up.** Someone who wants to go somewhere gets up again, in five parts. Lying on his back or side he puts a foot on the grass, pushes himself over with it and turns his trunk. On his front he brings his hands beside his chest and his knees under his hips, and pushes. Then he steps his feet under his weight, and stands up. Each part begins when the body is ready for it, and when one fails he goes back to an earlier one. Only his joints work, each within its strength, the planned push and the muscles that hold his pose together: the push he wants is shared over the places where hands, knees and feet touch the grass, never more than they can press or grip there. Nothing else lifts him, and there is no help until his hips are 72 cm up and his trunk is nearly straight. From there on he runs, with the help described below. It does not always work the first time. A short moment without a direction does not stop him, and once his feet come under him he finishes. He does not try to stand while two hands hold him, or while he holds someone himself. For the rules he stays down for the rest of the play.

How well it works, tried with falls that start standing or running, each with its own direction, shove and time on the ground. Up means back on his feet and not down again in the next second and a half. The settings were found with falls from the first row, so the second row is the fairer one. Measure again with `lev.MeasureRise 60 10` and `lev.MeasureRise 60 10 40` in the console, also at 30 and 120, and update this table when the numbers change. `lev.TraceRise` records one of the falls to a file.

| Falls | Up within 3 s | Within 5 s | Within 8 s |
|---|---|---|---|
| 60 fps | 7 of 35 | 18 | 25 |
| 60 fps, falls never used for the settings | 10 of 36 | 19 | 24 |
| 120 fps | 7 of 34 | 14 | 22 |
| 120 fps, falls never used for the settings | 7 of 33 | 16 | 23 |
| 30 fps | 2 of 35 | 4 | 7 |
| 30 fps, falls never used for the settings | 4 of 36 | 4 | 5 |

Until 24 December 2026 more of these falls ended on his feet, because his joints were too strong by mistake: a joint that had nothing left for its pose got a pose without any limit, up to four times its strength in a hip. Why it is so much worse at 30 fps is not known. In one try that got stuck there, his hips were up, his shoulders low and few places touched the grass, so he could not step.

**What it can take.** Shoves last 0.15 s and act on the chest. Each was tried at four different moments, in four directions, at 30, 60 and 120 fps. Measure again with `lev.Measure 60 20 30 50 80 90 110 130 200` in the console, also at 30 and 120, and update this table when the numbers change.

| Shove | Result |
|---|---|
| 20 Ns | absorbed without a step. The exceptions were in the first second after appearing, pushed from behind |
| 30 Ns | nearly always absorbed from the side, caught by stepping from the front or back |
| 50 to 80 Ns | caught by stepping, every time |
| 90 to 130 Ns | sometimes caught, sometimes not. Weakest when pushed backwards, which fails from about 110 |
| 200 Ns | knocked down |

**Running.** `AthleteRun.cpp` takes over from stepping as soon as the player wants to move, and hands back once he is slow again.

- *The plan.* From the wanted direction and effort comes a wanted acceleration. Speeding up is limited by muscle, which fades with speed. Turning and braking are limited by grip. The body turns to face where it is going, but never its back to where it is still moving.
- *The foot on the ground* pushes. The push that would give the wanted acceleration, hold the hips at height and keep the trunk at its lean becomes torques in the hip, knee and ankle, never more than the weakest of the three can hold. The pressure stays under the foot. A second, weaker pull keeps the leg in shape, and it comes on top: see "What is still faked".
- *The foot in the air* swings to where the body will be when it lands, and sweeps back to meet the ground. A real runner also lands far out to the side for a cut and far back to speed up. To speed up hard this one now lands far back too, for a push of up to 2 m/s². In a cut he still does so by a few centimetres only, because more made him fall. That is the main reason why he needs help in cuts. Where the foot lands goes by how high the hips really are. In a cut the inside foot may land up to 35 cm across the line of its hip, and it is still on its way across when it lands. Kept on its own side it came down on the wrong side of the body and pushed him the wrong way, which wasted a whole step. The knee folds first and reaches out late, so the toes clear the grass. The hips sink into a hard cut so that the leg can reach further.
- *A hard push* (from 2.5 m/s² wanted, fully from 6) takes other steps than a steady run: hips 6 cm lower, 10 in a cut, more lean, and the back foot goes on pushing until the other leg is ready, for 0.3 s at most. When a joint is too weak for the push, he takes the nearest push that every joint can hold. He does not do this at 30 fps, against another athlete, in the first 1.5 s after getting up, or with the pads down, unless he carries the ball. All of these numbers are estimates.
- *The trunk* is not one block. The hips go forward a little with each leg and the shoulders turn the other way, driven by how far apart the thighs are. Into a turn the shoulders go ahead of the hips. All of it gets smaller when he jogs, carries the ball, gets low, touches someone or is thrown off balance, and at 30 fps, where he answers too late for more.
- *Free arms* swing with the leg on the other side, hardest when he sets off.
- *Getting low* brings the hips down by about 10 cm, leans the trunk forward, takes the bounce out of the stride and costs a third of the speed. **A carrier who gets low ducks instead:** he bends his back more than his knees, up to 40 degrees forward and 20 in a cut, his hips come down by 2 to 13 cm, and he keeps his long hard steps until someone touches him. That costs him about 15% of his speed. Before, he gave up both his steps and his speed before the hit, and getting low cost him ground.
- *Driving on through a hit.* A running stride has no answer to a push, so a low carrier used to fall over the tackler he met. With the ball, the pads down and a direction held, he goes over to the short steps of a blocker when someone touches him while he stands or steps, below 2.4 m/s, and stays with them up to 3 m/s. If he is running when they meet, he runs on through the hit. He feels the push, puts his feet that much further back, and steps for up to 0.8 m/s more than he has, 2.5 m/s at most. He gets no help while he does it.

What getting low is worth at 60 fps, from `lev.MeasureLow 60 3`, 72 tries each, at `lev.Muscle` 1 and 1.001. How far he gets after the hit before he is down or three seconds are over:

| | Low | Upright |
|---|---|---|
| On the run, tackler at 3 m/s | 2.6 and 3.2 m | 2.1 and 2.3 m |
| On the run, tackler at 4 m/s | 1.6 and 1.7 m | 1.4 and 1.4 m |
| From a stand, tackler at 3 m/s | 0.9 m less ground lost, both times | |
| From a stand, tackler at 4 m/s | 0.3 and 0.6 m less ground lost | |

Another 400 pairs of head-on hits with other starts gave him 0.25 m more, +-0.10. In whole matches a scripted runner who got low just before the hit made 6.1 m a carry against 5.5, 400 carries each, and lost the ball 11 times against 28. A hit from the side is different: he is slower, is caught more often, and loses ground. At 30 fps low is still worse than upright, and at 120 about the same. With the pads held down while he changes direction all the time he trips over his own feet more often: 48 falls in 96 tries of 10 s, against about 3 in 10 with the pads up.

**The help.** One leg at a time cannot yet do all of this, so while a foot is down the runner's trunk also gets help that comes from nowhere: at most 400 N along the ground, 300 N upwards, 500 N·m against tipping and 200 N·m against turning. At full speed it uses roughly 30% of that. In the first second of a 90 degree cut it does 35 to 40% of the change. It is the largest piece of cheating in the game, so:

- it only makes up for what the leg cannot do, and fades out as the body tips over,
- a standing or stepping body gets none, and neither does a falling one,
- **it is off for both while two athletes touch,** even if only a foot catches on someone lying down, and for a quarter of a second after. Hits, tackles and broken tackles are decided without it. `Leverage.Run.NoHelpInAHit` and `NoHelpOverAFallenPlayer` check that.

`HelpForceN` and `HelpTorqueNm` report it, and `lev.Help 0` turns it off to see what is missing.

What comes of it. Measure again with `lev.MeasureRun 60` and `lev.MeasureWeave 60` in the console, also at 30 and 120. The game runs at 60.

| | 30 fps | 60 fps | 120 fps |
|---|---|---|---|
| Top speed | 5.6 to 5.8 m/s | 7.6 to 7.8 m/s | 7.8 to 7.9 m/s |
| Reaches 4 m/s after | 0.8 to 1.0 s | 0.6 to 0.8 s | 0.6 s |
| Turns 45 / 90 / 180 degrees at full speed in about | 0.5 / 1.1 / 1.2 s | 0.6 / 1.4 / 1.6 s | 0.7 / 1.5 / 1.6 s |
| Stops from full speed within | 2.0 to 2.4 m | 3.9 to 5.0 m | 4.3 to 4.8 m |
| Fell in 64 drills: straight, cuts, stops, shoves up to 120 Ns, 10 s of changing direction. Three rounds at 60 fps, one at the others | 6 | 0, 5 and 1 | 1 |
| Fell in 16 drills with the pads down | 0 | 0, 1 and 0 | 1 |
| Falls while changing direction at random all the time | not measured again | every 59 s, 100 tries | not measured again |

From standing he covers the first 9.1 m (10 yards) in 2.0 s and then runs 7.7 m/s (`lev.MeasureDash 60 8`). How soon he answers a key at 60 fps, from `lev.MeasureAnswer 60`. The middle one of eight tries, in milliseconds after the key, without and with quick feet:

| | 1 m/s changed | Half done | Nearly done |
|---|---|---|---|
| Cut 45 degrees | 200, 133 | 567, 350 | 1150, 783 |
| Cut 90 degrees | 167, 117 | 933, 617 | 2017, 1283 |
| Turn back | 167, 100 | 1267, 800 | 2883, 2000 |
| Stop | 183, 117 | 633, 400 | 1200, 950 |

He runs into these cuts at 7.4 m/s. That is why they take longer than the 833 ms of the version before, which ran at less than 6. What made him slow to start was the plan itself and too much time in the air. A 90 degree cut at full speed is still slow: he drifts almost 7 m the old way. Half of it in 0.65 s would need 8 to 9 m/s² all the way, and the real grip between shoe and grass allows 8.3 (0.85, because the engine takes the middle between the 1.0 of the shoe and the 0.7 of the ground).

**Quick feet.** `lev.Push 1`, or key B in one on one. Off by default, and an exception to the rules (decision 19): a second push from nowhere, up to 450 N along the ground on 100 kg, for both players. It is spread over all parts of the body by their weight, so it does not tip him over. It acts on what he still wants to change, and ahead only up to 0.8 of the speed he wants, so he does not get faster than without it. Below 3 to 6 m/s it waits until he faces the new way, unless it is braking him. It is weaker with both feet behind him or his chest far from its lean, and half as strong at 30 fps. It is zero with the pads down, while he is shaken and while two athletes touch, fades in the last 0.15 s before that, and from 1 to 0.5 s before it stops driving him at the other one. All of these are estimates found by trying.

What it does and what it costs:

- In a 90 degree cut 46 to 50% of the change comes from this push and 23% from the help above. His own legs do about a quarter. He does not skate more.
- From standing he has 4 m/s after 0.47 s and covers 9.1 m in 1.76 s. The top speed is the same. He falls no more often than without it, also when he turns right round with the ball: 4 of 96 against 3 of 96.
- **Both arrive about 1 m/s faster and hold on less.** Of the tackles, 44 to 52% are held for a quarter second, against 81%.
- A scripted runner who only runs diagonally away from the defender is tackled in 1 of 60 carries. Without quick feet it is 2 of 60, but he is touched and forced out of bounds more often. So the computer cuts off that way badly either way.
- With it on, `NoHelpInAHit`, `StiffArmGainsGround` and other tests can fail, because the two meet somewhere else.

A change that should not matter at all moves the falls by two or three, so compare more than one run before believing a difference that small.

The planted foot still slides at 0.6 to 1.2 m/s at full speed, and at half that when jogging. At 30 fps it is 0.9 to 2.6 m/s. A real one hardly slides at all.

**Looking.** The head turns first: a runner looks where the player wants to go, someone who waits or chases the ball carrier looks at him. The neck answers the movement of the chest, so the gaze stays level while the body rocks under it. Within 2 m of an opponent, on whichever side, or while he catches himself with a step, he braces his neck instead. Measure with `lev.MeasureAnswer 60`. Looking is only a pose: what he sees changes nothing that he does.

**Reaching.** An arm that goes for something solves where its shoulder and elbow have to be for the hand to get there, and its muscles pull it to that pose. Nothing moves the hand itself. Free hands come up in front when someone comes closer than about a metre. A ball carrier brings his free arm up against anyone that near, at half strength. That is a reflex, not the stiff arm.

**Carrying the ball.** The ball sits in the crook of one arm, against the ribs. A soft link to the forearm stands for the fingers and the squeeze of the arm. It gives a few centimetres and breaks above the carrier's ball grip, which is a fumble. The ball touches the ribs and the arm for real, so when the carrier lands on it they take the load, not the grip. The arm keeps its hold while the body falls.

**Covering the ball.** A carrier who gets low lays his free hand over the ball. While it is there, the hold is twice as strong. Ripping it straight out takes about 30% more than from one arm, because the pull drags the ball out from under the hand. The price is having no arm free to keep a tackler away. The hand leaves the ball while he holds out a stiff arm.

**Stiff arm.** `AthleteStiffArm.cpp`. While a carrier means to keep someone away, his free hand is up beside his helmet, elbow bent and palm to the front, also with nobody near. It waits there until the nearest opponent is about to come within reach. Then it goes out straight at the middle of his chest, and the elbow locks. The muscles are tensed: six times as stiff as in a loose arm, but no stronger. All that keeps the two apart is the palm on the chest, the bones behind it and the carrier's feet, so he is pushed back as hard as he pushes. A strong hit folds the elbow. A tackler can also slide off the hand, go under it or take hold of the arm. Nothing tells his hands to miss. Standing still, the carrier turns his free shoulder ahead, which makes the arm longer. On the run he keeps his shoulders square, because turning them cost him his balance. The free hand cannot cover the ball meanwhile. The ball stays under the same arm, so the other side is open.

What comes of it at 60 fps. Measure again with `lev.MeasureStiffArm 60 free` (also `front`, `ball`, `low`, `run`, `beside`, `alone` and `mix`). First number without the stiff arm, second with it. Ten tries each. The first table was measured before the last change to tackling.

| Tackler thrown at a standing carrier | Got hold, of 10 | Carrier went down, of 10 |
|---|---|---|
| Free side, 1 m/s | 10, 3 | 0, 2 |
| Free side, 2 m/s | 10, 10 | 9, 9 |
| Free side, 3 m/s | 10, 10 | 10, 10 |
| Free side, 4 m/s | 10, 10 | 10, 10 |
| Front, 1 m/s | 10, 10 | 0, 2 |
| Front, 2 to 4 m/s | 10, 10 | 10, 9 to 10 |

| Computer's defender against a runner, starting this far ahead of him and 2.5 m to the side, 24 tries each (`mix 24 7001`) | Carrier went down, of 24 | Carried, m |
|---|---|---|
| Free side, 2.0 m | 14, 13 | 12.0, 12.6 |
| Free side, 2.5 m | 19, 15 | 7.2, 9.9 |
| Free side, 3.5 m | 21, 21 | 5.8, 6.3 |
| Free side, 5.0 m | 23, 24 | 5.4, 4.5 |
| Ball side, 2.0 m | 8, 8 | 15.7, 15.8 |
| Ball side, 2.5 m | 17, 18 | 9.2, 8.4 |
| Ball side, 3.5 m | 21, 22 | 6.7, 6.3 |
| Ball side, 5.0 m | 23, 22 | 5.3, 5.9 |

Single rows move by several falls from seed to seed, so go by the sums. So it keeps off a slow tackler, and it helps against someone who comes from the free side and starts about 2.5 m ahead. On the ball side it does nothing certain. **Against a defender who starts face to face, as in every carry of the game, it costs the runner ground**: 5.7 m without it and 5.5 m with it over 1050 carries each of a scripted runner who cuts 4 m before the defender, and 2.7 m if he cuts at 5.5 m, where he scores in 58% of carries without it. The two close at about 8 m/s, so the hand meets the man only 40 to 60 ms before the bodies do, and the level push at someone who dives in comes back and tips the runner over backwards. Pushing 27 degrees higher cured that, but only because the hand slid off over his shoulder, so it is not in (branch `trial/stiff`). Holding the arm up all the time does not make him fall more: 9 times in 60 tries of changing direction for 10 s with the ball, against 14 without it. It ought to do more than that. Someone who gets hold of the arm still pulls him in. At 30 fps it comes too late to help much.

**Wrapping up.** While a player means to wrap, his arms go wide around the nearest opponent in front of him and close behind his back: around the waist, or around the hips and thighs when his pads are low. He begins with someone less than 53 degrees from straight ahead, goes on reaching until that one is about 100 degrees round, and turns his shoulders up to 40 degrees towards someone who comes past him the other way. He does not do that for someone who runs across in front of him or away from him, because turned shoulders cost him the stride he needs to catch him. Before, his arms dropped as soon as the runner was beside him. A hand or forearm closes only on what it has really touched and is still against. It takes hold of an arm only when that arm has stopped it for a moment. Both arms then pull in with their own muscles. A hand that comes off needs half a second before it can close again. A tackler who falls hangs on, and for two seconds keeps reaching for the one he was already reaching for, whichever way he lands. After that he only keeps the hold he has.

**Giving way.** The back of someone who is hit, and is not wrapping up himself, has 45% of its firmness for 0.2 s and all of it again 0.2 s later, so he bends around the hit instead of taking it like a post. Both numbers are estimates. A tackler who has met the man ahead of him may also put his feet down for 3 m/s² instead of 0.5 and lean on him with 300 N·m. No effect of that has shown in the measurements.

What the last three changes did at 60 fps, over 120 carries of the computer against itself each. Measure again with `lev.MeasureTackles 4 1`:

| | Before | After |
|---|---|---|
| Tackles with both hands on him | 35% | 67% |
| Tackles held for more than half a second | 39% | 67% |
| Holds on for, on average | 0.60 s | 0.83 s |
| Chests apart after the hit, on average | 1.09 m | 0.89 m |
| Still within 0.8 m of each other at the end | 27% | 43% |
| Back of the runner bends by, on average | 18 degrees | 27 degrees |

It counts only tackles that end with the runner down. Since the shoulders stay with the stride in a chase, both hands get hold a little less often: 49% against 58% over about 310 tackles each, and the version before this table had 40% in the same count.

**Where the computer runs to on defense.** It aims at where the runner will be when they meet. It expects him to keep his speed, but to bend back up the field within about 0.7 s, whichever way he cuts now. That time is an estimate. Somebody who cuts wide and keeps going gets past it to the sideline a little more often, but gains hardly any ground there. A straight runner who is chased from the side goes down in 87% of 384 tries.

**Holding and slipping.** A closed hand is a spring of a few centimetres between the hand and a spot on the other body, for the give of fingers, flesh and jersey. The physics limits how hard it can pull, in every step. Pulled along the skin harder than it can hold, the hand drags along like friction: it goes on resisting with four fifths of what it can hold, slides over the part it is on and on to the next, down from the hips over the thigh to the shin, and holds again when the pull lets up. The end of a part stops it only where no other part goes on. It comes off when it is pulled straight away from the body harder than it can hold and has given 5 cm, when there is no skin within 5 cm to slide on to, or when it is dragged along faster than 3 m/s. Nothing decides that a tackle works.

How much a hand can hold depends on what it holds. The most is half of the grip force times this share:

| Hand on | Share | Why |
|---|---|---|
| Chest | 0.55 | Broad and flat, a fistful of jersey |
| Waist | 0.85 | An arm goes around it, and fingers find the belt |
| Hips, thigh | 0.8 | Too thick for a hand, but not for the crook of an arm |
| Shin | 0.95 | A hand hooks right around it |
| Foot | 0.65 | A smooth shoe |
| Arm | 0.69 | A hand closes around it, but it is bare, round and never still |

Hands that meet on the far side of him, no more than 35 cm apart, clasp and hold a quarter more. All of these are estimates, set so that the computer against itself still scores in more than a third of its carries. No measurement of real tackles is behind them. `HoldShare` in `AthleteGrip.cpp` has them all.

`lev.MeasureGrips` follows every hand while the computer plays itself. In four matches 31 of 38 holds slipped before they ended, and half of them lasted longer than 0.3 to 0.5 s, depending on the match. Before hands could slip that was 0.02 to 0.3 s. Only 8 of the 38 slid on to another part, most of them between hips, waist and chest. Mostly the two go down, or the hand comes off, before it gets that far.

**Pads and flesh.** Where two athletes hit each other, they give a little. `AthletePads.cpp` works out in every physics step how far a damped spring of the stiffness of pads and flesh would let two parts sink into each other, and asks the contact solver for that instead of for no overlap at all. The solver still does the pushing, so a contact can only push and keeps its friction. In head-on hits at 10 to 12 m/s the chests sink 4 to 5 cm into each other, and no other two parts with pads sink in deeper. The solver pushes two parts apart by no more than 4.2 cm in one step, and the pads have to reckon with that: before they did, heads sank up to 14 cm into each other at 12 m/s. The ground, the ball, hands and forearms stay as hard as they were. Chaos has soft contacts of its own, but in 5.9 they are unfinished: parts sink in and nothing pushes back. Stiffness and damping are estimates. One tackler thrown at a standing carrier, once each, with `lev.MeasureHits`. `lev.Pads 0` takes the pads off, for the rows without them:

| Hit | | Greatest force | Lasts | Chest of the carrier jolted |
|---|---|---|---|---|
| 4 m/s, head on | without pads | 12.5 kN | 4 ms | 39 g |
| | with pads | 7.3 kN | 25 ms | 19 g |
| 4 m/s, 20 cm to one side | without pads | 11.0 kN | 8 ms | 30 g |
| | with pads | 4.2 kN | 67 ms | 11 g |
| 6 m/s, head on | without pads | 22.0 kN | 12 ms | 71 g |
| | with pads | 9.0 kN | 46 ms | 23 g |

A hit to one side turns the carrier, but his hips, belly and chest turn nearly as one block: at 4 m/s the chest turns 62 degrees and only 6 of them against the hips. His neck bends by 20 degrees.

Unreal reports a broken link only when it breaks in the last substep of a frame. `HasBroken` in `BrokenLink.cpp` asks the solver instead. Use it for any link that can break.

What comes of it, with a standing carrier, at 30, 60 and 120 fps. Measure again with `lev.MeasureArms 60` in the console, also at 30 and 120. `lev.TraceArms` records both bodies in a drill to files. `lev.WrapReach` and `lev.Meet` tune the arms live.

| Carrier shoved from eight sides | Fell, of 48 | Lost the ball, of 48 |
|---|---|---|
| 60 Ns | 0 | 0 |
| 120 Ns | 11 | 0 |
| 180 Ns | 48 | 1 |
| 250 Ns | 48 | 1 |
| 350 Ns | 48 | 3 |

| Tackler thrown at him from 1.3 m | Got hold, of 36 | Carrier went down, of 36 | Lost the ball, of 36 |
|---|---|---|---|
| 1 m/s | 36 | 0 | 0 |
| 2 m/s | 36 | 31 | 0 |
| 3 m/s | 36 | 36 | 0 |
| 4 m/s | 36 | 36 | 7 |

**Blocking.** `AthleteBlock.cpp`. A player who means to block (`bBlock`) turns to the nearest opponent in front of him, with a wide base and bent hips, and moves in short steps. There is no help in it at all, touching someone or not.

- *Feeling a push.* Whatever his legs should have done to his body and did not, the other one took. He puts his feet that much further back, as far as his legs reach.
- *The hands* go inside, on the chest plate, elbows low. They push and never close. They push as hard as his weight ahead of his feet can hold against, so a man who is pushed upright pushes less and gets time to step.
- *Low man wins* because an arm that straightens pushes along itself, from shoulder to hand. From below, that takes weight off the other one's feet and puts it on his own. From above it does the opposite. The code never compares who is lower.
- *Staying square.* A sideways push through a foot that is not right under him also twists him. He cancels that by pushing a little back or forward with the same foot, or one each way with both. The ankle rolls only 15 degrees, so feet that land too far out would stand on their edge and spin.

Three seconds of driving against someone of the same size, from the moment they meet, with `lev.MeasureBlock`, six starts each:

| | Frame rate | The blocker gains | Still up after it: blocker, other |
|---|---|---|---|
| Blocker low, other tall | 30 | 1.62 m | 0 and 2 of 6 |
| Blocker low, other tall | 60 | 1.74 m | 1 and 4 of 6 |
| Blocker low, other tall | 120 | 1.60 m | 2 and 5 of 6 |
| Both half low | 30 | 0.39 m | 5 and 4 of 6 |
| Both half low | 60 | 0.33 m | 6 and 4 of 6 |
| Both half low | 120 | 0.29 m | 6 and 6 of 6 |

So the low man wins the ground, and then usually falls forward within three seconds of driving. In the drill, played by the computer against itself, the rusher reached the spot in 36 of 96 tries: 13 of 32 at 30 fps, 11 at 60 and 12 at 120. He was put down in 53, and the blocker fell in 27. Measure again with `lev.MeasureDrill 4 1 60`.

### What the numbers are based on

Values are for young adults, scaled to 100 kg where the study allows it. Some were read from abstracts or graphs, and no study tested a 100 kg football player, so treat them as a guide.

| Quantity | Published | Source |
|---|---|---|
| Largest shove absorbed without a step | about 22 Ns forward, 15 backward, 15 to 37 sideways | [Emmens 2020](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC7331196/), [Rietdyk 1999](https://uwspace.uwaterloo.ca/handle/10012/461) |
| Largest shove caught with one step | very roughly 80 to 120 Ns forward, 100 sideways, 60 to 100 backward | worked out from lean and pull tests such as [Crenshaw and Kaufman 2014](https://doi.org/10.1016/j.gaitpost.2013.11.006) |
| Trunk, per joint | 420 to 520 N·m backward, 220 to 300 forward | [Stotz 2022](https://doi.org/10.1186/s13102-022-00401-9), [Šarabon 2021](https://doi.org/10.3389/fphys.2021.767941) |
| Hip, per leg | 450 to 500 N·m straightening, 210 to 290 bending | [Anderson 2007](https://stacks.cdc.gov/view/cdc/188754) |
| Knee, per leg | about 300 N·m straightening, 160 to 200 bending | [Anderson 2007](https://stacks.cdc.gov/view/cdc/188754) |
| Ankle, per leg | 175 to 200 N·m toes down, 60 to 70 toes up | [Moreno Catalá 2018](https://doi.org/10.3389/fnins.2018.00436) |
| Ankle bend under load | 30 to 40 degrees | [Akbari 2023](https://doi.org/10.1371/journal.pone.0283150) |

## The capsule player

**Legs.** A damped spring holds the centre of mass at a target height. Getting low shortens it.

**Running.** The player pushes towards a target velocity. The push is limited by muscle, which fades with speed, and by traction. Braking and cutting are limited by traction alone, so heavy players cannot stop quickly.

**Pushing.** In contact, the push is also limited by leverage:

```
max push = weight × lean ÷ contact height   (never more than traction)
```

A low player leans further and pushes lower, so they win against an equal opponent who stands tall.

**Balance.** A limited torque holds the player upright. Past 50 degrees of tilt the player is down and the muscles switch off.

**Wrapping up.** A tackler's arms act as a damped spring that pulls no harder than their grip force. The hold is at the tackler's own height. Below the middle of the runner it also takes his legs away: down to a quarter of his drive and balance is left. If the runner gets 45 cm away from the hold, the tackler slips off. A tackler who falls still hangs on.

**Ball carrying.** The ball is held by a link that breaks above the carrier's ball grip. A break is a fumble.

**Ball flight.** Drag depends on the angle between the nose and the airflow. Air also tries to tip the nose over, and only spin resists it, so a wobbly throw falls short. The ball uses the inertia of a hollow shell, set directly in `AFootball::BeginPlay`. The inertia Chaos derives from the collision spheres is too far off for a spiral to be stable.

## What is still faked

| Simplification | Consequence | Replace with |
|---|---|---|
| A runner is helped to stay level and to move, unless he touches another athlete | He runs, cuts and recovers better than his legs can | Better use of the legs, then `lev.Help 0` for good |
| Quick feet (`lev.Push`, off by default) push a runner from nowhere | He turns and starts sooner than any feet could | Better use of the legs, or a system of its own for running |
| On the run, the push of a leg and the pull that keeps it in shape are each limited to the strength of a joint, but not their sum | For moments a joint does more than its strength, in theory up to twice as much. Held to 1.5 times he fell in 6 of 64 drills, held to 1.3 times in 21 | One limit for both, once the legs waste less |
| On the run, only a foot on the turf carries him, not one that comes down on someone | He has nothing to push with for a moment. It happened about once in eight carries, for two frames | A contact check under each foot |
| On the run, legs pass through each other, and hands and forearms through the thighs and hips | He never trips over his own feet | Finer steering of the swinging leg |
| Only a low carrier who was standing or stepping changes to short steps when he is hit. Everybody else goes on running | He has no answer to a push, and most hits still end with him on the ground | Feeling the push in every stride |
| Running tops out near 7.7 m/s | Slower than a real ball carrier, who reaches 8 to 9 | A stronger, longer stride |
| The ball's air forces are worked out once per frame | A throw flies a little differently at another frame rate | Working them out in every physics step |
| A blocker moves sideways slowly: 0.4 to 0.5 m in the first 1.2 s | A quick rusher gets around him | Better sideways steps |
| A blocker who drives a tall man back usually falls forward within three seconds | He wins the ground but not always the play | Bringing his feet along faster |
| A blocker does not grab, and a rusher has no move with his hands to get rid of the blocker's | Rushing is through him or around him | A hand swipe |
| The capsule player is one rigid shape | No arms, legs or bending. Tackles look like colliding posts | `AAthlete`, in the football lab too |
| He gets the full help of a runner as soon as his hips are 72 cm up, up to 500 N and 540 N·m in the first second and a half | The last bit of getting up is easier than it should be, and so is staying up | Standing up all the way before he runs |
| Getting up is a fixed order of parts, and he does not step over or push off other players | It fails more often than a person's would, and always looks much the same | More ways to get up |
| Held with two hands, he decides not to stand up | He never tries to tear himself loose from the ground | Trying: a hold can slip now, so the hands should decide it, not a count of them |
| He knows about an opponent behind him | He gets ready for someone he cannot see, and braces his neck when that one comes within 2 m | Eyes, as proposed in [VISION](VISION.md) |
| Muscles reach full strength at once and at any speed | Quick moves are a little too strong. Real torque takes time to build and fades with speed | Limits on torque build-up and torque at speed |
| One strength per joint for leaning sideways and turning | Sideways strength is the same as bending strength | A limit per axis |
| The athlete thinks once per frame | Below 30 fps it reacts late and falls more easily | Control inside the physics step |
| The athlete assumes level ground and that its lowest foot is touching it | Lifted off its feet it still tries to push and step | A contact check under each foot |
| Strengths are for a 100 kg athlete | Changing `MassKg` alone gives a body that is too strong or too weak | Strength that scales with size |
| The ball never changes arms | Against someone on the ball side the stiff arm has to reach across the body | Passing it from one arm to the other in front of the belly |
| A closed hand is a spring to a spot on the skin, and what it can hold is a table of estimates | It slips and drags, but cannot hook its fingers, regrip or lose one finger at a time | Fingers and friction |
| Pads and flesh give as one spring for each pair of parts that touch | Hands and forearms are hard, and every other part is equally soft, a helmet as well as a belly | A stiffness for each part |
| The ball jumps into the arm when it is taken, and passes through the carrier's own body until it is tucked | No bobbled handoffs | Physical hands |
| Each foot is one flat box | No heel lift or push off the toes | A toe joint |
| A low hold on the capsule player weakens his legs by a formula | He goes down when held low, but not because his legs are really caught | `AAthlete`, in the football lab too |
| The capsule player's leg force acts through its centre of mass | It has no footwork | `AAthlete`, in the football lab too |
| Lean when pushing comes from a formula | Leverage is right on average, not in detail | Contact forces on the articulated body |
| Catching is automatic within reach | No drops, no contested catches | Physical hands |
| Turf is a flat plane with one friction value | No divots, rain or slipping | Surface friction map |

## Tests

`Leverage.Body.*` checks the jointed athlete: it stands on its own legs, absorbs a 20 Ns shove from any side without a step, catches 50 to 75 Ns by stepping at 30, 60 and 120 fps, brings its feet back together afterwards, throws its arms outwards, goes down from 200 Ns, gets the same shove at any frame rate, and its knees and elbows never bend backwards. Knocked over in four directions it gets up within 8 s and runs on in more than half of the tries (at 30 fps in a few), without any help, and the referee still knows that it was down. No joint works harder than its strength while it gets up, and a moment between two keys does not make it give up. It stays down when it does not want to go anywhere, or when two hands hold it, and it can take hold of someone again after getting up. **That last one, `WrapsAgainAfterGettingUp`, fails for now:** it asks for 4 of 6 tries and gets 3, because he does not get up often enough in time.

`Leverage.Run.*` lets it run, cut and stop at 30, 60 and 120 fps, upright and low and facing several ways, and asks for it to stay up in at least three of four (half at 30 fps, where it falls more), checks that the help stays within its limits, and that there is none while two athletes touch. `Leverage.Run.AnswersQuickly` asks for 4 m/s within a second and for half of a 90 degree cut within 1.1 seconds, in the middle one of eight tries. `PushesHardFromTheFirstStep` asks for 4 m/s within 0.7 s, and within 0.9 s after a stop. `StaysUpWeaving` allows 8 falls in 40 tries of changing direction all the time. `QuickFeetCutSooner` checks that quick feet are worth something, keep to their limit, are zero in touch and do not cost him his feet when he turns right round. `LowDrivesOnThroughAHit` asks a low carrier to go on for more than 1.5 m after a hit and to still move half a second later, and `LowGivesLessGroundFromAStand` compares him with an upright one over 48 tries each.

`Leverage.Posture.*` checks at 30, 60 and 120 fps that the head answers a key within 0.11 s, before the shoulders and then the hips, that the shoulders and arms go against the legs, less when he jogs, that the gaze stays level, and that someone who waits for an opponent bends his knees, watches him and can still take a shove.

`Leverage.Arms.*` puts two of them face to face, turned and away from the origin, mostly at 30, 60 and 120 fps. The ball stays tucked through light shoves, is ripped loose at its grip force, later when a hand covers it, and is an ordinary ball from then on. Both hands take hold of someone a step away, lower for a low tackler, and never of someone out of reach or behind. A hand holds only where it still is, and only the one it says it holds. A falling tackler pulls the other down with him, one who falls without a hold still gets one, a hold breaks at its limit and needs a moment before the next try, letting go frees both, and joints stay human in a hard tackle. A hand dragged down from the front, back or side of the hips passes the rim of the hips and of the thigh, and one dragged up the inner thigh lets go instead of jumping to skin that is far away. One pulled straight off lets go, and one pulled a little less than it can hold does not creep. A tackler with both arms around the legs stays on longer than a single hand on the chest. A hit takes tens of milliseconds, and in head-on hits at 10 to 12 m/s nobody goes through anybody and the two together keep their momentum. Pulled down along the leg harder and harder, a hand slides from the hips over thigh and shin, and goes on holding with about four fifths of what it can. One hand on the hips does not outlast one hand on the chest, although it can hold more: about 1.9 against 2.0 s, over 24 and 36 tries. That was measured once and is not a test. For the hips the runner had a ball under that arm, because otherwise the hand always found his forearm first. A stiff arm keeps a slow tackler from getting hold in time, a fast low one gets through it, it pushes both of them, it leaves the ball to one arm, and letting go brings it back. The arm is up within 0.3 s also with nobody near, and over 64 tries it carries him further past a chaser. A tackler turns his shoulders to a man he runs past, keeps them with his stride in a chase, and tackler and runner go on together after the hit. In that last test only the bend of the back tells the old version from the new one.

`Leverage.Physics.*` checks outcomes: a low player drives back an equal opponent, a heavier tackler takes away more speed, a wrapped runner loses ground, more so when he is held low, running alone never causes a fumble but ripping the ball out does, a throw carries a realistic distance, and a spiral holds its line while an unspun ball tumbles.

`Leverage.Block.*` runs at 30, 60 and 120 fps. The lower of two equal athletes gains ground and both stay up for it, a blocker who shuffles right and left turns back within a second and stays up, nobody gets any help while both are up, a rusher with nobody in front of him gets there in time, and in the drill, all three rates together, both sides win their share. He also has to get at least 0.3 m to each side, and his feet never cross.

`Leverage.Show.*` checks that every sound is clean, that watching, sound and replays change nothing in the physics, that the game goes on soon after the whistle, that one blow makes one sound, and that a replay shows, in slow motion, the hit that led to the tackle and the moment he is down, also after an escape, a long struggle or no hit at all.

`Leverage.Game.*` lets the computer play whole matches against itself. Every match finishes, and both the carrier and the defender win their share. It also checks that keys keep their direction while the camera swings round, and that a player with the ball can start his carry by running.
