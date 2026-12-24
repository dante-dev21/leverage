# Eyes and bracing

A proposal, not built. It needs a talk first: see the questions at the end.

**The idea.** A player only knows about what he can see. He braces for a hit he sees coming. A hit from outside his view catches him relaxed, so it works better. No code says "blindside": it follows from his muscles not being ready.

## What is there now

- Every joint always pulls with up to its full strength (`AimJoint`, activation 1). So everybody is braced for everything, all the time. That is probably also part of why he looks stiff.
- The computer player always knows where you are, even behind its back, only a little late: 0.38 s on easy, 0.2 s on normal, 0.1 s on hard (`OneOnOneReferee.cpp`).
- The head already turns to where he goes or to his opponent, but only as a pose: what he sees changes nothing. Within 2 m of anybody, seen or not, he braces his neck.

## How it could work

**1. Eyes.** They sit in the head and look where the head really points.

| Zone | From straight ahead | How long until he notices |
|---|---|---|
| Sharp | up to 30° | 0.2 s |
| Corner of the eye | up to 90°, a little less with a helmet on | 0.35 s, and only things that move |
| Blind | beyond that, or behind another body | not at all. He remembers where he last saw someone |

The angles and times are first guesses to look up properly.

**2. Relaxed or braced.** Relaxed muscles hold a pose with less stiffness. When he has noticed someone who will reach him within about 0.4 s, he braces, and only with what a body has:

- joints stiffen, up to the strength they already have and never beyond
- hips sink, the trunk leans into the hit and a foot goes down behind it
- the neck tightens, now only for someone he has seen, and a carrier covers the ball

Bracing costs speed and agility, so staying braced all the time is a bad idea.

**3. The unseen hit.** He is upright, in mid-stride and relaxed. His muscles only stiffen after he feels it, about 0.05 to 0.1 s later. The same hit then moves him further. Nothing is added to it.

**4. The computer uses the same eyes.** It loses sight of a runner behind a blocker, and can be fooled.

## Order of work

1. Eyes that only watch, with a way to draw the cone on the field.
2. Relaxed and braced muscles. Test: the same hit, seen and unseen, at several speeds. The unseen one has to put more players down, and standing and running must not get worse.
3. The computer sees through its own eyes.
4. Blocking, with a third player. In one on one hardly anybody is hit from behind, so this pays off most once there are three or more on the field.

## Questions for the two people making this game

1. **Who braces your player?** He does it himself when *he* sees the hit, or you have to press a key in time, or both: he does it a little, the key does it fully.
2. **You see more than he does.** The camera sits behind him, so you can see a hit he can't. May you warn him by pressing the key, or does he stay unready?
3. **Do you steer his eyes?** They could follow where you run, or you could look around with the mouse or right stick.
4. **Do you want to see the cone** in the game, or only feel it?
5. **Rules.** Real football punishes many blindside blocks and hits to the head. Should there be penalties one day?
