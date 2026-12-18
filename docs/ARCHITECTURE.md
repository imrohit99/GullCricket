# GullCricket: cricket game engine architecture

Status: proposal, 18 December 2026. Plan only. No game code changes until this plan is approved.

## Goal

Turn GullCricket from a box cricket game into a general cricket game engine inside Unreal Engine 5.9, with the core functionality of real cricket. Box cricket stays, but becomes one preset (format + venue) next to a full outdoor ground with a rope, 11 a side, a leather ball, LBW and T20 or ODI style limited overs.

The plan builds on the code that exists today (about 11,000 lines of C++: rules, ball flight, batting, bowling, toss, fielders, running, computer batter, the batter rig, poses, scoreboard, playtester and 20 automated tests). Most of it is kept and generalised rather than rewritten.

Sections 1 to 5 were drafted area by area after reading the current code, and this overview settles where they overlapped.

## Core principles

1. **The simulation is the truth.** Ball, fielders and runners step together in one fixed 240 Hz, world-free C++ simulation, driven by a seeded random stream. Actors, animation, cameras and UI only display it. This is how the code already works (`FDeliverySim`), and it is what makes testing, replays and the third umpire possible.
2. **Facts in, outcome out.** The sim reports facts (pitched, hit pad, edged, crossed rope, bails off, batter grounded). A pure rules engine turns those facts into one ball outcome. Nothing else decides runs or wickets.
3. **One ball-by-ball log.** Every score, scorecard, over strip, result, save and replay is rebuilt from an append-only match log.
4. **Everything a venue or format might change is data.** Formats, venues, ball and pitch types, teams, players, shot and bowler definitions, field placements and difficulty are data assets. Box cricket is just a set of those assets.
5. **Player and computer go through the same door.** A human and an AI both produce a shot intent, a delivery intent, a run call or a captain decision, and the same models resolve them.
6. **Runs well on a fanless M4 MacBook Air.** 60 fps target with a measured budget per system (Section 5C).

## Layers and modules

The single `GullCricket` module is split into modules with one-way dependencies. The first step is a mechanical move, with all tests and a playtest passing before and after.

```
CricketCore  (no Engine dependency; runs headless)
   Rules/   FPlayingConditions, FCricketRulesEngine, IVenueScoring, FMatchLog, FScorecard,
            FMatchController (state machine), FResultCalculator
   Sim/     FBallPhysics, FDeliveryModel, FContactModel, FBallPredictor, FDeliverySim,
            FFieldPlay, FInterceptSolver, FTakeModel, FRunnerPair, FDeliveryRecord
   AI/      ICricketBatterBrain, ICricketBowlerBrain, ICricketCaptainBrain, FMatchSituation
   Commentary/ FCommentaryGenerator
        |
CricketData       data assets (formats, venues, teams, players, shots, bowler types,
                  field placements, difficulty) and SaveGame classes
        |
CricketGameplay   game mode, player controller, Enhanced Input, actors that display the sim,
                  UMatchEventBus, recorder, playtester
        |                         |
CricketPresentation           CricketUI
(animation, rig, MetaHuman,   (HUD, scorecard, CommonUI menus,
 cameras, replays, sound)      view models, commentary feed)

CricketTests (developer module)      GullCricket (thin primary game module)
```

Presentation and UI only listen to `UMatchEventBus` and never change match state. They do not depend on each other.

## Settled overlaps between sections

| Topic | Decision |
|---|---|
| Folder names | Section 1 says `Cricket/`, Section 2 says `Sim/`. Both go into `CricketCore`, as `Rules/` and `Sim/`. |
| Match state types | `FMatchLog` (log) and `FScorecard` (built from the log) replace `FMatchState`. Where Sections 4 and 5 mention `FMatchState`, read `FScorecard`. |
| Per-ball records | `FDeliveryRecord` (sim input: seed, plan, timed inputs, preset ids, tuning hash) is stored inside each `FBallRecord` (rules log entry). Saves, replays and test goldens all use these. |
| Replay buffer | One `FReplayBuffer`: the last 30 seconds of snapshots at 60 Hz for scrubbing and slow motion. Close run outs, stumpings and LBW reviews re-simulate the ball from its `FDeliveryRecord` at the full 240 Hz, so the third umpire sees exact frames without storing them. |
| Throws | Real ball flights with an error cone (Section 4), using the same physics step (Section 2). |
| LBW and edges | The contact model (Section 2) records pad impact point, predicted path to the stumps and edge facts. The rules engine (Section 1) judges them. Umpire error is off by default and is an open question. |
| Animation timing | Code-driven poses, no root motion. Every actor has `EvaluateAt(snapshot, simTime)`, used by live play and replays alike. |
| Navigation | Simple steering inside the sim. No NavMesh, CharacterMovement or Mass for fielders and runners. |

## Match flow in one ball

1. `FMatchController` is in `PreDelivery`. The captain brain (player or AI) has set the bowler and field.
2. The bowler brain produces an `FDeliveryIntent`. `FDeliveryModel` turns it into an `FDeliveryPlan`, including front-foot no-ball.
3. `FDeliverySim` steps the ball. The batter brain reads it through `FBallPredictor` and produces an `FShotIntent`. `FContactModel` resolves bat, pad or body contact.
4. On contact, `FInterceptSolver` assigns fielders jobs. `FTakeModel` resolves catches and stops. Throws fly. `FRunnerPair` runs on calls.
5. The sim emits facts. `FCricketRulesEngine::Resolve` produces an `FBallOutcome`. The controller appends an `FBallRecord` to `FMatchLog` and moves to `BallDead`, `OverEnd`, `InningsBreak` or `Result`.
6. `UMatchEventBus` tells cameras, replays, commentary, HUD and sound what happened. The match save is written.

## What exists vs what is new

| Area | Exists today | New in this plan |
|---|---|---|
| Rules | Box rules resolver, house rules, match and innings state, free hit, eliminator | Leg-byes, penalty runs, LBW, hit wicket, obstructing, boundary scoring, T20/ODI presets, super over, match log as truth, checked state machine |
| Ball physics | Fixed-step flight, bounce, nets, simple spin kick, delivery planner | Ball/pitch/venue specs, Magnus, swing and reverse swing, seam, rope and stumps sweeps, shared predictor |
| Batting | Timing grades, drive and loft, cover drive fitted to video, 333-bone rig | Shot types (defend, drive, loft, pull, cut, sweep), footwork, shot fit, edges and pads, per-zone skill |
| Bowling | Player bowling with aim, computer bowling | Bowler types and variations, release and foot-plant timing, fatigue |
| Fielding | 6 fielders, catches, throws, run outs, stumpings (partly dice-based) | Named field positions as data, intercept jobs, back-ups, relays, skill-based catches, geometric direct hits, 11 fielders |
| Running | Running pair, run outs | Yes/no/wait calls, AI run decider, short runs, overthrows, frame-timed run outs |
| AI | Computer batter | Batter, bowler and captain brains on one situation snapshot, difficulty assets |
| Cameras and replays | Behind-batter camera, debug views | Broadcast camera rig, camera director, replays, slow motion, third umpire |
| UI | One scoreboard widget, menus, toss | HUD, score bug, scorecard, CommonUI menus, view models, commentary |
| Data and saves | Rules in a data struct, settings in ini | Data assets for everything, match resume, career stats, versioned saves |
| Testing | 20 automation tests, fuzz, playtester bot, recording | Module tests, rule tables, golden replays, determinism check, perf CSV, CI on a Mac |

## Phased roadmap

Each phase ends with all tests and a playtest passing, and a short clip for the user to judge. Box cricket must keep playing the same through every phase unless a change is meant.

| Phase | What gets built | Done when |
|---|---|---|
| 0. Foundation | Module split, `FMatchLog` and `FScorecard`, `FMatchController` state machine, `UMatchEventBus`. No gameplay change. | Same tests pass, live score equals a replay of the log, eliminator keeps the original scores |
| 1. Real cricket rules | `FPlayingConditions`, boundary scoring, all extras and dismissals, T20 and ODI presets, super over | Table tests for every rule; a T20 match plays headless to a result |
| 2. Ball physics and full ground | Ball, pitch and venue specs, swing, seam, spin, rope, contact model, predictor; a greybox oval venue | Box preset matches old behaviour within tolerance; leather ball on oval passes physics tests |
| 3. Batting and bowling | Shot types and footwork, bowler types and variations, Enhanced Input (Simple and Pro), player attributes | Every shot type playable; no-balls from foot plant; playtester covers new inputs |
| 4. Fielding and running | Field placements, intercept jobs, catches by skill, real throws, frame-timed run outs, run calls | 11-a-side match plays out; dice rolls removed; match totals back in tuned ranges |
| 5. AI and difficulty | Batter, bowler and captain brains, difficulty assets | Headless AI vs AI matches give believable scores at each difficulty |
| 6. Cameras, replays, animation | Camera director, replays, third umpire, pose libraries for new shots and fielding | Close run out goes upstairs; pose audit passes; replays match live play |
| 7. UI, data, saves | HUD split, CommonUI menus, commentary, match resume, career stats | Full menu flow, resume after quit, stats saved |
| Ongoing | CI on a Mac, nightly fuzz and playtest, perf budget | 60 fps on the M4 Air after 15 minutes |

Phases 0 and 1 come first because everything else reports into the rules and the log. After that, 2 to 4 can partly overlap, since they meet only at the sim's fact events.

## Open questions for the user

1. Is the full outdoor ground the main target, with box cricket kept as a mode? (This plan assumes yes.)
2. Should the umpire ever make mistakes on LBW and edges, with reviews (DRS-style)? Default: no mistakes.
3. Which format matters most for the first full-ground version: T20 or ODI? Default: T20.
4. Two players on one Mac, or online, at any point? The deterministic sim allows it later, but it is not planned now.

---

The detailed design for each area follows.

## 1. Match rules, scoring, and the match state machine

### Exists today

The rules layer is already plain C++ with no world dependency, and it is well tested. That is the right shape to grow from.

| File | What it does now |
|---|---|
| `Source/GullCricket/Rules/DeliveryTypes.h/.cpp` | `FDeliveryEvent` (facts reported during a live ball: `HitBat`, `Bounced`, `HitNet`, `StumpsBroken`, `Caught`, `Fielded`, `RunCompleted`, `RunOut`, `Stumped`, `WideCalled`, `NoBallCalled`), `FDeliveryResult` (bat runs, penalty runs, bye runs, one `EExtraType`, one `EDismissal`, scoring net, next-ball free hit), `ToShortString()` for the over strip. |
| `Source/GullCricket/Rules/BoxCricketRules.h/.cpp` | `FBoxCricketRules::Resolve(Rules, Events, bFreeHit)`: one pass over the events, then the fixed order of checks from `docs/BASELINE.md` (extra, dismissal with protection, net score, completed runs). Net scoring is hard-wired into the resolver. |
| `Source/GullCricket/Rules/HouseRules.h` | `FHouseRules` (players, overs, balls per over, bowler limit, net runs, wide and no-ball runs, free hit, last batter stands, roof/net-catch/one-bounce toggles), `ForEliminator()`, `MakePlayable()`, and `UHouseRulesAsset` (loaded from `/Game/Data/DA_HouseRules_Default`). |
| `Source/GullCricket/Rules/MatchState.h/.cpp` | `FInningsState` (runs, wickets, extras, legal balls, target, striker, non-striker, next batter, bowler, free hit, per-player figures, `ThisOver`), `ApplyDelivery` (scoring, strike swap, new batter placement after run outs, innings end), `StartNextOver` (swap ends, round-robin next bowler with overs left), `FMatchState` (exactly two innings plus `Outcome()`). |
| `Source/GullCricket/Game/BoxCricketGameState.h` | `EMatchPhase` mixes menu, toss, presentation (`DeliverySetup`, `RunUp`) and rules phases (`BallLive`, `BallDead`, `InningsBreak`, `Finished`). Holds `Rules`, `Match`, `Eliminator`, `LastResult`, plus per-ball UI flags. |
| `Source/GullCricket/Game/BoxCricketGameMode.cpp` | Owns the flow: `ScoreBall()` calls `Resolve` then `ApplyDelivery`; `AfterDeadBall()` decides next ball, second innings, eliminator or finish; `StartEliminator()` calls `Match.Start()` again, which throws away the original match scores; `SkipComputerInnings()` loops the same calls. |
| `Source/GullCricket/Tests/RulesTests.cpp`, `MatchTests.cpp`, `OverTests.cpp`, `FuzzTests.cpp` | Net scoring, extras, dismissals, strike, whole-over and whole-match simulations, fuzzed rule combinations (`GullCricket.Rules.Playable`). |

What is missing for general cricket: boundaries (4/6 by rope), LBW, leg-byes, hit wicket, obstructing, caught-and-bowled vs caught credit, 5-run penalties, a fielder or keeper credit on dismissals, maidens, a persistent ball-by-ball log, more than two innings (super overs), explicit bowler choice, margin of victory, and powerplays.

### Proposed design

#### Principles

1. Keep the existing split: the world reports facts, a pure resolver turns facts into one ball outcome, and a fold applies outcomes to the score. Nothing in this layer touches actors.
2. The ball-by-ball log (`FMatchLog`) is the single source of truth. The scorecard, the over strip, the "need X off Y" line and the result are all derived from it. Anything not in the log did not happen.
3. Format, laws and venue are data. Box cricket is a preset, not a code path.

#### Module layout

New folder `Source/GullCricket/Cricket/` (later its own `CricketCore` module, depending only on `Core`/`CoreUObject`):

