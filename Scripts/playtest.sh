#!/bin/bash
# Plays the real game through its own keys, without showing it, and reports anything that went wrong.
#   Scripts/playtest.sh                        every style at 60 frames a second
#   Scripts/playtest.sh Chaos 5 20             one style, 5 matches, at 20 frames a second
#   Scripts/playtest.sh Chaos 5 20 3 "gull.Overs 1"    the same with seed 3 and a console command
#   Scripts/playtest.sh --cover                every style, but every shot is a cover drive along the ground
# GULL_FLAGS adds to the game's command line, such as GULL_FLAGS=-GullCoverOnly for one style.
cd "$(dirname "$0")/.." || exit 1
UE="/Users/Shared/Epic Games/UE_5.9"
OUT="$PWD/Saved/Playtest"
mkdir -p "$OUT"
FAILED=0

run() {
	local log="$OUT/$1-fps$3-seed$4.log"
	"$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/GullCricket.uproject" -game -nullrhi -nosound -nosplash -unattended \
		-benchmark -fps="$3" -GullPlaytest="$1" -GullMatches="$2" -GullSeed="$4" -ExecCmds="$5" $GULL_FLAGS -abslog="$log" > /dev/null 2>&1 &
	local pid=$!
	local waited=0
	while kill -0 $pid 2> /dev/null; do
		sleep 1
		waited=$((waited + 1))
		if [ $waited -gt 420 ]; then
			echo "[$1] did not finish in 7 minutes, so it was stopped"
			kill $pid
			FAILED=1
		fi
	done
	grep -E "PLAYTEST|Ensure condition|Fatal error|Assertion failed" "$log" | sed -E 's/^\[[^]]*\]\[[^]]*\]//; s/LogPlaytest: (Display|Error): //' | grep -v "PLAYTEST MATCH"
	grep -q "PLAYTEST DONE.* 0 kinds of problem" "$log" || FAILED=1
	if grep -qE "Ensure condition|Fatal error|Assertion failed" "$log"; then FAILED=1; fi
}

if [ "$1" = "--cover" ]; then
	GULL_FLAGS="-GullCoverOnly"
	for style in BatFirst Slogger Masher DoubleTapper Holder Greedy Ditherer Skipper Chaos; do
		run $style 3 60 11 "gull.Overs 3"
	done
	run Restarter 8 60 11 "gull.Overs 1"
	run Pauser 3 60 11 "gull.Overs 2"
	run MenuFiddler 6 60 11 "gull.Overs 1"
	run CoverDriver 12 60 12 "gull.Overs 6"
	run BatFirst 2 60 17 ""
	run Chase 2 60 18 ""
	run BatFirst 2 5 13 "gull.Overs 2"
	run BatFirst 2 20 14 "gull.Overs 2"
	run BatFirst 2 30 15 "gull.Overs 2"
	run BatFirst 2 240 16 "gull.Overs 2"
	run Chaos 12 30 19 "gull.Overs 1"
elif [ -n "$1" ]; then
	run "$1" "${2:-3}" "${3:-60}" "${4:-1}" "$5"
else
	for style in BatFirst Chase Slogger Leaver Masher DoubleTapper Holder Greedy Ditherer Skipper WildBowler Chaos; do
		run $style 3 60 1 "gull.Overs 3"
	done
	run Restarter 6 60 1 "gull.Overs 1"
	run MenuFiddler 8 60 1 "gull.Overs 1"
	run Pauser 3 60 1 "gull.Overs 2"
	# Full-length matches, batting first and chasing.
	run BatFirst 2 60 7 ""
	run Chase 2 60 8 ""
	# One-over matches tie often, which tests the eliminator.
	run Leaver 15 60 9 "gull.Overs 1"
	# Slow and fast frame rates, and unusual match lengths.
	run Chase 2 5 2 "gull.Overs 2"
	run Chase 2 20 3 "gull.Overs 2"
	run Chase 2 240 4 "gull.Overs 2"
	run Chaos 12 30 5 "gull.Overs 1"
	run BatFirst 1 60 6 "gull.Overs 12"
fi
[ $FAILED -eq 0 ] && echo "No problems found" || echo "Problems found"
exit $FAILED
