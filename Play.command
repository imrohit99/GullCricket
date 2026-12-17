#!/bin/bash
# Double-click this file to play GullCricket in a window. Build the project first.
cd "$(dirname "$0")" || exit 1

UE="/Users/Shared/Epic Games/UE_5.9"
XCODE="/Applications/Xcode_26.1.1.app/Contents/Developer"
[ -d "$XCODE" ] && export DEVELOPER_DIR="$XCODE"

if [ ! -d "$UE" ]; then
	echo "Unreal Engine 5.9 was not found at $UE."
	exit 1
fi

"$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/GullCricket.uproject" -game -windowed -ResX=1440 -ResY=900 -nosplash -log=GullCricket.log "$@"
