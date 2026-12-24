# Leverage

An original American football game where physics decides the outcome of every play. "Leverage" is a working title.

Built with Unreal Engine 5.9 and C++.

## Start

1. Set up your PC with [docs/SETUP.md](docs/SETUP.md).
2. Build: `powershell -ExecutionPolicy Bypass -File Scripts\Build.ps1`
3. Open: `powershell -ExecutionPolicy Bypass -File Scripts\Edit.ps1`, then press Play.

Play opens **one on one**. Tab goes on to the **body lab**, then the **football lab**, then back.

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

The first carry waits on a page with the rules until you press a key. A level changes how soon the computer reacts and how early it goes for the tackle, never its body.

With the ball: cut late, because the defender commits before reaching you. A stiff arm keeps a slow or glancing tackler off, on the side of your free arm only, which is your left. Meanwhile that hand cannot cover the ball. Get low when you cannot avoid the hit. On defense: go through the runner, and start wrapping just before you get there.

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

## Docs

- [SETUP](docs/SETUP.md): tools and first run
- [ARCHITECTURE](docs/ARCHITECTURE.md): how the code is split
- [PHYSICS](docs/PHYSICS.md): what is simulated, and what is still faked
- [COLLABORATION](docs/COLLABORATION.md): how two people share the project
- [ROADMAP](docs/ROADMAP.md): what comes next
- [DECISIONS](docs/DECISIONS.md): choices made and choices still open
