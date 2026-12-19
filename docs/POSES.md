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

It was then refitted to 99 stills from 8 drives, seen from the bowler's end, mid-off, side-on and in the nets. One body was fitted to all of them at the same nine moments, so no single clip decides the shot. The recovery after the hold was set by eye from the same stills.

What makes it look like him: hips back and hands close to the body in the stance, the front toe up in the stride, the head over the front knee, a high front elbow, and a finish held with the bat hanging down and its face to the bowler. Then the batter stands up and the back foot comes through.

A second pass, also on 17 December 2026, checked the game frame by frame against the fit and against written research on his technique and on elite front-foot drives. It found the shoulders about 12 degrees too open and the front shoulder too low, so they were turned back side-on with the front elbow high. It also added:

- a small back-and-across trigger before the stride
- a back foot kept closed through the shot, since a turned back foot opens the hips and is the fault he has spoken about
- the bat finishing towards where the ball actually went
- a 0.07 second pause on a perfectly timed drive, so the contact is felt

The bat toe now moves at about 15 m/s at contact. The research gives 16 m/s for international batters, with a peak just before impact.

Sources read: Penn and Spratford's 2012 review of batting biomechanics (University of Canberra), Kohli and Nasser Hussain on Sky Sports (Scroll.in and the Hindustan Times, 2021), and ESPNcricinfo, Sportskeeda and The Quint on his technique. For game feel: Big Ant forums and reviews of Cricket 22 and 24, and guides to hit pause.

A third pass, on 18 December 2026, compared the game frame by frame with a side-on slow-motion drive at the MCG and the bowler's-end replay, filmed from matching cameras at the same moments. The same body tracker measured both, and the drive was corrected over seven rounds:

- the backlift goes back flat towards the keeper at waist height, then loops down, rather than rising high
- the hips stay square to the off side, so the trunk does not lean towards the bowler when seen side-on
- a wider stance, with the head behind the front foot and up
- the bat is vertical by 0.07 seconds before contact
- a taller finish, with the bat hanging straight in front of the face and the back foot dragging up on its toe

Side-on, the trunk angle, head position and stride now match the clip to within a few degrees or centimetres at each moment. `Scripts/` does not hold the comparison tools, which live outside the repository.

A fourth pass, on 19 December 2026, used 3D motion capture instead of 2D stills. [RGB MoCap](https://github.com/toyxyz/toyxyz_RGBMocap) (its experimental macOS branch, with the GVHMR model) rebuilt the whole body in 3D from two side-on slow-motion drives in a compilation the user supplied. Joints were scaled to a 175 cm batter and read in the game's axes: towards the bowler, to the off side, and up. Both drives agreed, and the game was changed where it differed:

- the stride lands 8 cm longer, with the hips following 4 cm forward from just before contact
- the finish is high: the hands end 6 to 11 cm above the shoulders and about 45 cm in front of them, rather than at the chest
- the front elbow points out to the leg side in the finish, and the back elbow points down

RGB MoCap, its models and the footage stay outside the repository. GVHMR and SMPL-X allow only non-commercial use, so the numbers in this pass are fine for this game but not for a game that is sold.

`HipLean` tips the hips, and `Lean` curves the back on top of that. `ReachFor` moves the step, hips and hands towards the line of the ball.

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
