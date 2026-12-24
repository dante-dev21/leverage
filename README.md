# Leverage

An original American football game where physics decides the outcome of every play. "Leverage" is a working title.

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
| Wrap up the runner (hold) | Left mouse | X / Square |
| New match | R | Menu |

With the ball: cut late, because the defender commits before reaching you. Get low when you cannot avoid the hit. On defense: go through the runner, and start wrapping just before you get there.

### Body lab

One jointed athlete to push around.

| Action | Keys |
|---|---|
| Shove (it stumbles and recovers) | Arrow keys |
| Shove hard (it goes down) | Shift + arrow keys |
| Stand up again | R |
| Move the camera | WASD and mouse |

### Football lab

You are the runner in blue. Three defenders of different sizes come after you.

| Action | Keyboard | Gamepad |
|---|---|---|
| Run | WASD | Left stick |
| Get low | Left Ctrl | Left trigger |
| Wrap up an opponent (only without the ball) | Left mouse | X / Square |
| Throw | Space | A / Cross |
| Reset | R | Menu |

### Blocking drill

You are number 27. First you block: keep the computer off the gold spot behind you for four seconds. Then you rush, and it blocks you. Four tries each way, and whoever wins more of them wins. A rusher who goes down or touches the line of the lane has lost the try.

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
