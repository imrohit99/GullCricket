#!/bin/bash
# view.sh name style seed "x y z pitch yaw fov" frames  - stops after that many frames
S=/private/tmp/claude-503/s/958790747095/scratchpad
export DEVELOPER_DIR=/Applications/Xcode_26.1.1.app/Contents/Developer
P=/Users/svedere/UnrealEngine/GullCricket
F=$P/Saved/Playtest/frames; mkdir -p $F
"/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" $P/GullCricket.uproject -game -RenderOffscreen -windowed -ResX=1000 -ResY=800 -ForceRes -unattended -nosplash -nosound -benchmark -fps=${FPS:-30} -GullRecord -GullPlaytest=$2 -GullSeed=$3 -GullMatches=1 -ExecCmds="DisableAllScreenMessages,gull.Overs 1,gull.View $4${5:+,$5}" -abslog="$S/view-$1.log" > /dev/null 2>&1 &
PID=$!
for i in $(seq 1 300); do sleep 1; kill -0 $PID 2>/dev/null || break; n=$(ls $F | wc -l); [ $n -ge $6 ] && break; done
kill $PID 2>/dev/null; wait $PID 2>/dev/null
mv $F $S/frames-$1; ls $S/frames-$1 | wc -l
