# GullCricket playtest

Tested on 16 December 2026, on milestones 1 to 3: batting, fielding, a full match, and running.

**Result:** seven bugs found and fixed. After the fixes, the full set of playtests ran again with no problems: 69 matches, 2,143 balls and about 4 hours 20 minutes of play. The 19 automated tests pass too.

## Milestone 4, tested later the same day

Bowling, the toss, menus, pausing, the eliminator and the new characters were playtested with four more styles:

| Style | What it does |
|---|---|
| WildBowler | Lets go of the ball at any moment |
| MenuFiddler | Changes the overs and house rules at random before each match |
| Pauser | Pauses at random moments and moves around the menu |
| Chaos | Now presses the bowling and menu keys too |

More than 170 matches were played, with no scoring, rules or screen problems. Several went to an eliminator, which worked each time. The 20 automated tests pass.

Two things were changed after watching and counting:

- Aiming could put the ball far wide of the stumps, which gave away too many runs. The red spot now stays nearer the stumps, and spin turns a little less.
- The batter's hands did not reach the bat handle, so the grip was moved closer.

Everything below is from the first playtest, on milestones 1 to 3.

## How it was tested

A playtester built into the game presses the game's own keys, one at a time, the way a person would. It plays the real match flow, controls, scoring and screen text. Most runs are not shown on screen, so hours of play take minutes.

On every frame it checks that:

- the score, wickets and balls add up, and never go down
- the right batter is on strike, and nobody who is out is still batting
- a ball scores once, and only while it is live
- only a run out counts on a free hit
- the target and the winner are right
- the scoreboard shows the real score
- nothing gets stuck, and the ball and fielders stay inside the nets
- everyone is back in place before the next ball

I also recorded a match and watched it frame by frame, and checked the screen at 800 × 600 and 2560 × 1080.

## What was tried

| Style | What it does |
|---|---|
| BatFirst, Chase | Plays normal six-over matches |
| Slogger | Lofts every ball, with poor timing |
| Leaver | Never plays a shot |
| Masher | Taps the hit key constantly |
| DoubleTapper | Taps twice for every shot |
| Holder | Holds the hit key down all match |
| Greedy | Runs on every ball, for as long as possible |
| Ditherer | Keeps calling runs and sending the batters back |
| Skipper | Skips the computer's innings at random moments |
| Restarter | Restarts at random moments, including while the ball is live |
| Chaos | Presses and holds every key at random |

Matches were also played at 5, 20, 30 and 240 frames a second, and at 1, 2 and 12 overs.

These situations came up in the final run:

| Situation | Times |
|---|---|
| Free hits, including 8 bowled as a wide or no-ball | 76 |
| Balls faced by the last batter alone | 235 |
| Innings that ended all out | 22 |
| Matches decided by six runs or fewer with no balls left | 12 |
| Ties | 1 |
| Overthrows | 75 |
| Out: bowled, caught, run out, stumped | 136, 74, 83, 18 |

Two automated tests go further without the game running. One plays 120 matches with random house rules and random key presses. The other runs on every one of 3,000 balls.

## Bugs found and fixed

| # | What went wrong | How it was found | Fix |
|---|---|---|---|
| 1 | After a run, the second batter was still jogging back while the bowler ran in. | Normal matches | Both batters are in place before the next ball. |
| 2 | Below 20 frames a second, the bowler moved faster than the match, so the ball did not leave their hand. | 5 and 12 frames a second | The whole game slows down together. |
| 3 | Tapping the hit key twice by accident started a run, and often a run out. | Reading the Masher results | Run calls are ignored for the first 0.2 seconds after a hit. |
| 4 | With more than six overs in the house rules, a bowler could go over their limit. | Checking unusual rules | The limit rises when there are more overs than the bowlers could cover. |
| 5 | After each hit, the keeper stood up in front of the camera and hid the pitch. | Watching the video | The keeper crouches and waits beside the stumps. They still cover a small part of the lower right. |
| 6 | The batter ran with the bat floating by their shoulder. | Watching the video | They carry it low while running. |
| 7 | One wild throw could follow another, so batters once ran six on one ball. | Reading the totals | Fielders throw more carefully after a wild throw. |

Bugs 1, 2, 3, 5 and 7 now have a check in the playtester. Bugs 4 and 7 have automated tests. Bug 6 was only checked by eye.

The playtester itself raised some false alarms while it was being built, such as holding a key when it meant to tap it. Those were faults in the test and not in the game.

## Still open

- **No person has played it.** The key presses go in at the game's input, not through the keyboard or the window. How the timing feels needs a real player.
- **Balance, for the tuning stage.** Fours are rare, at fewer than 2 in every 100 balls when the computer plays itself. The computer won 52 of the 69 matches, though many of those were played badly on purpose.

## Run it again

```bash
Scripts/playtest.sh
```

That plays everything in about five minutes. To try one style, give its name, the number of matches, the frame rate, a seed and a console command:

```bash
Scripts/playtest.sh Chaos 5 30 2 "gull.Overs 1"
```

The same seed gives the same match, so a problem can be replayed. Logs are saved in `Saved/Playtest`.
