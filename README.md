# GullCricket

A box cricket game for macOS on Apple silicon, made with Unreal Engine 5.9. The design and milestones are in [docs/BASELINE.md](docs/BASELINE.md).

## Play

Double-click `Play.command`, or run it from the project folder:

```bash
./Play.command
```

You can also open `GullCricket.uproject` in Unreal Editor and press Play.

### Batting

| Control | Keyboard and mouse | Controller |
|---|---|---|
| Aim | WASD or arrow keys | Left stick |
| Hit along the ground | Space or left click | A |
| Lofted hit | Shift + Space, or right click | B |
| Run, and again for another | Space or left click, after hitting | A |
| Send the batters back | Q | X |

The red spot shows where the ball will pitch. Press hit just before the ball reaches you.

### Bowling

| Control | Keyboard and mouse | Controller |
|---|---|---|
| Fast, medium, off spin, leg spin | 1, 2, 3, 4 | Bumpers and triggers |
| Move the red spot | WASD or arrow keys | Left stick |
| Start the run-up | Space | A |
| Let go of the ball | Space, when the bar is full | A |
| Skip the rest of the innings | Enter | View |

Let go on time and the ball lands on the spot. Early or late is less accurate, and far too late is a no-ball.

### Menus

| Control | Keyboard | Controller |
|---|---|---|
| Pause, or go back | Esc or P | Menu |
| Move and change | Arrow keys | D-pad |
| Choose | Enter or Space | A |
| New match | R | Y |

The main menu sets the overs, the house rules and the sound, and the game remembers them.

## Test

`Scripts/playtest.sh` plays full matches by itself and looks for bugs. The latest results are in [docs/PLAYTEST.md](docs/PLAYTEST.md).

## Assets

Where the models, textures and sounds came from is in [docs/ASSETS.md](docs/ASSETS.md). Keep this repo private, because it holds Unreal Engine content.

## Requirements

- Unreal Engine 5.9, installed through the Epic Games Launcher
- Xcode 26.1.1. Epic says Xcode 26.4 is not compatible with Unreal.
- Git LFS, for the files in `Content`

## Build

This assumes the launcher's default install location. Change `UE` if yours differs.

```bash
UE="/Users/Shared/Epic Games/UE_5.9"
"$UE/Engine/Build/BatchFiles/Mac/Build.sh" GullCricketEditor Mac Development -project="$PWD/GullCricket.uproject"
```
