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

## The bones

The players are Rocketbox people, whose bones are called `Bip01-...`. Every limb bone runs along its own X, and elbows and knees are hinges about Z. `CricketerAnim.cpp` keeps them to what a body can do:

- Elbows and knees bend one way only, and fold to about 150 degrees. The upper arm or thigh rolls to face the bend.
- Most of the turn of a palm happens along the forearm. The wrist bends at most 63 degrees.
- Each hand holds the bat from whichever side is easiest on the wrist.
- Shoulder blades follow hands that reach high or far.
- The head turns at most 86 degrees from the chest, and feet turn with the knees.

The playtester reads every joint in every frame, and reports any that goes past these limits.

## The cover drive, from video

The drive is in the style of Virat Kohli's. It was fitted to slow-motion video from the side and from the bowler's end, looked at on 17 December 2026. Only the movement was used. The steps, which work for any other shot:

1. Find a side-on view and a front-on view with the whole body and bat in them. Take stills, closest together around contact.
2. Find the joints in each still with Apple's Vision framework (`VNDetectHumanBodyPoseRequest`). `Scripts/find_joints.swift` does this.
3. Follow a mark on the ground through the stills, to take out the movement of the camera.
4. Fit the skeleton to both views at once: hips, back, shoulders, arms and legs at every still, with the real bone lengths and smooth movement between stills. The side view gives length and height, and the front view gives depth.
5. Read the bat's angle and the lift of the heels by eye, because Vision does not see them.
6. Write each still as one line of the `Drive` table, timed from contact.

What makes it look like him: a long front stride, the head over the front knee, a low back, a high front elbow at contact, the back foot dragging up behind, and a checked finish with the face of the bat shown to the bowler.

`GettingReady` plays the stride and backlift in time with the ball, and `Shot` plays the rest when the player hits. The aim keys turn the swing after contact, so the same drive plays straight, through the covers or to leg. Each extra shot needs its own table.

## Checking a pose

`gull.View "x y z pitch yaw fov"` in the console holds the camera in one place. Places are in centimetres, with the batter near 0 and the bowler's end near +X. These work well:

- Batter, side-on: `75 380 100 -2 -90 42`, or from further back, `85 600 205 -11 -90 30`
- Batter, from the bowler: `480 -40 110 -3 182 36`
- Bowler, side-on: `1680 -480 115 -3 90 46`
- Keeper: `60 300 80 -2 -143 44`
- Fielder: `640 60 110 -2 68 44`

`gull.Shot 38` plays the same shot over and over at 38 degrees to the off side, which helps when comparing it with a video. `gull.Shot -999` stops it.

The playtester cannot tell whether a pose looks right, so look at a recording as well.
