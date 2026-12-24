# Leverage

An original American football game where physics decides the outcome of every play. "Leverage" is a working title.

Built with Unreal Engine 5.9 and C++.

## Start

1. Set up your PC with [docs/SETUP.md](docs/SETUP.md).
2. Build: `powershell -ExecutionPolicy Bypass -File Scripts\Build.ps1`
3. Open: `powershell -ExecutionPolicy Bypass -File Scripts\Edit.ps1`, then press Play.

Play opens the **body lab**: one realistic jointed athlete to push around. Press Tab to switch to the **football lab**.

Click inside the game view first, so it receives your keys.

### Body lab

| Action | Keys |
|---|---|
| Shove | Arrow keys |
| Shove hard | Shift + arrow keys |
| Stand up again | R |
| Move the camera | WASD and mouse |

### Football lab

You are the runner in blue. Three defenders of different sizes come after you.

| Action | Keyboard | Gamepad |
|---|---|---|
| Run | WASD | Left stick |
| Get low | Left Ctrl | Left trigger |
| Wrap up an opponent | Left mouse | X / Square |
| Throw | Space | A / Cross |
| Reset | R | Menu |

## Docs

- [SETUP](docs/SETUP.md): tools and first run
- [ARCHITECTURE](docs/ARCHITECTURE.md): how the code is split
- [PHYSICS](docs/PHYSICS.md): what is simulated, and what is still faked
- [COLLABORATION](docs/COLLABORATION.md): how two people share the project
- [ROADMAP](docs/ROADMAP.md): what comes next
- [DECISIONS](docs/DECISIONS.md): choices made and choices still open
