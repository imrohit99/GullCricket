# StarterGame

A minimal Unreal Engine 5.9 C++ project for macOS on Apple silicon.

- `StarterGame.uproject`: project file. Open it with Unreal Editor.
- `Source/`: C++ code. The main module is `Source/StarterGame`.
- `Config/`: project settings.
- `Content/`: assets. Binary assets are stored with Git LFS.

## Requirements

- Unreal Engine 5.9, installed through the Epic Games Launcher
- Xcode 26.1.1. Epic says Xcode 26.4 is not compatible with Unreal.

## Build from the command line

This assumes the launcher's default install location. Change `UE` if yours differs.

```bash
UE="/Users/Shared/Epic Games/UE_5.9"
"$UE/Engine/Build/BatchFiles/Mac/Build.sh" StarterGameEditor Mac Development -project="$PWD/StarterGame.uproject"
```
