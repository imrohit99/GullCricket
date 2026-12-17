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
| Restart | R | Y |

The red spot shows where the ball will pitch. Press hit just before the ball reaches you.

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
