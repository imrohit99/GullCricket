# GullCricket

A box cricket game for macOS on Apple silicon, made with Unreal Engine 5.9. The design and milestones are in [docs/BASELINE.md](docs/BASELINE.md).

## Play

Double-click `Play.command`, or run it from the project folder:

```bash
./Play.command
```

You can also open `GullCricket.uproject` in Unreal Editor and press Play.

| Control | Keyboard and mouse | Controller |
|---|---|---|
| Aim | WASD or arrow keys | Left stick |
| Hit along the ground | Space or left click | A |
| Lofted hit | Shift + Space, or right click | B |
| Run, and again for another | Space or left click, after hitting | A |
| Send the batters back | Q | X |
| Bat first, or bowl first | 1, or 2 | D-pad left, or right |
| Skip the computer's innings, or start the next one | Enter | Menu |
| New match | R | Y |

A match is six overs each, against the computer. The red spot shows where the ball will pitch. Press hit just before the ball reaches you.

For a shorter match, open the console with the ` key, enter `gull.Overs 2`, and start a new match.

## Test

`Scripts/playtest.sh` plays full matches by itself and looks for bugs. The latest results are in [docs/PLAYTEST.md](docs/PLAYTEST.md).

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
