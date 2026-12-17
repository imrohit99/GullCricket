# Box cricket: baseline proposal

Status: approved on 16 December 2026, with every recommendation accepted and the name GullCricket. All four milestones are built and ready to play. They were playtested on 16 December 2026, with results in [PLAYTEST.md](PLAYTEST.md). Tuning is next.

The proposal is a single-player match against the computer: 6 a side, 6 overs an innings, in a netted box where hitting the nets scores runs. We build the rules first, as plain C++ that can be tested without graphics, then put the ball, players and camera on top.

## Decisions needed

| # | Question | Recommendation |
|---|---|---|
| 1 | Who plays? | One player against the computer. Two players on one Mac can come later. |
| 2 | Which camera? | Behind the batter, slightly raised, so you can judge line and length. |
| 3 | Bat only, or bowl too? | Bat only in the first playable version, then add bowling. |
| 4 | What happens when a batter is out? | They leave, as in normal cricket. The alternative is batting in pairs and losing 5 runs per wicket. |
| 5 | What is the game called? | Pick a name now. Renaming the `GullCricket` project gets harder as code and assets grow. |

The house rules below also have defaults you can change. They will be settings, so changing one later is cheap.

## What box cricket usually looks like

Box cricket has no governing body or single rulebook, so venues set their own rules. These are the common patterns in the guides listed under [Sources](#sources).

| Topic | Common practice |
|---|---|
| Box size | About 80 × 40 ft to 120 × 60 ft, with netting on the sides and roof |
| Teams | 6 to 8 a side |
| Innings | 5 to 10 overs, with 6 often given as the most common |
| Bowling limit | 1 or 2 overs per bowler |
| Side net | 1 or 2 fixed runs, or only the runs the batters complete |
| Net behind the bowler | 4 along the ground, 6 on the full |
| Net behind the keeper | Often 1 run, sometimes nothing |
| Roof | Dead ball or out |
| Catch off a net | Usually not out |
| One-bounce, one-hand catch | Allowed at some venues |
| LBW | Usually not given |
| Last batter | Often carries on alone |
| Wides and no-balls | 1 run and bowled again, sometimes with a free hit after a no-ball |
| Tie | One-over eliminator |

Indoor cricket is a separate sport with official rules. It has 8 a side and 16 overs, batters play in pairs, and each dismissal costs 5 runs.

## Proposed rules

### Format

- 6 a side, 6 overs an innings, 6 legal balls an over, 1 over per bowler.
- The box is 30 m long, 15 m wide and 6 m high. The stumps are 18 m apart, shorter than a full 20.12 m pitch. The size and pitch length are our choice and can be tuned.
- The ball behaves like a tennis ball.

### Runs

| Ball off the bat | Runs | Ball still live? |
|---|---|---|
| Hits a side net | 1 | Yes |
| Hits the net behind the bowler after bouncing | 4 | No |
| Hits the net behind the bowler on the full | 6 | No |
| Hits the net behind the keeper | 1 | Yes |
| Hits the roof | 0 | No |

- Touching any net counts as a bounce. A shot that hits a side net and then the net behind the bowler scores 4, not 6.
- Only the best net score counts for each ball. Net scores are not added together.
- Nets score only off the bat. A wide or a bye that reaches a net earns nothing extra.
- Completed runs are added to a side-net or keeper-net score, but not to a 4 or 6.
- Nets score nothing after a fielder has held the ball, so a wild throw into a net is not worth extra.

### Getting out

- **On from the start:** bowled, caught, run out and stumped. A batter can be stumped after missing a lofted shot.
- **Off by default:** LBW, catches off a net, one-bounce catches, and out for hitting the roof.
- **Last batter stands:** the last batter bats alone and always keeps the strike, so an innings ends at 6 wickets. They have nobody to run with, so they score only off the nets.

### Extras and results

- Wides and no-balls cost 1 run and are bowled again. The ball after a no-ball is a free hit.
- On a no-ball or free hit, the batter can only be run out. Off a wide, they can be run out or stumped.
- An innings ends when the overs run out, the side is all out, or the target is passed.
- A tie goes to a one-over eliminator.

## Match logic

### Flow

```text
Toss -> InningsStart -> OverStart -> DeliverySetup -> RunUp -> BallLive -> BallDead
                            ^              ^                                  |
                            |              +------ next ball, same over ------+
                            +------------- over finished ---------------------+
                                                                              |
                        InningsBreak, Eliminator or MatchEnd <- innings over -+
```

### How one ball is scored

1. While the ball is live, the world only reports facts: hit the bat, bounced, hit a side net, was caught, broke the stumps. Each fact is saved in order with a time.
2. When the ball is dead, the rules engine reads the list and the house rules, and returns one result: runs, extras, dismissal, and whether the ball counts.
3. The match state applies that result to the score, the strike, the over and the player figures.

The same list always gives the same score. That makes rules easy to test, and a wrong decision easy to replay from the log.

### Order of checks

1. Wide or no-ball
2. Dismissal, with no-ball and free-hit protection applied
3. Net score, only if the ball came off the bat and nobody was caught
4. Completed runs
5. Change of strike, for an odd number of runs and again at the end of an over
6. End of over, innings or match

## Code structure

C++ holds the rules, ball flight and decisions. Blueprints hold looks, animation, sound and layout.

| C++ class | Job |
|---|---|
| `FHouseRules`, `UHouseRulesAsset` | Every rule and number above, editable without code |
| `FDeliveryEvent`, `FDeliveryResult` | What happened on a ball, and what it was worth |
| `FBoxCricketRules` | Turns events into a result. Uses no world, actors or graphics |
| `FInningsState`, `FMatchState` | Score, wickets, overs, strike, target and player figures |
| `FBallFlight` | Gravity, drag, bounce, spin, nets and stumps |
| `FDeliveryPlanner` | Chooses the computer's line, length, pace and spin |
| `FBattingModel` | Judges timing and works out where the ball goes off the bat |
| `FFieldingTeam` | Six fielders: who goes for the ball, catches, stops and fumbles |
| `FRunningPair` | Both batters running, turning, going back, and who is out of their ground |
| `FComputerBatter` | Picks the computer's shots, its timing and when it runs |
| `FDeliverySim` | Plays one ball from release to dead, so tests can play whole matches |
| `ABoxCricketGameMode` | Runs the match flow |
| `ABoxCricketGameState` | Holds the match state and tells the screen when it changes |
| `ABoxArena`, `ACricketBall`, `ABowlerCharacter`, `AFielderCharacter` | What you see: the box, the ball, the bowler and the fielders |
| `UCricketerBody`, `UCricketerAnim` | One of the Rocketbox people in a kit, with a cap or helmet, and pads and a bat for batters |
| `UGullSounds` | Every sound and when to play it |
| `ABatterPawn` | Cameras, controls and the batter on strike |
| `UScoreboardWidget` | Score, messages and control hints |

`UCricketerAnim` takes an idle and a jog, then bends the body into cricket poses in code: the batting stance and swing, the bowling arm, the keeper's crouch and the throw. There are no Blueprints yet.

### Ball flight

A fast ball at 25 m/s moves about 42 cm in one frame at 60 frames a second, which is several times its own width. It could pass through the bat or stumps between frames. `FBallFlight` moves it in fixed steps of 1/240 second and checks the exact point where its path crosses the stumps.

The bowling marker uses the same code to predict where the ball goes, so it matches the real flight. Fielders will too.

### Batting

- **Aim:** WASD or the left stick picks the direction.
- **Play:** Space for a ground shot, or Shift + Space for a lofted shot. The left and right mouse buttons, or A and B on a controller, do the same.
- **Timing:** within 40 ms is perfect, 90 ms is good, and 150 ms is an edge. Beyond that is a miss. These are starting values to tune by playing.

## Milestones

### 1. One over (first playable)

You face one over from a computer bowler in a plain grey box and see your score.

- The rules engine and match state, with automated tests
- Box, nets, stumps, ball flight and a pitch marker
- One batter with aim, timing, and ground and lofted shots
- Net scoring, bowled, wides and no-balls
- A simple scoreboard and a restart button

It is done when a full over can be played from start to finish, every rule used has a passing test, and it holds 60 frames a second on this MacBook Air.

### 2. Full match

Fielders, catches, two innings, computer batting, a target and a result.

- The fielders are a keeper, the bowler, cover, mid-wicket, long-off and long-on. The keeper catches, stops the ball and takes throws.

When the computer plays itself over 150 simulated matches, a first innings averages about 46 for 3, and the chasing side wins a little over half.

### 3. Running

Running between the wickets, throws, run outs, the keeper and stumpings.

- The button that hits the ball also calls the runs. Another button sends the batters back.
- Fielders throw to whichever end gives the better chance, and keep the ball when there is none. A throw can miss, which gives the batters more runs.
- The ball is dead once a fielder has held it for a moment and nobody is running.

### 4. Bowling and polish

Player bowling, the toss, menus, the eliminator, characters, sound and a finished arena.

- **Bowling:** pick fast, medium, off spin or leg spin, aim the spot, and let go when the bar is full. A well-bowled ball is harder for the computer to time.
- **Toss:** call heads or tails. The winner picks, and the computer usually chooses to chase.
- **Menus:** a main menu with overs, house rules and sound, and a pause menu. Settings are saved.
- **Eliminator:** a tied match goes to one over each with two wickets, and again if that is tied.
- **Looks:** Microsoft Rocketbox people in team kits, in a street of textured buildings. [ASSETS.md](ASSETS.md) lists every source.

## Tests for milestone 1

- Net behind the bowler: 6 on the full, 4 after a bounce, and 4 after touching a side net
- Two nets on one ball count once, at the higher score
- A roof hit scores 0 and ends the ball
- A wide adds 1 and does not use up a ball
- Bowled off a no-ball or free hit is not out
- Strike changes on odd runs and at the end of an over
- The last batter keeps the strike
- The innings ends on overs, on wickets, and as soon as the target is passed

## Machine settings

The target is 60 frames a second on this Mac: M4, 16 GB of memory, no fan.

| Setting | Value | Why |
|---|---|---|
| Lumen lighting and reflections | Off | Expensive, and a small fixed arena can use baked light |
| Nanite and virtual shadow maps | Off | Meant for very detailed scenes |
| Hardware ray tracing | Off | Too heavy for a fanless laptop |
| Anti-aliasing | TAA | Cheaper than the engine's default, TSR |
| Render scale | 75% | Less work for the graphics chip |
| Quality levels | Medium to high | Set in `Config/DefaultGameUserSettings.ini` |
| Frame cap | 60 | Keeps heat and battery use down |
| Shader format | Metal SM6 only | Fewer shaders to build and store |

Measured on the empty default level at 1920 × 1200, with the frame cap off and the editor open in the background:

| | Median frame time | Frames a second |
|---|---|---|
| Before | 22.9 ms | 44 |
| After | 13.8 ms | 73 |

The slowest 5% of frames still took 22 ms or more. These were single runs, and the real game will be heavier, so we will measure again at each milestone.

The finished game, measured at 1920 × 1200: a median of 8.3 ms a frame (about 120 a second) with the cap off, and a steady 60 with it on.

## Dependencies

Nothing more needs downloading for milestone 1. Enhanced Input, UMG for the scoreboard, the AI tools and the test framework all come with Unreal 5.9. The engine's templates also include a mannequin character we can use for placeholder players in milestone 2.

## Sources

- [CricBid: box cricket formats, dimensions and house rules](https://cricbid.in/guides/box-cricket-rules)
- [SportsScorer: what most venues play](https://sportsscorer.in/guides/box-cricket-rules)
- [Squats Que: rules and ground dimensions](https://squatsque.com/box-cricket-rules-and-dimensions/)
- [Wikipedia: indoor cricket](https://en.wikipedia.org/wiki/Indoor_cricket)
