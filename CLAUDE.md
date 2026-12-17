# CLAUDE.md

StarterGame is a C++ project for Unreal Engine 5.9 on macOS (Apple silicon). It has one runtime module, `StarterGame`, in `Source/StarterGame`.

The game is box cricket. The design, rules and milestones are in `docs/BASELINE.md`. Its status line says whether the user has approved it. Do not write gameplay code before they do.

Rendering is tuned for a fanless M4 MacBook Air with 16 GB. Keep Lumen, Nanite, virtual shadow maps and ray tracing off unless the user asks.

## Build and run

Run these from the project root. They assume the engine is at the path below, so check it exists first.

```bash
UE="/Users/Shared/Epic Games/UE_5.9"

# Build the editor target (do this after changing C++)
"$UE/Engine/Build/BatchFiles/Mac/Build.sh" StarterGameEditor Mac Development -project="$PWD/StarterGame.uproject"

# Open the project in Unreal Editor
open -a "$UE/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/StarterGame.uproject"
```

Build with Xcode 26.1.1, the version Epic recommends for UE 5.9. It is at `/Applications/Xcode_26.1.1.app`, next to a newer Xcode, and has Apple's Metal Toolchain installed. If `xcodebuild -version` shows another version, run `export DEVELOPER_DIR=/Applications/Xcode_26.1.1.app/Contents/Developer` before building.

## Unreal MCP

`.mcp.json` connects Claude Code to Epic's MCP server inside the editor, at `http://127.0.0.1:8000/mcp`. It only works while Unreal Editor has this project open. If it isn't connected, run `ModelContextProtocol.StartServer` in the editor console.

MCP tools change live assets, so commit before a long editing session.

## Code conventions

- Use Unreal prefixes: `A` for actors, `U` for other UObjects, `F` for structs, `E` for enums.
- Keep UObject references in `UPROPERTY()` members, as `TObjectPtr<>`, so they are not garbage collected.
- Include `<Name>.generated.h` last in any header with `UCLASS`, `USTRUCT` or `UENUM`.
- Add new module dependencies to `Source/StarterGame/StarterGame.Build.cs`.
- `.uasset` and `.umap` files are binary. Change them through the editor or MCP, never as text.

## Git

- Commit and push to `origin` (the private GitHub repo `imrohit99/StarterGame`) after each change the user approves.
- Never force-push, and keep the repo private unless the user asks.
- Binary assets go through Git LFS. `Binaries`, `Intermediate`, `Saved` and `DerivedDataCache` are generated and ignored.
- Keep the project outside OneDrive, iCloud Drive and other synced folders.
