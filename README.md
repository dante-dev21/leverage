# Leverage

An original American football game where physics decides the outcome of every play. "Leverage" is a working title. It is a hobby project and not for sale.

Built with Unreal Engine 5.9 and C++.

## Start

1. Set up your PC with [docs/SETUP.md](docs/SETUP.md).
2. Build: `powershell -ExecutionPolicy Bypass -File Scripts\Build.ps1`
3. Open: `powershell -ExecutionPolicy Bypass -File Scripts\Edit.ps1`, then press Play.

Play opens **one on one**. Tab goes on to the **body lab**, then the **football lab**, then the **blocking drill**, then back.

Click inside the game view first, so it receives your keys.

### One on one

You are number 27. Carry the ball 20 yards to the gold line, then stop the computer from doing the same. Touching the white line is out of bounds. Five carries each. Most touchdowns wins, then most yards.

| Action | Keyboard | Gamepad |
|---|---|---|
| Run | WASD | Left stick |
| Get low, and cover the ball | Left Ctrl | Left trigger |
| With the ball: stiff arm (hold) | Left mouse | X / Square |
| Without it: wrap up the runner (hold) | Left mouse | X / Square |
| Get up again, unless somebody holds you down | Hold a direction | Hold the left stick |
| New match | R | Menu |
| Skip a replay | Any key | Any button |
| Easy, normal or hard opponent, from the next carry | 1, 2, 3 | |
| Sound on or off | M | |
| Replays on or off | V | |
| Quick feet on or off, off at the start | B | |

**Quick feet** is an experiment: a push from nowhere while nobody touches you, for both players, so that he goes where the key points much sooner. In a sharp cut it does about half of the work. It is there to find out by hand how quick the runner should feel. The screen says so while it is on.

The first carry waits on a page with the rules until you press a key. After that, when you have the ball, start running and the play is on. A level changes how soon the computer reacts and how early it goes for the tackle, never its body.

With the ball: cut early, when he is still 5 to 6 m away. At 4 m he usually gets you. Get low just before someone hits you from the front, most of all when you are standing. When he comes from the side stay tall and run: low you are a little slower. Do not zigzag with it held, you trip more easily. The stiff arm can help a little against someone who chases you, but costs you ground against one who comes straight at you. It is your left arm, and meanwhile that hand cannot cover the ball. On defense: go through the runner, and start wrapping just before you get there.

### Body lab

One jointed athlete to push around.

| Action | Keys |
|---|---|
| Shove (it stumbles and recovers) | Arrow keys |
| Shove hard (it goes down) | Shift + arrow keys |
| Start again on his feet | R |
| Move the camera | WASD and mouse |

### Football lab

You are the runner in blue. Three defenders of different sizes come after you.

| Action | Keyboard | Gamepad |
|---|---|---|
| Run | WASD | Left stick |
| Get low | Left Ctrl | Left trigger |
| Wrap up an opponent, or stiff arm him when you have the ball (hold) | Left mouse | X / Square |
| Throw | Space | A / Cross |
| Reset | R | Menu |

### Blocking drill

You are number 27. In one try you block: keep the computer off the gold spot behind you for four seconds. In the next you rush, and it blocks you. After four tries each way, whoever won more of them wins. A rusher who goes down or touches the line of the lane has lost the try.

| Action | Keyboard | Gamepad |
|---|---|---|
| Step, and drive into him | WASD | Left stick |
| Get low | Left Ctrl | Left trigger |
| Hands on him, when you rush (hold) | Left mouse | X / Square |
| Start again | R | Menu |

A blocker's hands are always up. Stay between him and the spot, and get low before you meet him: the lower one gets under the other and drives him back. As the rusher, go around him early or go through him low.

## Docs

- [SETUP](docs/SETUP.md): tools and first run
- [ARCHITECTURE](docs/ARCHITECTURE.md): how the code is split
- [PHYSICS](docs/PHYSICS.md): what is simulated, and what is still faked
- [COLLABORATION](docs/COLLABORATION.md): how two people share the project
- [ROADMAP](docs/ROADMAP.md): what comes next
- [DECISIONS](docs/DECISIONS.md): choices made and choices still open