| Type | Job |
|---|---|
| `FPlayingConditions` | All configuration for one match: format, extras, dismissals, venue scoring, tie-break, fielding restrictions. Replaces `FHouseRules`. |
| `UCricketFormatAsset` | Data asset wrapping `FPlayingConditions`. Presets: `DA_Format_Box6`, `DA_Format_T20`, `DA_Format_ODI`, `DA_Format_Custom`. |
| `IVenueScoring` | Turns boundary or net contacts into runs. Two implementations: `FBoundaryScoring` (rope, 4 or 6) and `FBoxNetScoring` (today's net table, moved out of the resolver). |
| `FCricketRulesEngine` | Static `Resolve(const FBallContext&, TConstArrayView<FDeliveryEvent>) -> FBallOutcome`. Generalised `FBoxCricketRules::Resolve`. |
| `FBallRecord`, `FMatchLog` | Append-only log of everything that changes the score or the state. |
| `FInningsScore`, `FScorecard` | Derived views, built by folding log entries. Replace `FInningsState`/`FMatchState`. |
| `FMatchController` | The state machine. Accepts commands, validates them against the phase, writes log entries, emits notifications. |
| `FResultCalculator` | Reads the scorecard and produces `FMatchResult` and whether a tie-break innings is needed. |

#### Configuration

```cpp
USTRUCT() struct FMatchFormat {
  int32 PlayersPerSide = 11;  int32 OversPerInnings = 20;  int32 BallsPerOver = 6;
  int32 MaxOversPerBowler = 4; bool bNoConsecutiveOvers = true;
  bool bLastBatterStands = false;            // box default true
};
USTRUCT() struct FExtrasRules {
  int32 WideRuns = 1; int32 NoBallRuns = 1; bool bFreeHitAfterNoBall = true;
  bool bLegByesAllowed = true; int32 PenaltyRunValue = 5;
};
USTRUCT() struct FDismissalRules {
  bool bLBW = true; bool bHitWicket = true; bool bStumpedOffWide = true;
  bool bOneBounceCatch = false; bool bNetCatch = false; bool bRoofIsOut = false;  // house only
};
UENUM() enum class ETieBreak : uint8 { None, SuperOver, Eliminator, BoundaryCount };
USTRUCT() struct FFieldingRestriction { int32 FromOver; int32 ToOver; int32 MaxOutsideCircle; };
USTRUCT() struct FPlayingConditions {
  FMatchFormat Format; FExtrasRules Extras; FDismissalRules Dismissals;
  EVenueScoring Scoring = EVenueScoring::Boundary;  FBoxNetRuns NetRuns;  // used only by box
  ETieBreak TieBreak = ETieBreak::SuperOver; int32 MaxTieBreaks = 3;
  TArray<FFieldingRestriction> Powerplays;  // empty means off
  FPlayingConditions ForTieBreak() const;   // 1 over, 2 wickets (box eliminator keeps its 3 players rule)
  void MakePlayable();                      // today's clamps, plus bowler limit vs overs and players
};
```

#### Events and outcome

The world keeps reporting facts only. New facts needed for full cricket:

- `ReachedBoundary { bOnFull }` (outdoor; box keeps `HitNet`).
- `PadImpact { EPitchLine Pitched; bool bImpactInLine; bool bWouldHitStumps; bool bShotOffered; bool bBatFirst }`. The ball flight section computes the projection; the rules only judge it.
- `HitBody` (for leg-byes), `HitWicketByBatter`, `Obstruction { bStriker }`, `HitTwice`, `RunShort`, `DeadBallCalled`, `Overthrow`.
- Every event that involves a fielder carries a `FielderId` so catches, run outs and stumpings can be credited.

```cpp
UENUM() enum class EDeliveryCall : uint8 { Legal, Wide, NoBall };
UENUM() enum class ERunSource   : uint8 { Bat, Bye, LegBye };
UENUM() enum class EDismissalKind : uint8 { None, Bowled, Caught, LBW, RunOut, Stumped, HitWicket,
  ObstructingField, HitBallTwice, TimedOut, RetiredOut, RetiredNotOut, HitRoof };
UENUM() enum class EBoundary : uint8 { None, Four, Six };
USTRUCT() struct FBallOutcome {
  EDeliveryCall Call; int32 CallPenalty;      // the 1 for a wide or no-ball
  ERunSource RunSource; int32 Runs;           // runs completed or boundary allowance
  EBoundary Boundary; int32 PenaltyRuns;      // 5-run awards on this ball
  FDismissalInfo Dismissal;                   // kind, who is out, bowler credit, fielder, which end
  bool bEndsSwapped;                          // computed from crossings, not from run parity alone
  bool bNextIsFreeHit;
  bool CountsAsBallFaced() const { return Call != EDeliveryCall::Wide; }
  bool IsLegal() const { return Call == EDeliveryCall::Legal; }
};
```

`FCricketRulesEngine::Resolve` keeps today's order of checks and adds the new ones:

1. Delivery call: no-ball outranks wide; a ball hit by the bat is never wide.
2. Dismissal, then protection. On a no-ball only run out, obstructing and hit-twice stand. On a free hit the same set stands. On a wide: run out, stumped, hit wicket, obstructing. LBW is judged with the standard order: pitched outside leg is not out, impact outside off with a shot offered is not out, then it must be hitting.
3. Runs: `IVenueScoring` gives the boundary or net value. Completed runs are added for side/keeper nets, ignored for a box straight net, and for an outdoor boundary the batters get the greater of the allowance or completed runs plus the run in progress (Law 19.8).
4. Run source: bat if `HitBat`; leg-bye if the ball hit the body and a shot was offered or the batter took evasive action, otherwise the runs are disallowed; bye otherwise. A wide with runs scores them all as wides; a no-ball keeps bat, bye or leg-bye.
5. Free hit carries if the free-hit ball was itself a wide or no-ball.
6. `bEndsSwapped` from the actual crossings, so short runs and run outs at either end come out right.

#### The ball-by-ball log

```cpp
UENUM() enum class ELogEntryKind : uint8 { MatchStart, Toss, InningsStart, OverStart, Ball,
  PenaltyAward, BatterIn, BatterRetired, BowlerChange, InningsEnd, MatchEnd };
USTRUCT() struct FBallRecord {
  int32 Innings, Over, BallInOver;           // BallInOver counts every delivery, LegalIndex only legal ones
  int32 LegalIndex; int32 BowlerId, StrikerId, NonStrikerId;
  bool bWasFreeHit; FBallOutcome Outcome;
  TArray<FDeliveryEvent> Facts;              // kept for replays and for re-running the resolver in tests
};
USTRUCT() struct FMatchLog { int32 SchemaVersion; FPlayingConditions Conditions; FMatchSetup Setup;
  TArray<FLogEntry> Entries; };              // FLogEntry = kind + payload (ball record or small struct)
```

`FScorecard::Apply(const FLogEntry&)` folds one entry in O(1), so the live game updates incrementally, and `FScorecard::Rebuild(const FMatchLog&)` replays from scratch. A test asserts both give identical results after every match in the fuzz suite. Batter figures gain dismissal text ("c Smith b Jones"), dots, maidens, wides and no-balls per bowler, partnerships and fall of wickets, all derived.

Bowler accounting: concedes bat runs, wides and no-ball penalties; not byes, leg-byes or 5-run awards. Batter faces a ball on everything except a wide.

#### State machine

Rules phases live in `FMatchController`; presentation phases (`DeliverySetup`, `RunUp`, menus, camera pauses) stay in the game mode.

```text
PreMatch -> Toss -> TossDecision -> InningsStart -> OverStart -> PreDelivery -> BallLive -> BallDead
                                        ^              ^            ^                          |
                                        |              |            +---- over not finished ---+
                                        |              +---- OverEnd (swap ends, pick bowler) -+
                                        +-- InningsBreak <-- InningsEnd <----- innings over ---+
InningsEnd (last scheduled innings) -> ResultCheck -> TieBreakSetup -> InningsStart ... | MatchComplete
```

```cpp
UENUM() enum class ECricketPhase : uint8 { PreMatch, Toss, TossDecision, InningsStart, OverStart,
  PreDelivery, BallLive, BallDead, OverEnd, InningsBreak, ResultCheck, TieBreakSetup, MatchComplete };
class FMatchController {
public:
  void Begin(const FPlayingConditions&, const FMatchSetup& Teams);
  bool SubmitToss(ETossCall Call, bool bCoinHeads);  bool ChooseToBat(bool bBatFirst);
  bool ChooseBowler(int32 PlayerId);                 // validated: overs left, not consecutive
  bool ChooseNextBatter(int32 PlayerId);             // default: batting order
  bool Deliver();                                    // PreDelivery -> BallLive, snapshots FBallContext
  FBallOutcome CompleteBall(TConstArrayView<FDeliveryEvent> Facts);  // BallLive -> BallDead, logs it
  bool AwardPenalty(int32 TeamId, int32 Runs, EPenaltyReason Why);
  bool Advance();                                    // BallDead -> next phase, by the rules
  const FScorecard& Scorecard() const; const FMatchLog& Log() const; ECricketPhase Phase() const;
  TMulticastDelegate<void(const FLogEntry&)> OnLogged;  // the game state listens and rebroadcasts
};
```

Every command returns false and changes nothing when called in the wrong phase, which is what tests and a future network host need. Timed-out is the only rule driven by a clock; the controller receives it as a command, never reads time itself.

Bowler policy: at `OverStart` the controller exposes `GetEligibleBowlers()`. The player picks, or the AI picks with `FBowlerSelector` (today's round robin becomes its fallback). `MakePlayable()` guarantees at least one eligible bowler always exists.

Powerplays: `GetFieldingRestriction(OverIndex)` returns the active limit. The fielding section must place fielders inside it; if it reports a violation at release, the engine calls a no-ball. Off when `Powerplays` is empty, which is the box preset.

#### Results

```cpp
UENUM() enum class EResultType : uint8 { InProgress, WonByRuns, WonByWickets, Tie, NoResult };
USTRUCT() struct FMatchResult { EResultType Type; int32 WinnerTeam; int32 Margin;
  int32 TieBreaksPlayed; bool bDecidedByTieBreak; bool bDecidedByBoundaryCount; };
```

Margin by wickets is `WicketsToEndInnings() - Wickets` of the chasing side, so it is correct when the last batter stands. A tie with `TieBreak == SuperOver` appends two one-over innings (side batting second bats first), repeated up to `MaxTieBreaks`, then the result stands as a tie. All innings stay in the log, so the original match score is never lost. No DLS, no follow-on, no multi-day.

#### Presets

| | Box 6 | T20 | ODI |
|---|---|---|---|
| Players, overs, bowler limit | 6, 6, 1 | 11, 20, 4 | 11, 50, 10 |
| Scoring | Box nets | Boundary | Boundary |
| LBW, leg-byes | Off, off | On, on | On, on |
| Last batter stands | Yes | No | No |
| Tie-break | Eliminator | Super over | Super over |
| Powerplays | None | Overs 1-6, 2 out | 1-10: 2, 11-40: 4, 41-50: 5 |

### Changes to existing code

1. `HouseRules.h`: `FHouseRules` becomes the box section of `FPlayingConditions`. Keep `UHouseRulesAsset` as a deprecated asset with `FPlayingConditions ToConditions() const` until `DA_HouseRules_Default` is resaved as `DA_Format_Box6`. The house-rules menu in `ABoxCricketGameMode::ListMenu/ChooseMenuItem` edits `FPlayingConditions` fields instead.
2. `DeliveryTypes.h`: append new `EDeliveryEventType` values and a `FielderId`; keep existing values in place. `FDeliveryResult` is replaced by `FBallOutcome`. `ByeRuns` is ambiguous (byes vs wides vs leg-byes) and is split into `RunSource` + `Runs`. `ToShortString()` moves to `FBallRecord` and learns "lb", "4", "6", "5p".
3. `BoxCricketRules.cpp`: the switch over events becomes `FCricketRulesEngine::Resolve`; the net block moves verbatim into `FBoxNetScoring`. Every assertion in `RulesTests.cpp` must still pass with the Box 6 preset.
4. `MatchState.cpp`: `ApplyDelivery` becomes `FInningsScore::Apply(FBallRecord)`. Strike uses `bEndsSwapped` instead of `RunsThatMoveStrike() % 2`. The new-batter placement after a run out is kept. Fours and sixes come from `Outcome.Boundary`, not from comparing `BatRuns` against net values (today a 4 off a side net plus 3 runs would be miscounted if the net values change). `StartNextOver` loses bowler picking. `FMatchState` becomes `FScorecard` with `TArray<FInningsScore>` and an innings kind (Main, TieBreak).
5. `BoxCricketGameState.h`: `EMatchPhase` keeps only presentation and menu states and adds `ECricketPhase RulesPhase` mirrored from the controller. `Match`, `Rules`, `Eliminator`, `LastResult` become `FScorecard`, `FPlayingConditions`, derived tie-break count, and the last `FBallRecord`. `IsPlayerBatting()` reads the batting team id from the current innings instead of `bSecondInnings != bPlayerBatsFirst`.
6. `BoxCricketGameMode.cpp`: `ScoreBall` becomes `Controller.CompleteBall(Sim.GetEvents())`; `AfterDeadBall`, `StartEliminator`, `FinishMatch` collapse into `Controller.Advance()` plus a switch on the new phase. `SkipComputerInnings` loops `Deliver/CompleteBall/Advance`. `CallToss` and `StartMatch` call `SubmitToss` and `ChooseToBat`. `GullPlaytester` and `ScoreboardWidget` read `FScorecard`.
7. Tests: keep `RulesTests.cpp` and `MatchTests.cpp` as the box regression suite. Add `LawsTests.cpp` (LBW table, leg-byes, hit wicket, obstructing, wide with runs, no-ball plus byes, free hit carry, boundary plus run in progress, penalty runs), `StateMachineTests.cpp` (illegal commands rejected, bowler limits, no consecutive overs, super over sequence), `LogTests.cpp` (incremental fold equals rebuild, log round-trips through serialization).

### Risks and open questions

- **LBW depends on flight prediction.** The rules engine is only as good as the `PadImpact` facts. Agree the fact format with the ball physics section early, and decide whether the umpire is perfect or has a tunable error (a `FUmpireModel` between facts and resolver would keep the engine deterministic).
- **Event ordering.** Facts arriving at the same timestamp (boundary and catch on the rope, run out and boundary) need a stable tie-break order defined by the sim, or replays will diverge.
- **Log schema versioning.** Saved logs and replays break when enums change. Append-only enums and a `SchemaVersion` with an upgrade step are required before any save feature ships.
- **Running laws.** Short runs, a run in progress at the moment of a boundary or run out, and overthrows to the boundary all need crossing data from the running model, which today only reports completed runs.
- **Box rules that are not laws** (roof out, net catch, last batter alone, eliminator with 3 players) stay as flags. The risk is the resolver growing `if (box)` branches; keep them behind `IVenueScoring` and `FDismissalRules`.
- **Penalty runs** need a source of truth for when they apply (ball hitting a helmet on the ground, illegal fielding). Most need fielding and world support; the controller command exists from day one, the triggers can come later.
- **Open:** retired hurt and an injured bowler's incomplete over; whether the player can pick the batting order; whether a match can be saved mid-innings (the log makes this cheap, but UI and pawns must rebuild from it); whether `TimedOut` and appeals are modelled at all or umpire decisions stay automatic.


## 2. Ball physics, delivery and shot resolution

This section covers how the ball flies, how a delivery is chosen, how the bat meets the ball, and how all of that becomes plain facts for the rules engine. The aim is one deterministic, world-free simulation that plays both the netted box with a tennis ball and a full ground with a leather ball and a rope.

### Exists today

The current code already follows the right shape: pure C++ with no `UWorld`, fixed steps, and a seeded random stream. It is box-specific in its constants and simple in its physics.

- `Source/GullCricket/Flight/BallFlight.h/.cpp`: `FBallFlight` steps a `FBallState` at 240 Hz (`StepSeconds = 1/240`). It applies gravity and quadratic drag, bounces off five net planes and the turf, rolls the ball when it is slow, and tests the stumps by finding where the path crosses X = 0 so a fast ball cannot tunnel through. Spin is a single `SpinKick` value added to sideways speed at the first bounce. It also offers `PredictAtX`, `PredictFirstBounce` and `AimAt` (a 24-pass bisection on release angle).
- `Source/GullCricket/Flight/BoxGeometry.h`: namespace `GullBox` with hard-coded box size, pitch length (18 m), stump size, crease, ball radius and the contact plane `ContactX = 100`.
- `Source/GullCricket/Flight/DeliveryPlanner.h/.cpp`: `FDeliveryPlanner` turns `FBowlingTuning` (speed, length, line ranges, spin kick, wide and no-ball chance) or a player's chosen spot and release error into an `FDeliveryPlan` (release state, pitch point, no-ball flag, difficulty). It corrects the aim over 4 passes so the line at the stumps matches after spin.
- `Source/GullCricket/Flight/Batting.h/.cpp`: `FBattingModel::Judge` grades a swing as Miss, Edge, Good or Perfect from timing error and whether the ball is within reach. `Strike` turns aim, loft and quality into an exit velocity with seeded scatter. There is no footwork, bat path or contact point on the bat.
- `Source/GullCricket/Flight/DeliverySim.h/.cpp`: `FDeliverySim` owns one ball from release to dead. It runs flight, the swing at the predicted bat arrival time, fielding, throws and running, and records `FDeliveryEvent`s (`Rules/DeliveryTypes.h`): `HitBat`, `Bounced`, `HitNet`, `StumpsBroken`, `Caught`, `WideCalled` and so on. `GetDisplayPosition` interpolates between steps for drawing.
- `Source/GullCricket/Flight/Fielding.cpp` and `ComputerBatter.cpp` predict by copying the ball state and stepping it ahead with the same `FBallFlight::Step`, so predictions match the live ball.
- `Source/GullCricket/Game/CricketBall.h/.cpp`: `ACricketBall` is display only. It never simulates; the game mode moves it to the sim's display position.
- Tests: `Tests/FlightTests.cpp` (aim accuracy, stumps, shot scoring, timing, bowling) and `Tests/FuzzTests.cpp` (whole seeded matches) run without a world.

Limits for a general engine: all geometry is in `GullBox` constants; there is one ball type; no swing, seam or real spin; no pad or body; LBW cannot be judged; throws are lerped, not flown; and there is no boundary rope or ground shape.

### Proposed design

#### Module layout

Keep everything in a world-free `Sim` layer (folder `Source/GullCricket/Sim/`), no `UObject` in the hot path, `FRandomStream` only, fixed 240 Hz step. Unreal types are allowed only for plain data (`FVector`, `TArray`). The game layer reads results and draws them.

```
FBallSpec + FPitchSpec + FVenueGeometry   (data, from presets)
        |
FDeliveryModel  -> FDeliveryPlan (release state + intent)
        |
FBallSim (FBallPhysics::Step, colliders)  -> FBallContact stream
        |
FContactModel (bat, pad, body)            -> new ball state + contact facts
        |
FDeliverySim (orchestrator, existing)     -> FDeliveryEvent list -> rules engine
```

#### Data: ball, pitch and venue

```cpp
struct FBallSpec            // tennis, leather red, leather white, tape ball
{
    float MassKg = 0.057f, RadiusCm = 3.3f;
    float DragCoeff = 0.6f;            // Cd; tennis about 0.6, leather about 0.45
    float LiftPerSpin = 0.0f;          // Magnus scale; small for leather
    float SwingMax = 0.f;              // peak sideways accel from seam, cm/s^2
    FVector2D SwingSpeedBand;          // speeds where conventional swing works
    float Restitution = 0.56f;         // vertical bounce off a standard pitch
    float SeamGrip = 0.f;              // how much a seam-up ball deviates off the pitch
    float WearPerDelivery = 0.f;       // drives reverse swing and lower bounce over an innings
};
struct FPitchSpec  { float Bounce, Pace /*horizontal speed kept*/, Turn /*spin uptake*/, SeamMovement, Variability; };
struct FOutfieldSpec { float RollingFriction, Bounce; };
```

`FVenueGeometry` replaces `GullBox`. It holds pitch length (18 m box, 20.12 m full), crease and stump positions at both ends, and a list of colliders:

```cpp
struct FVenueGeometry
{
    float PitchLength; FStumpsSpec Stumps[2]; float PoppingCreaseX, ReturnCreaseY, WideLineY;
    TArray<FNetPlane> Nets;            // box: 5 planes with ENetType
    TOptional<FBoundaryShape> Boundary;// ground: ellipse or polygon rope, plus sight-screen fence
    float RoofZ = TNumericLimits<float>::Max();
};
```

Box cricket becomes a preset: `Nets` = 5 planes, no `Boundary`, `FBallSpec::Tennis()`, `FPitchSpec::Turf()`. A full ground is `Nets` empty, an elliptical `Boundary` of about 65 m, `FBallSpec::LeatherRed()`. The rules engine (section 3) owns what a net or rope is worth; physics only reports touching it.

#### Ball state and step

```cpp
struct FBallState
{
    FVector Position, Velocity;
    FVector SpinAxisRate;      // rad/s, world space: drives Magnus in the air and turn off the pitch
    FVector SeamAxis;          // unit vector, for swing direction and seam movement
    float Time = 0.f;
    uint16 Bounces = 0;
    EBallPhase Phase;          // Air, Rolling, Held, Dead
};

class FBallPhysics
{
public:
    static constexpr float StepSeconds = 1.f / 240.f;
    static void Step(FBallState&, const FBallContext&, TArray<FBallContact>& Out);
};
struct FBallContext { const FBallSpec* Ball; const FPitchSpec* Pitch; const FVenueGeometry* Venue; FBallColliderMask Colliders; };
```

Forces per step (semi-implicit Euler, same as today):
- Gravity, and drag `-k * |v| * v` with k from `DragCoeff`, radius and air density.
- Magnus `LiftPerSpin * (SpinAxisRate x v)`, small for a leather ball, larger for tennis and tape balls (dip and drift for spinners).
- Swing: a sideways acceleration along `SeamAxis x v`, scaled by a bell curve over `SwingSpeedBand`, by ball wear (sign flips past a wear threshold for reverse swing), and by a per-delivery seeded factor. This is a gameplay model, not CFD, and is tuned rather than derived.

Pitch contact (in the pitch rectangle) uses `FPitchSpec`; outfield contact uses `FOutfieldSpec`. On a bounce:
- Vertical: `vz' = -vz * Restitution * Pitch.Bounce`, plus seeded `Variability` (uneven bounce).
- Along the pitch: keep `Pace` of horizontal speed, minus a share for spin.
- Sideways: spin turn = `Turn * (SpinAxisRate component about the travel direction) * contact time`, replacing today's flat `SpinKick`. Seam movement = `SeamGrip * SeamMovement * seeded sign`, larger when the seam is upright.
- Spin decays at each bounce. Below a roll speed the ball switches to `Rolling` with friction, as today.

Colliders checked each step, all by swept segment so fast balls cannot tunnel:
- Stumps: the existing crossing test, generalised to both ends and to a cylinder per stump, with a "bails dislodged" threshold on impact speed so a feather touch can stay not out.
- Nets: planes with restitution and grip, as today.
- Boundary: segment versus rope shape. Emits `CrossedBoundary { bOnTheFull, Position }`. The ball is not reflected; the rules engine ends it.
- Fence or sight screen beyond the rope: optional reflecting plane, for show only.
- Batter body: capsules for pads and body come from the contact model per step (below), so they move with the batter.

#### Delivery model

`FDeliveryPlanner` becomes `FDeliveryModel` with a richer request:

```cpp
struct FBowlerIntent { EDeliveryStyle Style; FVector2D TargetSpot; float PaceFrac; float SpinFrac; ESwingType Swing; EVariation Variation; /*slower ball, bouncer, yorker, googly, arm ball*/ };
struct FBowlerSkill  { float Accuracy, Pace, Spin, Swing, Consistency; };
struct FReleaseInput { float TimingError; float FrontFootX; };   // front foot decides the no-ball
FDeliveryPlan FDeliveryModel::Plan(const FBowlerIntent&, const FBowlerSkill&, const FReleaseInput&, const FBallContext&, FRandomStream&);
```

Steps: pick release point from the bowler's arm, side of the wicket and height; set spin rate and seam axis from style and variation; scatter the target by skill and release error; solve the release velocity with the existing bisection `AimAt` (now including swing and Magnus because it steps the real physics); then a second line correction pass as `Plan` does today. The no-ball is decided from `FrontFootX` against the popping crease, not a chance roll, for the full format. The plan keeps `PitchPoint`, `Difficulty` and adds predicted `ArrivalAtBat` and `LineAtStumps` for the batting side and AI.

#### Contact model (bat, pad, body)

Replace the timing-only `Judge` with a small geometric model that stays cheap and deterministic:

```cpp
struct FShotInput  { EShotType Shot; /*drive, cut, pull, sweep, defend, leave, ...*/ FVector2D Aim; bool bLofted; EFootwork Foot; /*front, back, down the track*/ float PressTime; float Power; };
struct FBatPose    { FVector SweetSpot; FVector Face; FVector SwingDir; float HalfWidth, Length; };   // at contact time
struct FContactResult { EContactKind Kind; /*Middle, InsideEdge, OutsideEdge, TopEdge, Pad, Body, Miss*/ FVector ExitVelocity; FVector ExitSpin; FVector Point; float Quality; };
```

1. Footwork moves the batter's stance and the contact plane (`ContactX` becomes per-shot: forward for front foot and down the track, back for back foot). This changes the predicted arrival time and the ball's height and line at contact, so playing back to a short ball is easier, as in real cricket.
2. Each shot type defines a bat path: a swept rectangle around the time of contact, from a small data table (`FShotProfile`: plane angle, reach box, ideal ball height and line, power scale, default loft).
3. Timing error moves the bat along its path; line and height error from the ball's real position versus the shot's ideal box give an offset on the face. The offset picks the kind: near the sweet spot is Middle, near a side is an edge, beyond the face is Miss.
4. Exit velocity: reflect the ball's incoming velocity about the face normal with a restitution that falls off away from the sweet spot, add bat speed along `SwingDir` scaled by `Power` and quality, rotate by mistiming (early pulls to leg, late slices to off, as now), and set loft from the face angle plus `bLofted`. Edges get the current behaviour: slower, deflected behind square or into the keeper and slips.
5. If the bat misses, test the ball's path against pad and body capsules for the next few steps. A pad hit records the facts LBW needs: pitch point, impact point, whether the batter was playing a shot, and a projected path to the stumps from `FBallPredictor`.

Seeded scatter stays, but comes from a child stream (`FRandomStream(Hash(Seed, Ball, "contact"))`) so adding a new random draw elsewhere does not change shot outcomes in existing tests.

#### Prediction for AI and fielders

`FBallPredictor` wraps "copy state and step" so everyone uses one path:

```cpp
struct FBallTrajectory { TArray<FBallSample> Samples; /*every Nth step*/ TArray<FBallContact> Contacts; };
FBallTrajectory FBallPredictor::Run(FBallState, const FBallContext&, float MaxSeconds, int32 SampleEvery = 4);
bool FBallPredictor::FirstAt(const FBallTrajectory&, TFunctionRef<bool(const FBallSample&)>, FBallSample& Out);
```

Uses: AI batter reads arrival time, line and bounce height to pick a shot; fielders find the earliest reachable sample (catch on the full, or intercept along the ground); the keeper and slip positions read edge trajectories; LBW uses the same predictor from the pad with the bat and pads removed (hawk-eye style, with an "umpire's call" margin set by the rules). Each prediction is computed once per change of state (release, bat, deflection) and cached on `FDeliverySim`, not every frame.

#### Events to the rules engine

Physics emits facts only. Extend `EDeliveryEventType` with: `Pitched` (first bounce, with position for LBW and wides), `HitPad`, `HitBody`, `Edged` (with kind), `CrossedBoundary` (with `bOnTheFull`), `HitFence`, `BailsOff`. No "entered catch zone" event is needed: catches stay a fielding fact (`Caught` with `bOnTheFull`). `FDeliveryEvent` gains `FVector Position` and a `uint8 Detail` field. Box nets keep `HitNet` with `ENetType`. The rules engine turns these into runs, extras and dismissals, as `FBoxCricketRules::Resolve` does today.

#### Rendering and replay

- The sim never reads a frame time. The game mode calls `FDeliverySim::Advance(DeltaSeconds)`, which runs whole 240 Hz steps and keeps the remainder; `ACricketBall` draws `GetDisplayPosition()` and a spin rotation from `SpinAxisRate` for show. This is the existing pattern and stays.
- A ball is fully replayable from `FDeliveryRecord { Seed, FDeliveryPlan, FShotInput, InputStepIndex, preset ids }`. Player input is stored by step index, not wall time, so replays and multiplayer lockstep give the same result.
- Determinism rules: one thread, fixed order of collider checks, no `FMath::FRand` (only passed-in streams), no physics engine (Chaos) in the sim, and a test that records a hash of the final ball state for a set of seeds and fails if it changes unexpectedly.

#### Testing

Keep `Tests/FlightTests.cpp` and `FuzzTests.cpp` passing on the box preset. Add: swing deflection within a band for each ball type; spin turn grows with pitch `Turn`; no tunnelling through stumps, rope or nets at 160 km/h; edge rates by timing error; LBW projection matches a known path; replay hash tests per preset; and a fuzz run of full-ground matches checking boundaries and catches occur at believable rates.

### Changes to existing code

- `Flight/BoxGeometry.h`: keep the `GullBox` constants but use them only to build `FVenueGeometry::Box()`. All other code reads the venue from `FBallContext`.
- `Flight/BallFlight.*`: becomes `FBallPhysics`. `Step` takes a context; constants move into `FBallSpec`, `FPitchSpec` and `FOutfieldSpec`. `SpinKick` is replaced by `SpinAxisRate`, with a shim that maps the old kick to a spin rate so the box game plays the same while being tuned. `PredictAtX`, `PredictFirstBounce`, `AimAt` move onto `FBallPredictor` and `FDeliveryModel`.
- `Flight/DeliveryPlanner.*`: becomes `FDeliveryModel`. `FBowlingTuning` stays as the computer bowler's ranges and feeds `FBowlerIntent` and `FBowlerSkill`. `ReleasePoint()` stops being a constant.
- `Flight/Batting.*`: `Judge` and `Strike` become `FContactModel::Resolve(ball, shot, bat pose)`. `FBattingTuning` timing windows stay and add per-shot profiles. The box game can keep a "simple" profile that reproduces today's outcomes.
- `Flight/DeliverySim.*`: keeps its role as the orchestrator. It holds a `FBallContext`, calls the contact model at the contact plane, adds pad and boundary handling, and caches predictions. The throw becomes a real flight through `FBallPhysics` (with a seeded accuracy error) instead of a lerp, so overthrows and direct hits come from physics.
- `Rules/DeliveryTypes.h`: new event types and the position and detail fields listed above.
- `Game/CricketBall.*`: add spin rendering and seam orientation for show, and pick the mesh and material from `FBallSpec`.
- `Flight/Fielding.cpp`, `ComputerBatter.cpp`: switch their private step-ahead loops to `FBallPredictor`.

### Risks and open questions

- Floating point determinism across platforms: UE5 `FVector` is double, and compilers may fuse multiply-adds differently on Apple Silicon versus x64. Fine for single player and replays on one machine; cross-platform lockstep multiplayer would need fixed point or strict compiler flags. Decide before multiplayer.
- Tuning versus realism: swing, seam and spin numbers will be tuned by feel. We need a reference table (speeds, typical swing in cm, turn in degrees per pitch type) to tune against, and a debug view showing predicted path and pitch map.
- Bisection aim cost: `AimAt` runs about 24 full predictions per delivery, more with line correction. Fine per ball, but AI that searches many shots per frame needs the sampled trajectory cache or a cheaper analytic first guess.
- Contact model depth: a geometric bat path is more believable but harder to make fair with simple controls. Open question: how much of shot choice the player controls directly (shot type plus direction) versus the game inferring it from direction and footwork.
- LBW in box cricket is off by default; the full format needs it. The projection is physics, but "umpire's call" margins and pitched outside leg are rules settings, owned by section 3.
- Animation sync: the batter animation must reach the contact point at the simulated contact time. The sim must lead and animation must follow (warp or blend), never the reverse.
- Changing `SpinKick` and step order will shift existing seeded test outcomes. Plan a single migration change that updates expected values, guarded by the box-preset compatibility shim.


## 03. Batting, bowling, input and AI decisions

This section covers what the player presses, how a press becomes a shot or a delivery, the attributes that scale the outcome, and how the computer bats, bowls and captains. Physics of flight, rules and scoring belong to other sections; here we only consume `FDeliverySim`, `FBallFlight` and the match state.

### Exists today

- `Source/GullCricket/Flight/Batting.h/.cpp`: `FBattingModel::Judge` grades a swing into `ETimingQuality` (Miss, Edge, Good, Perfect) from `TimingError` against `FBattingTuning` windows (0.04 / 0.09 / 0.15 s) and a reach box. `Strike` turns `FSwing` (2D aim, `bLofted`, timing error) into a velocity: edges fly square or behind, early swings drag to leg, late ones slice to off. One shot shape only; no footwork, no shot type, no per-player skill.
- `Source/GullCricket/Flight/ComputerBatter.h/.cpp`: `FComputerBatter::Face` rolls a timing error (triangular spread scaled by `FDeliveryPlan::Difficulty`), a loft chance boosted by `PressureFor(RunsNeeded, BallsLeft)`, a leave decision for wide balls, and a random gap angle from a fixed list. `WantsToRun` compares throw-in time with run time plus caution. It does not look at the line, length or type of ball.
- `Source/GullCricket/Flight/DeliveryPlanner.h/.cpp`: `EDeliveryStyle` (Fast, Medium, OffSpin, LegSpin), `EReleaseQuality` (Perfect, Good, Loose, Overstepped). `Plan` picks a random ball from `FBowlingTuning` ranges. `PlanChosen` takes the player's spot (length, line) and release error, and scatters the ball on a poor release. Release point is a box-cricket constant. `ClampSpot` hard-codes box dimensions.
- `Source/GullCricket/Game/BatterPawn.h/.cpp`: owns all input. `CreateControls` builds a `UInputMappingContext` in code: an `AimAction` (WASD, arrows, left stick), `LoftAction` (Shift), and one action per `EGullCommand` (Hit, HitLofted, SendBack, Accept, One..Four, Up/Down/Left/Right, Pause). Commands are forwarded to the game mode through `FOnGullCommand`. Also plays the swing (`PlaySwing`, `FollowBall`, `SetTimeToBall`) and shows the aim arrow.
- `Source/GullCricket/Game/BowlerCharacter.h/.cpp`: run-up and action animation only (`StartRunUp(Seconds)`, `GetHandLocation`). The game mode decides the ball.
- `Source/GullCricket/Game/BoxCricketGameMode.h/.cpp`: turn flow and all input interpretation. `HandlePlayCommand` maps Hit to swing, then to run call; One..Four pick `State().Style`; Hit in `DeliverySetup` starts the run-up and a second Hit in `RunUp` calls `LetGo(PhaseTime - (RunUpSeconds - ReleaseLead))`. `TickBowlingAim` moves `Spot` with the aim stick. `TickAutoBat` (cvar `gull.AutoBat`) is a crude test bot. Tuning structs (`FBattingTuning`, `FBowlingTuning`, `FComputerBattingTuning`) are `UPROPERTY` members on the game mode.
- `Source/GullCricket/Game/CricketPoses.h/.cpp`, `BatterRig.h`: one procedural shot `CricketPoses::Shot(From, Time, Lead, Angle, bLofted, Reach)` parameterised by angle and loft, plus stance, getting ready and the bowling action. Right-handed only.

What is good and should be kept: pure, deterministic, `FRandomStream`-driven models that are unit-tested (`Tests/FlightTests.cpp`, `FuzzTests.cpp`) and can be played out headless (`FComputerBatter::PlayOut`). The new design keeps that split: plain C++ models in `Flight/` (renamed `Sim/` by the core section if it chooses), thin actors in `Game/`.

### Proposed design

#### 1. Shot model (batting)

Replace "aim + loft" with an explicit intent that both the player and the AI produce:

```cpp
UENUM() enum class EShotType : uint8 { Leave, Defend, Drive, Loft, Pull, Cut, Sweep, Glance };
UENUM() enum class EFootwork : uint8 { Auto, Front, Back, Advance };

struct FShotIntent
{
    EShotType Type = EShotType::Drive;
    EFootwork Feet = EFootwork::Auto;
    FVector2D Aim = {0, 1};      // direction on the ground, batter's frame (off side positive)
    float Aggression = 0.5f;     // 0 = soft hands, 1 = full power; trades power for edge risk
    float PressTime = 0.f;       // sim time of the button, used for the timing error
};
```

`UShotDefinition` (a `UPrimaryDataAsset`, one per shot type) holds what the shot can do: ideal length band and line band (`FFloatRange` in cm from stumps), allowed aim arc, launch pitch range, power multiplier, base edge risk, preferred footwork, and the pose curve name for `CricketPoses`. `FBattingModel` becomes:

```cpp
struct FContactResult { ETimingQuality Quality; float ShotFit; FVector Velocity; bool bEdge; bool bBeaten; };

static FContactResult Resolve(const FBattingTuning&, const UShotDefinition&, const FShotIntent&,
                              const FBatterSkill&, const FBallState& AtBat, float TimingError, FRandomStream&);
```

`ShotFit` (0..1) scores how well the chosen shot suits the ball: a pull to a full ball or a cut to a ball on the stumps fits badly. The effective timing windows are `Tuning.PerfectWindow * Skill.TimingScale(ShotZone) * Lerp(1, 0.5, 1 - ShotFit) * Lerp(1.2, 0.8, Aggression)`. Poor fit plus aggression raises edge and miss chance, which is where bowled, LBW and caught behind come from (the rules section reads `bBeaten` and the ball position to judge LBW and bowled). Timing grades stay Miss, Edge, Good, Perfect, with a fifth `Early`/`Late` sign carried in the error so the HUD can say "early" or "late". Footwork `Auto` picks front or back from the predicted pitch length; an explicit wrong choice shrinks `ShotFit`. Leave is a real choice: no contact, and if the ball hits the stumps or pad the rules decide.

Left-handed batters mirror the aim X and the pose. This is one flag on `FBatterSkill` and one mirror in `CricketPoses::Shot`.

#### 2. Delivery model (bowling)

```cpp
UENUM() enum class EBowlerType : uint8 { Fast, FastMedium, Swing, OffSpin, LegSpin, LeftArmOrthodox, LeftArmWrist };
UENUM() enum class EDeliveryVariation : uint8 { Stock, Bouncer, Yorker, Slower, Inswing, Outswing, Cutter, Googly, Arm, Flipper, Doosra };

struct FDeliveryIntent
{
    EDeliveryVariation Variation = EDeliveryVariation::Stock;
    FVector2D Target;           // pitch spot: X length, Y line (cm, from the batter's stumps)
    float Effort = 0.8f;        // pace vs accuracy trade, also drains fatigue
    bool bOverTheWicket = true;
    float ReleaseError = 0.f;   // signed seconds, positive is late
    float CreaseError = 0.f;    // front foot landing vs popping crease, positive is over
};
```

`UBowlerTypeDefinition` lists the variations a type may bowl and for each one (`FVariationDef`): speed range, swing or drift amount, spin kick, seam deviation, length bias, accuracy penalty and stamina cost. `FDeliveryPlanner::PlanChosen` becomes `FDeliveryPlanner::Plan(const FDeliveryIntent&, const FBowlerSkill&, const UBowlerTypeDefinition&, const FPitchConditions&, FRandomStream&)`. Release point comes from the bowler's arm, side of the wicket and the venue geometry, not the constant in `ReleasePoint()`. `ClampSpot` takes the pitch length from the venue. The current computer `Plan` becomes the AI bowler choosing an `FDeliveryIntent` and calling the same function, so the player and the computer share one path.

No-ball risk: the run-up has two timed presses. The first ("plant") sets `CreaseError` from a moving foot marker, the second ("release") sets `ReleaseError` as today. `CreaseError > 0` is a front-foot no-ball, decided by the rules section. Higher `Effort` speeds the marker, so bowling flat out costs control. Release quality scatter keeps the current `Perfect/Good/Loose` grades, scaled by `FBowlerSkill::Accuracy` and fatigue.

#### 3. Player attributes

```cpp
USTRUCT() struct FBatterSkill
{
    bool bLeftHanded = false;
    float Zones[8];            // timing scale per shot zone: fine leg, square leg, midwicket, straight, cover, point, third man, lofted
    float VsPace = 1.f, VsSpin = 1.f;
    float Power = 1.f, Temperament = 0.5f, RunningSpeed = 1.f;
};
USTRUCT() struct FBowlerSkill { EBowlerType Type; float Pace, Accuracy, Movement, Variation, Stamina; };
USTRUCT() struct FFitness  { float Energy = 1.f; float RecoverPerOver = 0.15f; };
```

`UCricketerProfile` (data asset or row in a `UDataTable` of `FCricketerRow`) bundles name, kit, `FBatterSkill`, `FBowlerSkill`, fielding numbers and role (opener, keeper, all-rounder). Squads are arrays of profiles in a `UTeamAsset`. Fatigue lives in runtime state (`FPlayerMatchState`) and is updated per ball by the match code: bowling drains by `Effort * StaminaCost`, running drains by runs, rest between overs recovers. Energy below a threshold scales pace and accuracy down.

#### 4. Input (Enhanced Input, assets not code)

Move the mappings out of `ABatterPawn::CreateControls` into editor assets so they can be rebound and shown in UI:

- `IMC_Batting`: `IA_ShotAim` (Axis2D: left stick, WASD), `IA_Shot_Defend/Drive/Loft/Power` (face buttons, mouse, J/K/L/I), `IA_FootFront`/`IA_FootBack` (LB/RB, Q/E; hold while pressing a shot), `IA_Advance` (L3, Shift+W), `IA_Run`, `IA_SendBack`.
- `IMC_Bowling`: `IA_BowlAim` (Axis2D) for the target marker, `IA_Variation` (D-pad cycles, 1..6 keys), `IA_WicketSide`, `IA_Effort` (trigger analog, or hold time), `IA_StartRunUp`, `IA_Plant`, `IA_Release`.
- `IMC_Captain`: field menu, bowling change, declare, review.
- `IMC_Menu`: existing menu navigation.

Shot type is derived from button plus aim, cricket-game style: Drive button with aim straight or cover gives a drive, with aim square off side and back foot gives a cut, with aim leg side and back foot gives a pull, Loft button lifts any of them, Power plus leg-side aim with front foot is a sweep. The table lives in `UShotSelectionMap` (data asset of rows: button, aim arc, footwork, resulting `EShotType`) so it can be tuned and a "simple controls" variant can collapse it to two buttons, like today.

New component `UCricketInputComponent` (on the player controller, not the pawn) swaps mapping contexts by phase and emits `FShotIntent` / `FDeliveryIntent` updates through delegates. A new `ACricketPlayerController` owns it, so the batter pawn no longer owns the camera and input together, and local two-player (pad per player) becomes possible.

#### 5. AI: one interface for player and computer

```cpp
class ICricketBatterBrain  { virtual FShotIntent Decide(const FBallReadout&, const FMatchSituation&, FRandomStream&) = 0;
                             virtual bool WantsRun(const FDeliverySim&, const FMatchSituation&) const = 0; };
class ICricketBowlerBrain  { virtual FDeliveryIntent Decide(const FOverPlan&, const FBatterProfileView&, const FMatchSituation&, FRandomStream&) = 0; };
class ICricketCaptainBrain { virtual FCaptainOrders OnEvent(ECaptainEvent, const FMatchSituation&) = 0; };
```

`FMatchSituation` is a read-only snapshot from the rules section: runs needed, balls left, wickets left, required and current rate, phase (powerplay, middle, death, or session for multi-day), partnership, batter set-ness (balls faced), and the format. `FBallReadout` is what a batter can see after release: predicted pitch point and line at the stumps with noise scaled by skill and difficulty, speed, type.

- `FAIBatter` (replaces `FComputerBatter`): reads the delivery, scores every legal `EShotType` with `ShotFit * SkillZone * RiskTolerance`, where risk tolerance comes from `FMatchSituation` (required rate pressure as in `PressureFor`, reduced as wickets fall, raised in the death phase, reduced for a new batter). Picks aim toward gaps in the current field (from the fielding section's placement list) instead of the fixed `Gaps[]` array. Timing error stays the triangular roll, scaled by skill and difficulty.
- `FAIBowler`: at the start of an over builds an `FOverPlan` (six intents, e.g. stock, stock, bouncer, stock, yorker, slower for death overs) from `UBowlingPlanAsset` templates per bowler type and phase. Each ball it nudges the target toward the batter's weakest zones (lowest `FBatterSkill::Zones`, plus what the batter has struggled with this innings, tracked in `FBatterMatchState`).
- `FAICaptain`: picks the next bowler (respects max overs per bowler and no consecutive overs from the rules section, prefers fresh energy and matchup vs the batter's pace/spin numbers), sets fields by choosing a `UFieldPresetAsset` (attacking, balanced, defensive, death; per bowler type and batter hand) from a `UCaptainPolicyAsset` lookup table, sets batting order (default from profile roles, promotes a hitter when the required rate is high late), rotates strike requests to the AI batter (prefer singles when a weaker batter is at the other end), and for multi-day formats decides declarations with a simple lead-vs-time-left rule.

The human side is the same interfaces backed by input: `FPlayerBatterBrain` returns the intent built by `UCricketInputComponent`. The match code calls the brain without knowing who is behind it, which also lets `gull.AutoBat` and the playtester use the real AI.

#### 6. Difficulty

`UDifficultyAsset` (Easy, Normal, Hard, Legend) holds multipliers only, no logic: player timing window scale, ball readout noise for the AI batter, AI timing spread, AI shot-selection temperature (softmax over shot scores), AI bowler accuracy and plan adherence, captain policy (Easy uses static fields), and assists (show predicted pitch marker, auto footwork, wider release bar). Settings pick one asset; the game mode applies it once at match start.

#### Data flow per ball

1. Captain brain sets bowler and field at over start (on events: over end, wicket, new phase).
2. Bowler brain (or player input) fills `FDeliveryIntent`; `FDeliveryPlanner::Plan` makes `FDeliveryPlan`.
3. Batter brain (or input) fills `FShotIntent` before contact; `FDeliverySim::Swing(Intent)` calls `FBattingModel::Resolve`.
4. Running uses `WantsRun` as today. Outcome goes to rules and scoring.

### Changes to existing code

- `Flight/Batting.*`: add `EShotType`, `EFootwork`, `FShotIntent`, `FContactResult`, `Resolve`. Keep `Judge` and `Strike` as the Drive/Loft path so current tests still pass; `FSwing` becomes a thin adapter until callers move.
- `Flight/DeliveryPlanner.*`: `EDeliveryStyle` maps onto `EBowlerType` plus `EDeliveryVariation`; `PlanChosen` and `Plan` both route through the intent-based `Plan`. `ReleasePoint` and `ClampSpot` read venue geometry instead of constants.
- `Flight/ComputerBatter.*`: becomes `FAIBatter` behind `ICricketBatterBrain`; `PressureFor` moves into a shared `FPressureModel` that also counts wickets.
- `Flight/DeliverySim.*`: `Swing(Aim, bLofted)` gains an overload taking `FShotIntent`; stores `FContactResult`.
- `Game/BatterPawn.*`: remove `CreateControls`, `EGullCommand` handling and `ReadAim`; keep presentation (`PlaySwing` takes `EShotType` and footwork). Add mirror for left-handers.
- New `Game/CricketPlayerController.*` and `Game/CricketInputComponent.*`; `Content/Input/` holds the `IMC_*` and `IA_*` assets. `Config/DefaultInput.ini` unchanged apart from removing anything the code-built context relied on.
- `Game/BoxCricketGameMode.*`: `HandlePlayCommand`, `TickBowlingAim`, `LetGo`, `TickAutoBat` move into the controller and brains. Tuning `UPROPERTY`s move into data assets referenced from the match setup asset, so box cricket is a preset (short pitch, two bowler types, no captain AI fields beyond box positions).
- `Game/BowlerCharacter.*`: take run-up length and pace from `FBowlerSkill`; expose a foot-plant moment for the crease marker; support over/round the wicket and left arm.
- `Game/CricketPoses.*`: add pose curves per `EShotType` (pull, cut, sweep, defend, back-foot variants) and a left-hand mirror. `Shot()` keeps its signature for Drive/Loft.
- Tests: extend `FlightTests` with shot-fit cases (pull to a short ball beats pull to a yorker), `FuzzTests` with AI vs AI full innings at each difficulty checking run rates stay in a band per format.

### Risks and open questions

- Control complexity. Eight shot types plus footwork plus aggression is a lot for a pad. Proposal: ship "Simple" (two buttons, auto footwork, like today) and "Pro" selection maps, both as data, and default to Simple.
- Animation coverage. `CricketPoses` is procedural and hand-posed; each new shot needs a pose curve and must look right for both hands. This is likely the long pole, and may push toward MetaHuman animation assets (see `MetaHumanBatter`).
- LBW and edges need the ball's path past the bat; the contact model must hand the rules section enough (`bBeaten`, ball position at pad) without the batting code knowing the laws. Agree the struct with the rules section.
- Balancing AI. Shot-fit scoring and over plans give plausible decisions, but scoring rates per format need many simulated matches; we rely on headless `PlayOut` staying fast. Keep every AI decision deterministic from `FRandomStream` so failures replay.
- Field-aware aiming depends on the fielding section exposing placements in batter-frame angles; until then the AI batter keeps the fixed gap list.
- Multiplayer: intent structs are small and serialisable, which suits netcode later, but nothing here is replicated yet. Open question whether online play is in scope.
- Open: should the player captain have the same automatic suggestions as the AI (one-press "auto field"), and should difficulty also scale player attributes or only assists?


## 4. Fielding AI, catches, throws, run outs and running between wickets

### Exists today

All fielding and running logic is world-free C++ that runs inside the fixed 240 Hz step of `FDeliverySim` (`FBallFlight::StepSeconds = 1/240`). Actors only display it. This split is the best thing in the current code and the plan keeps it.

- `Source/GullCricket/Flight/Fielding.h/.cpp`
  - `FFieldingTuning`: one set of numbers for the whole side (run speed 480, reaction 0.28 s, reach 70, reach height 220, easy catch 0.95, easy stop 0.98).
  - `EFieldRole`: six hard-coded roles (Keeper, Bowler, Cover, MidWicket, LongOff, LongOn). `FFieldingTeam::HomeOf` holds their spots as literal box coordinates.
  - `FFieldingTeam::PlanChase` steps a copy of the ball forward up to 3.5 s and picks the first fielder who can reach a sample point (reach + run time). Nobody else moves except the keeper and bowler, who walk to the stumps in `CoverStumps`.
  - `Advance` lerps the chaser in a straight line, with no acceleration or turning.
  - `TakeChance` gives one probability from ball speed, stretch, suddenness and run length. `Spill` deflects the ball and makes the fielder wait 0.6 s.
- `Source/GullCricket/Flight/Running.h/.cpp`
  - `FRunningTuning` also holds throwing (throw speed 1500, good throw 0.85, direct hit 0.4, careful throw 0.97) and stumping chance 0.35.
  - `FRunningPair`: two runners on a 1D line along X. `Call` starts a run or asks for another, `SendBack` turns both round, `OutAt(End)` finds who is short of the crease nearer the broken end, `SecondsToSafety` feeds the throw choice. Both batters always move together; there is no separate call per batter, no grounding of the bat, no short run.
- `Source/GullCricket/Flight/DeliverySim.cpp`: owns the ball state machine for fielding: loose ball, held ball (`StepHeldBall`), thrown ball (`StepThrow`). The throw is a lerp along a sine arc to the stumps, then one dice roll decides gathered, direct hit or overthrow. Run outs (`RunOut`) and stumpings (a flat 35 percent roll after a missed lofted shot) are decided the instant the dice land. `ReceiverAt` treats anyone within 150 cm of the stumps as the receiver.
- `Source/GullCricket/Game/FielderCharacter.h/.cpp`: `AFielderCharacter` is a plain `AActor` with a `UCricketerBody`; `GoTo` chases a target at a body speed of 950 so it keeps up with the sim. `APartnerCharacter` reuses it for the non-striker. No CharacterMovement, no NavMesh.
- `Source/GullCricket/Game/BoxCricketGameMode.cpp`: `ShowFielders` and `ShowRunners` copy sim positions onto actors each frame; `HandlePlayCommand` maps keys to `Sim.CallRun()` and `Sim.SendBack()`. Fielders index into the team by `EFieldRole` order.
- Last batter stands: `FInningsState::IsLastBatterAlone()` (in `Rules/MatchState.cpp`) makes the game mode pass no running tuning to `Sim.Begin`, so there is no running at all.
- Tests: `Tests/MatchTests.cpp` has `GullCricket.Flight.Fielding` (cover chases a drive, nobody reaches a high six) and `GullCricket.Flight.Running` (calls, send back, who is out after crossing), plus whole-match tallies (catches, drops, run outs, stumpings). `Tests/OverTests.cpp` checks every ball ends. `docs/PLAYTEST.md` lists the fixes from the playtester bots (careful throw after a wild one, 0.2 s run-call lockout, keeper crouching beside the stumps).

### Proposed design

#### Principles

1. Fielding and running stay in a world-free module (`CricketSim`), stepped at the same fixed 240 Hz as the ball. One `FRandomStream` per delivery, seeded by the match; every random draw happens in a fixed order inside the step. The same seed and the same inputs give the same ball, frame for frame. This is what makes replays, third-umpire checks and the 3,000-ball fuzz tests possible.
2. Ground geometry comes from the ground preset (section on grounds), not from `GullBox` constants. Fielding only asks `IGroundShape` for "is this point inside the field", "distance to boundary" and "where are the stumps".
3. Actors stay views. `AFielderCharacter` gets animation and foot planting, never decisions.

#### Field placements as data

```cpp
UENUM() enum class EFieldPosition : uint8 { Keeper, Bowler, FirstSlip, SecondSlip, Gully, Point, Cover, ExtraCover, MidOff, MidOn, MidWicket, SquareLeg, FineLeg, ThirdMan, LongOff, LongOn, DeepMidWicket, DeepSquareLeg, DeepPoint, SillyPoint, ShortLeg, /*...*/ Custom };

USTRUCT() struct FFieldSpot {
    EFieldPosition Position; // name for commentary and the field editor
    float AngleDeg;          // 0 = straight down the ground, positive = off side for a right-hander
    float Distance;          // from the striker's stumps, cm; or
    float BoundaryFraction;  // 0..1 of the distance to the boundary on that line, for deep spots (used if > 0)
};

UCLASS() class UFieldPlacement : public UPrimaryDataAsset {
    FName Name;                     // "T20 powerplay, pace", "Test new ball", "Box 6-a-side"
    TArray<FFieldSpot> Spots;       // keeper and bowler included
    int32 MaxOutsideCircle = -1;    // checked by the rules module for powerplays, -1 = no limit
};
```

- Spots are polar and side-relative, so one asset works for both a right- and left-handed striker (mirror the angle) and for any ground size (deep spots scale to the boundary). The box preset becomes a 6-spot asset whose spots resolve to today's `HomeOf` numbers; a test pins that.
- `UFieldPlanBook` maps (format phase, bowler type, match situation) to a placement: powerplay vs middle vs death, pace vs spin, attacking vs defensive. The captain AI (bowling section) picks one per over or per ball; the player can pick from a short list between balls.
- `FFieldPlacementResolver::Resolve(const UFieldPlacement&, const IGroundShape&, EHand Striker) -> TArray<FVector>` is pure and unit tested (no spot outside the boundary, keeper behind stumps, circle count).

#### The fielding side at run time

```cpp
struct FFielderSkill { float TopSpeed=700, Accel=900, TurnRateDeg=540, Reaction=0.25f, CatchSafe=0.9f, GroundSafe=0.95f, ArmRange=4500, ThrowSpeed=2600, Accuracy=0.8f, Dive=0.5f; };

struct FFielderState {
    EFieldPosition Spot; FVector2D Pos, Vel; float Facing;
    EFielderTask Task;       // Hold, Chase, Back, CoverStumps, Receive, Relay, Recover, Celebrate
    FVector2D TaskTarget; float BusyUntil; FFielderSkill Skill;
};

class FFieldingSide {                // replaces FFieldingTeam
public:
    void SetField(const TArray<FVector>& Spots, const TArray<FFielderSkill>& Skills);
    void OnBallStruck(const FBallForecast& Forecast);   // assigns every fielder a task
    void Replan(const FBallForecast& Forecast);         // after a deflection, fumble or overthrow
    void Step(float Dt, const FBallState& Ball);        // steering for all fielders
    int32 GetBallWinner() const;                        // fielder who will meet the ball first
};
```

#### Who goes where when the ball is hit

`FBallForecast` is built once per hit (and after any change to the ball): it runs `FBallFlight::Step` forward up to 6 s on a full ground (3.5 s in the box), keeping one sample every 4 steps: time, position, height, speed, "still in the air", "over the boundary". Cost: about 360 samples, cheap.

For each fielder and each sample, `FInterceptSolver::TimeToReach(Fielder, Point, Height)` uses the steering model below (reaction + accelerate to top speed + turning cost), not a straight-line `Dist / Speed`. The first sample where the fielder arrives before the ball (minus reach, plus dive reach for a fielder rated to dive) is that fielder's intercept. Then:

- Ball winner: the earliest intercept. If the ball is in the air at that sample and reachable below `CatchHeight`, the task is `Catch`; otherwise `Chase` (stop it).
- Catch call: if two fielders can both get under a skier, the one with the earlier arrival and higher `CatchSafe` calls; the other drops to `Back` behind him. This is a deterministic tie break (index order last), so no two fielders collide under a catch.
- Backer up: the next fielder whose intercept is later than the winner's goes to a point on the ball's line 10 to 15 m behind the winner, to cover a fumble.
- Stumps: keeper to the striker's stumps, bowler (or mid-on / mid-off if the bowler is the winner) to the bowler's stumps. A third fielder backs up throws at the end the runners are most likely to be run out at.
- Boundary riders: on a full ground, if the forecast crosses the boundary before any intercept, the nearest deep fielder still runs to cut the ball off along the rope (a "save" attempt, using `IGroundShape::DistanceToBoundary`). The rest walk in a few steps and hold.
- Everyone else: hold position and face the ball (keeps the scene alive at no logic cost).

#### Steering and navigation

Plain kinematic steering inside the sim: seek/arrive with top speed, acceleration, braking distance and a turn-rate limit, plus a light separation force between fielders and a rule that keeps fielders off the pitch strip unless chasing. A fielder is a 2D point with velocity; the body is pure animation.

Why not the alternatives:
- NavMesh / `AAIController::MoveTo`: a cricket field is an open convex area with no obstacles; pathfinding adds nothing, and NavMesh queries run on the world's frame rate, which breaks the fixed-step determinism and keeps the logic out of world-free tests.
- `UCharacterMovementComponent`: frame-rate dependent, floats drift between runs, and its collision would make replays diverge.
- Mass Entity: designed for hundreds to thousands of agents. We have 11 fielders and 2 runners; the overhead and the learning cost buy nothing. Revisit only if we add a crowd (crowd can use Mass independently).

The actor side interpolates between the previous and current sim step (as `GetDisplayPosition` already does for the ball) and picks a locomotion blend from speed; foot sliding is hidden by matching stride to speed.

#### Catches and ground fielding

```cpp
struct FTakeAttempt { float BallSpeed, Height, Stretch, ReactionLeft, RunDistance; bool bDive, bCatch, bOverBoundaryEdge; };
struct FTakeOutcome { enum { Clean, Fumble, Dropped, MissedEntirely, Deflected } Kind; FVector NewVelocity; };
class FTakeModel { static FTakeOutcome Resolve(const FTakeAttempt&, const FFielderSkill&, FRandomStream&); };
```

- `Difficulty` is computed from today's terms in `TakeChance` (speed, suddenness, stretch, run) plus height (shin and above-head are harder), dive, and keeper vs fielder. `Chance = lerp(Skill.CatchSafe, floor, Difficulty)`. This keeps the existing tuning feel and only adds per-player skill.
- Outcomes beyond held/spilled: `MissedEntirely` (ball goes past, fielder keeps running), `Deflected` (parried, ball changes direction, may go to the boundary or be caught by a second fielder, which the replan picks up for free). Fumble on the ground costs `BusyUntil` time but keeps the ball near the fielder.
- Boundary catch: when the fielder's position at the take is within 50 cm of the rope and moving out, the model rolls for a relay catch (toss up, step back in) or a six. The rules module decides the legality; fielding only reports where feet and ball were.
- Player catching (optional input): a timed button press shifts `Difficulty` by timing error, same pattern as batting. AI uses the dice.

#### Throws

Throws become real ball flights, not lerps:

```cpp
struct FThrowPlan { EThrowTarget Target; /* Keeper, BowlerEnd, Relay */ int32 Receiver; FVector Aim; float Speed; bool bAtStumps; };
class FThrowPlanner { static FThrowPlan Choose(const FFielderState& Holder, const FRunnerPairState& Runners, const FFieldingSide& Side, const IGroundShape&); };
```

- Which end: for each end, margin = runner's seconds to safety minus (release time + flight time). Throw at the end with the bigger chance; if neither end is under threat, throw to the keeper (or to the bowler if nearer) to stop further runs. Today's rule (`> -0.25 s`) becomes the "go for it" threshold, tunable per team aggression.
- Relay: if distance to the target is above `Skill.ArmRange`, throw to the nearest fielder who has moved into the relay spot (assigned in `OnBallStruck` for balls heading deep). The relayer catches and rethrows with a short `BusyUntil`.
- Accuracy: aim point = stumps (direct hit attempt) or receiver's gloves, with a random cone whose width grows with distance, hurry and lower `Accuracy`. Then `FBallFlight` flies it. A direct hit is purely geometric: the ball volume touching the stump volume in a sim step. No more separate "direct hit" dice.
- Overthrows: a throw that misses stumps and the receiver keeps rolling under `FBallFlight`; the backer up chases it; if it reaches the boundary the rules module scores 4 plus runs completed plus the run in progress if the batters had crossed. `bOverthrown` (careful throw after a wild one) stays as an accuracy bonus, since `PLAYTEST.md` shows it was needed.

#### Run outs, stumpings and the third umpire

Run out and stumping are decided from facts recorded in the sim step, not from a dice roll:

- `FWicketBreak { float Time; EPitchEnd End; EBreakCause Cause; /* DirectHit, GlovesOrHand, Bowled */ }` when the bails come off (ball hits stumps, or a holder within reach of stumps at that end "whips the bails").
- `FRunnerState::GroundedPastCreaseAt` records the first step at which the bat or a foot is grounded behind the popping crease (see running below). In the air does not count, matching Law 30.
- Out if, at `FWicketBreak.Time`, the runner who owns that end (`OutAt` logic, generalised) has no grounded contact behind the crease. Stumping uses the same check at the striker's end when the keeper holds a legal ball, the striker has left the crease (has moved forward or overbalanced in the batting model) and no run is attempted. The flat 35 percent stumping roll goes away; the batting model must expose the striker's back-foot position.
- Close calls: if the margin is under 3 sim frames (12.5 ms) either way, the sim marks the event `bReferral`. The game pauses, plays the moment from the replay buffer (frame-by-frame around `Time`, two camera angles), then shows the decision. The decision is already known from the sim; the review is presentation, which keeps it deterministic and testable.

```cpp
struct FSimSnapshot { float Time; FBallState Ball; TStaticArray<FVector2D,11> Fielders; TStaticArray<FRunnerState,2> Runners; uint8 BailsOn; };
class FReplayBuffer { TArray<FSimSnapshot> Ring; /* last 8 s at 60 Hz, ~480 entries */ void Push(const FSimSnapshot&); TArrayView<const FSimSnapshot> Around(float Time, float Before, float After) const; };
```

Snapshots are taken every 4th sim step and the view interpolates. Because the sim is deterministic, an exact replay can also be regenerated from the seed plus the input log, which is how the tests check that the replay matches the call.

#### Running between wickets

```cpp
enum class ERunCall : uint8 { None, Yes, No, Wait };
struct FRunnerState { int32 Batter; float X; float Y; float Vel; EPitchEnd GoingTo; bool bGrounded; float GroundedPastCreaseAt; float StaminaFactor; };
class FRunnerPair {                       // replaces FRunningPair
public:
    void Call(int32 Caller, ERunCall Call, float Now);   // either batter can call; striker calls in front of square, non-striker behind
    void Step(float Dt, const FRunnerSkill Skills[2]);
    int32 OutAt(EPitchEnd End) const;    // unchanged meaning
    float SecondsToSafety(EPitchEnd End, float Now) const;
    bool HasCrossed() const;             // for which runs count when one is out
    bool WasShortRun() const;
};
```

- Calls: `Yes` sets off, `No` stays, `Wait` holds for up to 0.6 s while the caller watches the fielder. A mix-up (one says yes, the other no) is possible only for the AI partner, with a small chance scaled by the partner's `RunJudgement` skill, so the player is never blamed for the AI.
- Player vs AI: the player controls the striker's calls with the current keys (`One`/`Two` becomes `Yes`, `SendBack` becomes `No`). `FRunDecider` (AI) decides for computer batters and for the non-striker: it compares `SecondsForNextRun` with `FDeliverySim::SecondsUntilThrownIn` (already exists) plus a risk margin from the match situation. The 0.2 s lockout after a hit stays.
- Movement: accelerate to top speed, slow down to turn (`TurnSeconds` becomes a deceleration plus turn time per batter), slide the bat in. Runners run a little off the pitch line (Y offset) so they do not run on the strip and so the two pass each other visibly.
- Grounding: a runner who arrives at the crease grounds the bat if they "slide" (AI always does on a tight run; the player can hold a key to dive). `bGrounded` is false while the runner is leaping or the bat is lifted. This feeds run-out adjudication.
- Short run: if a runner turns before `GroundedPastCreaseAt` is set at that end, the run is flagged short and the rules module deducts it.
- Overthrows and boundaries: the runner pair keeps running while the ball is live; the rules module combines `RunsCompleted`, `HasCrossed()` and boundary events.
- Last batter stands (house rule): `FRunnerPair` gets a single-runner mode. The lone batter runs to the far crease and back for each run, is out at either end, and strike never changes. Today the game simply disables running; the new mode keeps the house rule playable with running.

#### Tests

- Pure tests per class: placement resolver, intercept solver (cover cuts off a drive, nobody reaches a six, two fielders under a skier do not both go), take model monotonic in difficulty, throw planner chooses the endangered end, relay used beyond arm range, run-out adjudication at frame edges (grounded one frame before break = not out).
- Determinism test: play 500 balls twice with the same seed, hash every snapshot, hashes must match. Run at 30 and 144 display fps to prove frame rate does not matter.
- Keep the existing match tallies (`MatchTests.cpp`) for both presets, with separate expected ranges for box and full ground.

### Changes to existing code

- `Flight/Fielding.*`: `FFieldingTeam` becomes `FFieldingSide`; `EFieldRole` is replaced by `EFieldPosition` plus `UFieldPlacement`; `HomeOf` moves to the box preset asset. `FFieldingTuning` becomes the default `FFielderSkill`. `TakeChance` and `Spill` move into `FTakeModel` with the same formula as the starting point.
- `Flight/Running.*`: `FRunningPair` becomes `FRunnerPair` with 2D positions, per-batter calls and grounding. Throw fields move out of `FRunningTuning` into `FFielderSkill`. `StumpingChance` is deleted.
- `Flight/DeliverySim.*`: `StepHeldBall`, `StepThrow`, `Throw`, `ReceiverAt`, `RunOut` move into a `FFieldPlay` helper owned by the sim; throws use `FBallFlight`. The sim pushes `FSimSnapshot` into `FReplayBuffer` and emits `bReferral` on events. Hard-coded `ReceiverRange`, `StumpAimHeight`, `MaxSecondsWithRunning` become preset values.
- `Flight/BoxGeometry.h`: only the box preset reads it; fielding reads `IGroundShape`.
- `Game/FielderCharacter.*`: driven by fielder index, not role cast (`static_cast<EFieldRole>(Index)` in `ShowFielders` goes). Adds dive, slide and catch animations keyed off sim events.
- `Game/BoxCricketGameMode.cpp`: `ShowFielders` / `ShowRunners` and the run keys move to a ground-agnostic `ACricketMatchMode` (other sections). Adds the referral pause and replay view.
- `Tests/MatchTests.cpp`: role assertions change to positions; new tests listed above.

### Risks and open questions

- Tuning drift: moving from dice to geometry for direct hits and stumpings will change the match tallies. Plan: land the geometric version behind a flag and retune until `MatchTests` ranges hold, then delete the dice path.
- Forecast cost on a big ground with 11 fielders and replans after every deflection is small (a few thousand intercept checks) but should be measured on the target hardware.
- Stumping needs the batting model to expose the striker's foot position; that is a dependency on the batting section.
- How much player control in the field? Proposal: AI fields by default, the player picks the throw end and can time catches; full manual fielder control is out of scope for the first full-ground release.
- Third-umpire presentation needs cameras and UI from the presentation section; the sim side (referral flag and buffer) can ship first.
- Run-out law details (runner out of ground when the bat bounces up after grounding is not out, Law 30.1.2) need explicit test cases before release.
- Box cricket house rules (net catches, one-bounce catches) remain rules-module decisions; fielding must keep reporting net contacts so those rules still work.


## 5. Presentation, data and testing

This part covers how the game is shown (animation, cameras, replays), how it is configured and saved (UI, data, modules), and how it is kept correct and fast (tests and tooling). It builds on one fact about the current code: `FDeliverySim` (Source/GullCricket/Flight/DeliverySim.h) runs a ball in fixed 1/240 s steps from a seed, needs no world, and records facts as `FDeliveryEvent`s. Everything below treats that sim as the single source of truth and puts presentation on top of it.

### A. Animation, cameras and replays

#### Exists today

- `FCricketerPose` and `UCricketerAnim` / `FCricketerAnimProxy` (Source/GullCricket/Game/CricketerAnim.h, .cpp): a hand-written pose struct (hips, feet, back, hands, elbows, grip, straight bowling arm) layered on an idle and a jog `UAnimSequence`. The proxy evaluates on the anim worker thread, applies joint limits (one-way elbows and knees, wrist limit, head turn limit) and IK-like hand and foot placement.
- `CricketPoses` (Source/GullCricket/Game/CricketPoses.h, .cpp): pure functions that return poses: `BattingStance`, `GettingReady`, `Shot` (one cover drive measured from video, turned for other angles), `BowlingAction(FromRelease)`, `KeeperCrouch`, `FielderReady`, `PickingUp`, `Throwing(Alpha)`. Time is passed in, so poses are already a function of sim time. docs/POSES.md records sources and limits.
- `UBatterRig` (Source/GullCricket/Game/BatterRig.h): a 333-bone `UPoseableMeshComponent` that copies the main joints from a cricketer and derives twists, muscles, face, bat and kit. `CR_BatterRig` and `IK_BatterRig` exist in Content/Characters/BatterRig (docs/RIG.md).
- `UMetaHumanBatter` (MetaHumanBatter.h) retargets the rig to a MetaHuman by bone name plus two-bone IK on limbs. `UStickFigure` (StickFigure.h) is a debug view of the same rig.
- Cameras: one `UCameraComponent` on `ABatterPawn` with two fixed placements (batting and bowling) and a `gull.View` console override (Game/BatterPawn.cpp around line 69 and 286). No camera director, no replay.
- Known gap from docs/PLAYTEST.md: pulls, straight drives and leg-side shots reuse the cover drive, so their hands and elbows can jerk.

#### Proposed design

**Pose library as data.** Keep the code-driven pose system; it is the strength of the project and it is deterministic. Move the key poses out of C++ literals into assets:

- `UCricketPoseAsset : UDataAsset` holds a keyed timeline: `TArray<FPoseKey>` where `FPoseKey { float Time; FCricketerPose Body; FVector Hands, Blade, Face; }`. `CricketPoses::Shot` becomes "sample asset, then adapt to reach and angle".
- `UShotLibrary : UPrimaryDataAsset` maps `EShotType` (Defence, Leave, Drive, Cut, Pull, Hook, Sweep, Flick, Glance, Loft variants) to a front-foot and back-foot `UCricketPoseAsset`, with contact time (`Lead`) and valid angle range. Delivery and fielding get the same: `UBowlingActionLibrary` (pace, spin, per-player action), `UFieldingActionLibrary` (ready, dive left/right, slide, catch high/low, pick-up, throw underarm/overarm, keeper take).
- An editor utility (Python, alongside Scripts/create_assets.py) imports the existing `Drive` table so nothing is lost, and a Control Rig sequence in `CR_BatterRig` can bake new keys into a pose asset.

**Selection and blending.** `FPoseSelector` (pure C++, no UObject) picks the clip from sim inputs: shot type from the aim vector, front or back foot from the ball's predicted length at bat (`FDeliverySim::GetPlaceAtBat`), reach from `CricketPoses::ReachFor`. `FCricketerPose::Blend` already exists; extend it to a small stack (`FPoseStack`, up to 3 layers with weights and per-limb masks) so an upper-body throw can play over a lower-body run. Blend times live in the library asset.

**IK to the ball.** Keep IK in code, inside the proxy: the contact frame warps the hands and bat toward the ball's position at `Lead` (bat IK), fielders' hands warp toward the ball for catches and pick-ups, and feet stay planted (already done). The warp is bounded per pose asset (`MaxReachCm`) so a miss still looks like a miss. The sim, not the animation, decides contact; animation only makes the bat look like it met the ball.

**Root motion versus code-driven.** Stay code-driven: the sim owns positions of runners, fielders and bowler (`FRunningPair`, `FFieldingTeam`), and the actor follows the sim. Clips never move the root. Footwork inside the crease is a pose offset, not root motion. This keeps replays exact and the sim testable without animation.

**Pose from sim time.** Every animated actor exposes `FCricketerPose EvaluateAt(const FSimSnapshot&, float SimTime)`. Live play and replays then call the same function, which is what makes replays cheap (see below).

**Broadcast cameras.** `ACricketCameraRig : AActor` owns a pool of `UCameraComponent`s, one per shot type, and blends between them with `APlayerController::SetViewTargetWithBlend` or an internal spring. Shots:

| Shot | Use |
|---|---|
| `BowlerEnd` | Default gameplay view behind the bowler, raised (full ground) |
| `BatterEnd` | Current box-cricket view behind the batter, and when the player bowls |
| `FollowBall` | Spring-arm that tracks the ball after a hit, with look-ahead from predicted flight |
| `FielderCam` | Over the shoulder of the fielder chasing or catching |
| `Wide` | High boundary-side view for long hits and run outs |
| `SquareLeg`, `StumpCam` | Run outs, stumpings, LBW review |

**Camera director.** `UCameraDirector : UWorldSubsystem` listens to sim events and picks a shot through a priority table in a `UCameraDirectorConfig : UDataAsset`: `Released -> BowlerEnd`, `HitBat with SecondsUntilThrownIn > 2 -> FollowBall`, `Caught or Fielded -> FielderCam`, `RunOut or StumpsBroken -> SquareLeg`, `boundary or net six -> Wide`. Rules carry minimum hold time (0.6 s) to avoid flicker and a "player control" lock so the batting view never cuts before the swing resolves. Box cricket uses a smaller table (no boundary, nets instead).

**Replays.** Because the sim is seeded and fixed-step, two layers:

1. `FDeliveryRecord` (CricketCore): seed, `FDeliveryPlan`, tuning hash, and timed inputs (swing aim and loft, run calls, send-backs, bowling release error). Re-running `FDeliverySim` with these reproduces the ball exactly. This is a few hundred bytes per ball and is what is saved and used by tests.
2. `FSimSnapshotRing` (CricketGameplay): a ring buffer of `FSimSnapshot` (ball position and spin, every fielder and runner position, holder, events so far) sampled every sim step for the last 30 s of play. At 240 Hz and about 600 bytes per snapshot that is about 4.3 MB, fine on 16 GB. It allows scrubbing and reverse without re-simulating.

`AReplayDirector` plays a range of the ring (or re-simulates from a record) at a time scale, sets every actor's pose via `EvaluateAt`, and drives its own camera list. Features:

- Slow motion as a replay time scale (0.1 to 1.0), not `t.Dilation`, so the live sim is never slowed.
- Third-umpire views for run outs and stumpings: frame step, freeze at `StumpsBroken`, `StumpCam` and `SquareLeg`, with the crease line overlay and the bat's position from `UBatterRig` at that frame. LBW ball tracking later reuses `FBallFlight` to project the path past the pad.
- Highlight reel: `UHighlightPicker` scores each ball's record (wicket, six, four, close run out, maiden end) and keeps the top N records per innings; the reel re-simulates them, so it costs storage only for records.

#### Changes to existing code

- `CricketPoses.cpp` literal tables move to assets through an import script; the functions remain as thin samplers so the playtester's joint checks keep working.
- `UCricketerAnim::Pose` becomes the output of a `FPoseStack`; proxy gains bat and hand IK targets.
- `ABatterPawn` loses its camera; the camera rig and director take over, with `gull.View` kept as a director override.
- `BoxCricketGameMode::TickLiveBall` writes snapshots and inputs to the recorder.

#### Risks

- Pose assets can drift from the playtester's joint limits. Mitigation: the playtester runs every library clip through `CheckJoints` offline (see C).
- Snapshot ring and MetaHuman together raise memory; keep the ring at 30 s and only the batter as a MetaHuman.
- Cuts during the player's input window feel unfair; director rules lock the camera until input is resolved.
- Re-simulation replays break if tuning changes between record and replay; the record stores a tuning hash and falls back to the snapshot ring or refuses the replay.

### B. UI, data and save

#### Exists today

- `UScoreboardWidget` (Source/GullCricket/Game/ScoreboardWidget.h, .cpp): one UMG widget built in C++ (`RebuildWidget`) that draws score, overs, chase, this over, batter line, free hit, messages, help text, the release bar and a text menu. It polls `ABoxCricketGameState`, and exposes `GetScoreText` and `GetMessageText` for the playtester.
- Menus, toss and match flow live in `ABoxCricketGameMode` (BoxCricketGameMode.h: `OpenMenu`, `ChooseMenuItem`, `StartToss`, `CallToss`, `StartMatch`) with `EGullMenu` and `EMatchPhase` in BoxCricketGameState.h.
- Data: `FHouseRules` and `UHouseRulesAsset : UPrimaryDataAsset` (Rules/HouseRules.h) with `Content/Data/DA_HouseRules_Default`. Tuning structs (`FBattingTuning`, `FBowlingTuning`, `FFieldingTuning`, `FRunningTuning`, `FComputerBattingTuning`) are `UPROPERTY`s on the game mode.
- Save: menu choices go to `GGameUserSettingsIni` through `GConfig` (`LoadSettings`, `SaveSettings`). No `USaveGame`, no match resume, no stats.
- `UGullSounds` (GullSounds.h) is a plain event-to-sound map.
- One module, `GullCricket` (GullCricket.Build.cs), depending on Core, CoreUObject, Engine, InputCore, EnhancedInput, UMG, AnimationCore, Slate, SlateCore. Rules, Flight, Game and Tests are folders, not modules.

#### Proposed design

**HUD and scorecard.** Split the one widget into a small set of C++ base widgets with layouts in UMG assets (Widget Blueprints only for layout and style, logic in C++):

- `UCricketHUD` (root), `UScoreBug` (top bar: score, overs, run rate, target, required rate), `UThisOverStrip`, `UBatterBowlerPanel`, `UInputPrompt` (release bar, shot hint), `UEventBanner` (FOUR, SIX, OUT, FREE HIT).
- `UScorecardScreen`: full batting and bowling cards, fall of wickets, extras, partnership. Reads `FMatchState`, `FBatterFigures`, `FBowlerFigures` directly.
- A `UCricketHUDViewModel : UObject` (or UE's `MVVM` plugin if it is stable on 5.9) built from `FMatchState` and events. Widgets bind to it instead of polling the game state every tick, which also cuts per-frame text formatting cost.
- Keep `GetScoreText` style accessors on the view model so the playtester reads exactly what is shown.

**Menus.** Use CommonUI (`UCommonActivatableWidget` stacks) for gamepad and keyboard navigation and back handling. Screens: `UMainMenuScreen`, `UMatchSetupScreen` (format, venue, overs, house rules, difficulty), `UTeamSelectScreen` (team, playing XI, batting order, kit), `UTossScreen` (call, then bat or bowl), `UPauseScreen`, `UResultScreen`. A `UMatchFlowSubsystem : UGameInstanceSubsystem` owns menu state, replacing `EGullMenu` handling in the game mode, so the game mode only runs the match.

**Commentary text.** `FCommentaryGenerator` in CricketCore, pure C++, turns `(FDeliveryResult, FDeliveryEvent list, FMatchState before and after)` into one line, using phrase tables in a `UDataTable` (`FCommentaryLine { ETrigger; Conditions; FText Template; Weight; }`) with `FText::Format` arguments ({Batter}, {Bowler}, {Runs}, {Shot}). Picking uses the delivery seed, so commentary is deterministic and testable. It feeds a ball-by-ball log panel and later audio callouts.

**Data-driven config.** All rows and assets are loaded through the Asset Manager as primary assets:

| Asset | Contents |
|---|---|
| `UTeamAsset` | name, short name, kit colours, logo, squad (`TArray<TSoftObjectPtr<UPlayerAsset>>`) |
| `UPlayerAsset` | name, handedness, role, batting attributes (timing, power, footwork, shot preference), bowling style and attributes (pace, accuracy, spin, variation), fielding (speed, catching, throw), body and MetaHuman reference, bowling action pose asset |
| `UVenueAsset` | map, `EGroundKind` (Box, Oval), dimensions or `ABoxArena` settings, boundary shape, pitch type (pace, bounce, turn, wear rate), weather default, camera director config |
| `UMatchFormatAsset` | overs, balls per over, players per side, bowler limits, powerplays, follow-on (later), plus an embedded `FHouseRules` for box variants; existing `UHouseRulesAsset` becomes one format type |
| `UFieldPresetAsset` | named field settings (attacking, defensive, death, box default) as positions relative to the pitch, per bowler type and handedness |
| `UDifficultyAsset` | computer batting error, bowling accuracy, timing window scale, assist toggles; maps onto the existing tuning structs |
| `DT_Commentary`, `DT_ShotTypes` | DataTables for text and shot parameters |

Box cricket then is `DA_Format_Box6` plus `DA_Venue_GullBox`, and a full ground is `DA_Format_T20` plus `DA_Venue_Oval`. Tuning structs stay plain `USTRUCT`s so CricketCore can use them without UObjects; assets wrap them.

**SaveGame.**

- `UCricketSettingsSave` replaces the `GConfig` settings (keeps the ini as a one-time migration read).
- `UMatchSaveGame`: format, venue, team and player asset IDs, `FMatchState`, the list of `FDeliveryRecord`s so far, the `FRandomStream` seed, and a schema version. Saved at every dead ball (async, `UGameplayStatics::AsyncSaveGameToSlot`), so a resume restores to the next ball. The records double as the full match replay.
- `UCareerSaveGame`: per-player career and season stats (`FBatterCareer`, `FBowlerCareer`), season fixtures and table. Stats are aggregated from finished match records, not stored twice.
- Every save struct has `int32 Version` and a `Migrate()` step; loading a newer version than the build refuses rather than corrupting.

**Module boundaries.** Turn folders into modules inside one game project (a plugin later if the engine is reused):

| Module | Type | Contains | May depend on |
|---|---|---|---|
| `CricketCore` | Runtime | Rules, match state, `FDeliverySim`, flight, fielding, running, computer batter, records, commentary generator, pose selector maths | Core, CoreUObject (for USTRUCT reflection only) |
| `CricketData` | Runtime | Data assets and tables (team, player, venue, format, field, difficulty), save game classes | CricketCore, Engine |
| `CricketGameplay` | Runtime | Game mode, game state, actors (ball, bowler, fielders, batter pawn, arena, ground), input, recorder and snapshot ring, playtester | CricketCore, CricketData, Engine, EnhancedInput |
| `CricketPresentation` | Runtime | Anim instance and proxy, pose library, rig, MetaHuman, stick figure, camera rig and director, replay director, sounds | CricketCore, CricketData, CricketGameplay (interfaces only), AnimationCore, AnimGraphRuntime |
| `CricketUI` | Runtime | HUD, scorecard, CommonUI screens, view models | CricketCore, CricketData, CricketGameplay (subsystems), UMG, CommonUI, Slate |
| `CricketTests` | Developer or editor | Automation tests, fuzzers, golden records | all of the above |
| `GullCricket` | Primary game | Thin: module startup and default maps | all runtime modules |

Dependency rules: CricketCore never includes Engine, actors or anything visual, and it is fully testable headless (enforced by its Build.cs having no Engine dependency). Data flows one way: Core produces events and state; Gameplay owns actors and timing; Presentation and UI only observe through delegates on a `UMatchEventBus : UWorldSubsystem` and never change match state. Commands from UI go through `UMatchFlowSubsystem` or the player controller. Presentation and UI do not depend on each other.

#### Changes to existing code

- Move Rules/ and Flight/ into `CricketCore`; remove `GULLCRICKET_API` in favour of `CRICKETCORE_API`. `UHouseRulesAsset` moves to CricketData.
- Split `ABoxCricketGameMode` (169-line header, menus plus match): menus and toss to `UMatchFlowSubsystem`, settings to `UCricketSettingsSave`, scoring and phases stay.
- Rebuild `UScoreboardWidget` as `UCricketHUD` plus view model; keep the playtester accessors.
- `AGullPlaytester` stays a friend of the game mode for now, but reads through the event bus and view model where possible.

#### Risks

- The module split is a large mechanical move; do it first, in one change, with all 20 tests and a playtest run before and after.
- CommonUI and MVVM add plugin weight and learning cost; fall back to plain UMG plus a hand-written view model if either is unstable on 5.9.
- Save compatibility: any change to `FDeliveryPlan` or tuning invalidates records. Version every struct and keep a golden save in tests.
- Large squads of MetaHumans are not affordable on an M4 Air; `UPlayerAsset` should default to Rocketbox bodies and reserve MetaHuman for the striker.

### C. Testing and tooling

#### Exists today

- 20 Automation tests in Source/GullCricket/Tests: `RulesTests.cpp` (NetScoring, Extras, Dismissals, Strike, RunOutEnds, LastBatter, InningsEnd), `FlightTests.cpp` (Aim, Stumps, Shots, Timing, Bowling, PlayerBowling), `MatchTests.cpp` (WholeMatch, Fielding, Running), `OverTests.cpp` (Simulated), `FuzzTests.cpp` (WildMatches with random `FHouseRules`, Playable, GreedyRuns). All run without a world, using `EditorContext | ClientContext | ProductFilter`.
- `AGullPlaytester` (Game/GullPlaytester.h, .cpp): plays the real game through keys in many styles (BatFirst, Chase, Slogger, Masher, Chaos, WildBowler, MenuFiddler, CoverDriver and more) and checks score invariants, strike, screen text, places, joint limits, and per-frame shot quality. `-GullRecord` saves frames for video.
- `Scripts/playtest.sh`: runs headless (`-nullrhi -nosound -benchmark -fps=N`) with fixed seeds and frame rates from 5 to 240, greps `PLAYTEST` lines, fails on problems, ensures or asserts, and stops after 7 minutes. docs/PLAYTEST.md logs results (for example 92 matches and 2,166 balls with one known elbow jump at 240 fps).
- `gull.MetaHumanFps` logs frame rate; no automatic performance budget. No CI configuration in the project.

#### Proposed design

**Unit tests (CricketTests).** Keep the simple automation tests and group them by module: `Cricket.Core.Rules.*`, `Cricket.Core.Sim.*`, `Cricket.Core.Commentary.*`, `Cricket.Data.*` (every data asset loads, every player references valid pose assets, formats pass `MakePlayable`). New rules for a full ground (boundaries, LBW, overthrows, byes and leg byes, dead ball, follow-on) each get a table-driven test: `struct FRuleCase { FDeliveryEvent list; FMatchState before; FDeliveryResult expected; }`.

**Fuzz tests.** Extend `FuzzTests.cpp` style to: random formats and venues (box and oval), random inputs per ball, and invariant checks (runs and balls never decrease, legal balls per over, wickets at most players minus one unless last batter stands, every ball ends dead within a time limit, ball stays inside the venue bounds). Run a short fuzz (200 matches) in every test pass and a long fuzz (20,000 matches, many seeds) nightly. A failing case prints its seed and format so it can be replayed.

**Deterministic seed replays.** Use `FDeliveryRecord` as the test format:

- Golden records: a folder of recorded matches (`Content/Tests/Golden/*.json` or binary) with the expected final `FMatchState`. A test re-simulates each and compares exactly. Any change that alters outcomes must update goldens on purpose, with a diff report (balls changed, runs changed).
- Determinism check: simulate the same record at different `Advance` chunk sizes (1/30, 1/60, 1/240 s) and assert identical events and state. This protects the fixed-step design.
- Cross-build check: CI runs goldens on both Apple Silicon and an x86 runner if one is added later, to catch float differences.

**Playtester bot and recordings.**

- Keep `AGullPlaytester` and its styles, and add styles for the full ground (Fielder, Captain who changes fields, Reviewer who triggers third-umpire replays).
- Make every playtest run write its `UMatchSaveGame` records, so any reported problem can be reproduced with `-GullReplay=<file>` without re-running the bot.
- Pose and animation checks: a `-GullPoseAudit` mode that sweeps every pose library clip across reach and angle ranges and runs `CheckJoints` and the bat-to-ball distance check, with no match at all. This targets the known gap in pulls and leg-side shots.
- Visual regression: `-GullRecord` at fixed seeds and camera shots, compared to stored reference frames with a tolerance (perceptual diff), run nightly only because it needs the GPU.

**Performance budgets.** Target 60 fps on a fanless M4 MacBook Air (16.6 ms), with headroom for thermal throttling after 10 minutes. Proposed budget at 1440x900, Lumen off as in Config/DefaultEngine.ini:

| Area | Budget |
|---|---|
| Game thread total | 6 ms |
| Sim (240 Hz steps, about 4 per frame) | 0.5 ms |
| Anim proxy evaluate, all players | 2.0 ms (worker threads) |
| MetaHuman batter, when on | 2.5 ms |
| UI (HUD and scorecard) | 0.5 ms |
| Render thread | 8 ms |
| GPU | 12 ms |
| Memory | under 4 GB resident |

A `-GullPerf` mode plays a scripted match with the playtester, collects `stat unit` style timings through `FCsvProfiler` (CSV in Saved/Profiling), and fails if the 95th percentile exceeds the budget. It runs once at start and again after 15 minutes of play to catch throttling. Per-area numbers come from `SCOPE_CYCLE_COUNTER` stats added to the sim, the anim proxy, the director and the HUD.

**CI on macOS.**

- Runner: a self-hosted Apple Silicon Mac with UE 5.9 installed (GitHub-hosted runners do not have the engine and are too slow to install it). GitHub Actions or a simple launchd script.
- On every push: build `GullCricketEditor` with UnrealBuildTool, run `-ExecCmds="Automation RunTests Cricket; Quit" -nullrhi -unattended`, export the report with `-ReportExportPath`, short fuzz, golden replays, then `Scripts/playtest.sh` with a reduced set (3 styles, 1 match each).
- Nightly: full `playtest.sh` and `--cover`, long fuzz, pose audit, perf run on the real target machine with the GPU, visual regression.
- Artifacts kept: logs, automation report, perf CSV, failing records. A failing nightly posts the seed and record path.

#### Changes to existing code

- Tests move to a `CricketTests` module and gain module-based names; existing names keep working via a prefix alias during transition.
- `Scripts/playtest.sh` gains `--quick`, `--perf` and `--replay <file>` options and a JUnit-style summary for CI.
- `FDeliverySim` gains a recorder hook (inputs and seed) and a `GetSnapshot()` call; no behaviour change.
- Add stat counters to the sim, `FCricketerAnimProxy::Evaluate`, `UMetaHumanBatter::Pose`, and the HUD.

#### Risks

- Golden records make every tuning change a test change; keep goldens few (10 to 20 matches) and update them through a script that prints the diff.
- Headless runs use `-nullrhi`, so they miss render and GPU cost; perf must also run with the GPU on the target machine.
- A single self-hosted Mac is a single point of failure for CI; keep `playtest.sh` and the test command runnable by hand.
- Thermal throttling makes perf numbers noisy; compare medians over several runs and alert only on sustained regressions.


