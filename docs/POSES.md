# Poses

Every pose is set in code, in `Source/GullCricket/Game/CricketPoses.cpp`, and drawn by `CricketerAnim.cpp`. Only standing and running use Unreal's own animations.

The poses were set by eye from photographs in these Wikipedia articles, looked at on 16 December 2026: Batting (cricket), Fast bowling, Bowling (cricket), Wicket-keeper, and Fielding (cricket). The photographs are not in this repository.

## What each pose copies

| Pose | What the photographs show |
|---|---|
| Batting stance | Side-on, feet apart, soft knees, hips hinged forward, both hands together on the handle, bat raised behind, head turned to the bowler |
| Shot | A long front stride onto a bent knee, back heel up, head over the ball, high front elbow, and hands finishing high |
| Waiting at the bowler's end | Upright, one hand on a bat that rests on the ground |
| Bowling | Front arm up and ball by the chin, a long stride, a straight arm over a braced front leg, then a deep bend past the front knee |
| Keeper | A deep squat, knees apart, hands low and together, head up |
| Fielder | Wide feet, bent knees, a forward lean, and open hands low |
| Pick-up and throw | One hand down to the ball, then the arm back, a stride, and a follow-through across the body |

## Checking a pose

`gull.View "x y z pitch yaw fov"` in the console holds the camera in one place. Places are in centimetres, with the batter near 0 and the bowler's end near +X. These work well:

- Batter, side-on: `75 380 100 -2 -90 42`
- Batter, from the bowler: `480 -40 110 -3 182 36`
- Bowler, side-on: `1680 -480 115 -3 90 46`
- Keeper: `60 300 80 -2 -143 44`
- Fielder: `640 60 110 -2 68 44`

The playtester cannot tell whether a pose looks right, so look at a recording as well.
