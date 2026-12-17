# Poses

Every pose is set in code, in `Source/GullCricket/Game/CricketPoses.cpp`, and drawn by `CricketerAnim.cpp`. Only standing at ease and running use animations.

The cover drive was measured from video, as described below. The other poses were set by eye from photographs in these Wikipedia articles, looked at on 16 December 2026: Batting (cricket), Fast bowling, Bowling (cricket), Wicket-keeper, and Fielding (cricket). None of the photographs or video is in this repository.

## What each pose copies

| Pose | What the photographs show |
|---|---|
| Lofted finish | Standing taller, with the hands swinging through over the front shoulder |
| Waiting at the bowler's end | Upright, one hand on a bat that rests on the ground |
| Bowling | Front arm up and ball by the chin, a long stride, a straight arm over a braced front leg, then a deep bend past the front knee |
| Keeper | A deep squat, knees apart, hands low and together, head up |
| Fielder | Wide feet, bent knees, a forward lean, and open hands low |
| Pick-up and throw | One hand down to the ball, then the arm back, a stride, and a follow-through across the body |

## The cover drive, from video

The stance, backlift, drive and finish come from one side-on replay of a cover drive. The steps, which work for any other shot:

1. Find a side-on view with the whole body and bat in it, and take a still every few hundredths of a second, closest together around contact.
2. Find the joints in each still with Apple's Vision framework (`VNDetectHumanBodyPoseRequest`). `Scripts/find_joints.swift` does this.
3. Measure each joint from the back ankle, which does not move. Picture right is the body's +X and up is +Z. In the cover drive one pixel was 0.58 cm.
4. Read the bat's angle by eye, because Vision does not see bats. Read how far things are towards the camera by eye too, because one view cannot show it.
5. Write each still as one line of the `Drive` table, timed from contact.

The aim keys turn the swing after contact, so the same drive plays straight, through the covers or to leg. Each extra shot needs its own table.

## Checking a pose

`gull.View "x y z pitch yaw fov"` in the console holds the camera in one place. Places are in centimetres, with the batter near 0 and the bowler's end near +X. These work well:

- Batter, side-on: `75 380 100 -2 -90 42`, or from further back, `85 600 205 -11 -90 30`
- Batter, from the bowler: `480 -40 110 -3 182 36`
- Bowler, side-on: `1680 -480 115 -3 90 46`
- Keeper: `60 300 80 -2 -143 44`
- Fielder: `640 60 110 -2 68 44`

`gull.Shot 38` plays the same shot over and over at 38 degrees to the off side, which helps when comparing it with a video. `gull.Shot -999` stops it.

The playtester cannot tell whether a pose looks right, so look at a recording as well.
