#!/bin/bash
# record.sh NAME SECONDS : plays CoverDriver from the side and saves frames to Saved/Playtest/frames
cd ~/RGBMoCap-work/build/GullCricket || exit 1
export DEVELOPER_DIR=/Applications/Xcode_26.1.1.app/Contents/Developer
rm -rf Saved/Playtest/frames
"/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/GullCricket.uproject" -game -windowed -ResX=960 -ResY=540 -nosound -nosplash -unattended -benchmark -fps=60 -GullPlaytest=CoverDriver -GullMatches=1 -GullSeed=12 -GullCoverOnly -GullRecord -ExecCmds="gull.Overs 1,gull.View 85 600 165 -8 -90 26,gull.Shot 38" -abslog="$PWD/../rec_$1.log" > /dev/null 2>&1 &
pid=$!; sleep "$2"; kill $pid 2>/dev/null; sleep 3
echo frames: $(ls Saved/Playtest/frames 2>/dev/null | wc -l)
