# CLAUDE.md

GullCricket is a C++ project for Unreal Engine 5.9 on macOS (Apple silicon). It has one runtime module, `GullCricket`, in `Source/GullCricket`.

The game is box cricket. The design, rules and milestones are in `docs/BASELINE.md`. The user approved it on 16 December 2026. Build one milestone at a time. All four are done, and tuning by the user is next.

Rendering is tuned for a fanless M4 MacBook Air with 16 GB. Keep Lumen, Nanite, virtual shadow maps and ray tracing off unless the user asks.

## Build and run

Run these from the project root. They assume the engine is at the path below, so check it exists first.

```bash
UE="/Users/Shared/Epic Games/UE_5.9"

# Build the editor target (do this after changing C++)
"$UE/Engine/Build/BatchFiles/Mac/Build.sh" GullCricketEditor Mac Development -project="$PWD/GullCricket.uproject"

# Open the project in Unreal Editor
open -a "$UE/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/GullCricket.uproject"

# Play in a window
./Play.command

# Run the tests without graphics. Look for "Test Completed" lines.
"$UE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/GullCricket.uproject" -ExecCmds="Automation RunTests GullCricket;Quit" -unattended -nullrhi -nosplash -nosound -stdout
```

Run `Scripts/playtest.sh` after changing gameplay. It plays the real game through its keys and reports anything impossible. See `docs/PLAYTEST.md`. Watch a recording too (`-GullRecord` with `-GullPlaytest=<style>`), because the checks cannot see a bad view.

`gull.AutoBat 2` in the console makes the game play itself, which helps when checking a change on screen. `gull.Overs 2` makes the next match two overs each.

Build with Xcode 26.1.1, the version Epic recommends for UE 5.9. It is at `/Applications/Xcode_26.1.1.app`, next to a newer Xcode, and has Apple's Metal Toolchain installed. If `xcodebuild -version` shows another version, run `export DEVELOPER_DIR=/Applications/Xcode_26.1.1.app/Contents/Developer` before building.

## Where things go

- `Source/GullCricket/Rules`: scoring and match state. Keep it free of worlds, actors and graphics.
- `Source/GullCricket/Flight`: ball flight, batting, bowling, fielding, running, the computer batter and one-ball simulation. The same limit applies.
- `Source/GullCricket/Game`: actors, match flow and the scoreboard.
- `Source/GullCricket/Game/CricketPoses.cpp`: every body pose. See `docs/POSES.md` for how to check one.
- `Source/GullCricket/Game/BatterRig.cpp`: the detailed batter rig, bones only so far. See `docs/RIG.md`.
- `Source/GullCricket/Tests`: automation tests. Add one for every rule or flight change.
- `Scripts/create_assets.py`: rebuilds the materials, default rules and level. It overwrites them, so do not run it after editing those by hand.
- `Scripts/create_players.py`: imports the Rocketbox people and fits the idle and jog to them. It needs Unreal's mannequins copied into `Content/Characters/Mannequins` first, and they can be deleted afterwards.
- `Scripts/create_look.py`: imports the downloads in `docs/ASSETS.md` and builds the textured materials. Add `--materials-only` to rebuild just the materials, `--megascans-only` for the Quixel textures and the materials, or `--meshes-only` for our own models and the materials.

## Unreal MCP

`.mcp.json` connects Claude Code to Epic's MCP server inside the editor, at `http://127.0.0.1:8000/mcp`. It only works while Unreal Editor has this project open. If it isn't connected, run `ModelContextProtocol.StartServer` in the editor console.

MCP tools change live assets, so commit before a long editing session.

## Code conventions

- Use Unreal prefixes: `A` for actors, `U` for other UObjects, `F` for structs, `E` for enums.
- Keep UObject references in `UPROPERTY()` members, as `TObjectPtr<>`, so they are not garbage collected.
- Include `<Name>.generated.h` last in any header with `UCLASS`, `USTRUCT` or `UENUM`.
- Add new module dependencies to `Source/GullCricket/GullCricket.Build.cs`.
- `.uasset` and `.umap` files are binary. Change them through the editor or MCP, never as text.

## Git

- Commit and push to `origin` (the private GitHub repo `imrohit99/GullCricket`) after each change the user approves.
- Never force-push, and keep the repo private. It holds Unreal Engine content that must not be shared publicly.
- Record the source and licence of every new asset in `docs/ASSETS.md`.
- Binary assets go through Git LFS. `Binaries`, `Intermediate`, `Saved` and `DerivedDataCache` are generated and ignored.
- Keep the project outside OneDrive, iCloud Drive and other synced folders.
