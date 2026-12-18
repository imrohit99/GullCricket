# GullCricket: cricket game engine architecture

Status: proposal, revised 18 December 2026 after a six-person game dev panel review. Plan only. No game code changes until this plan is approved.

The panel was a gameplay engineer, a game designer, a physics programmer, an AI programmer, a technical animator and a producer/QA lead. Their notes, sources and full edit lists are in `docs/reviews/2026-12-panel-review.md`.

## What changed in this revision

- The game's identity changes: box/gully cricket is the main game, a full ground a later, optional venue (user decision D-009).
- The roadmap is now playable slices. It starts with "play and tune today's box game" and a "box batting feel" slice, before the big refactor. Full-ground work moves to the end. Each slice has a "Done when", something to play, and a shared definition of done. A ranked cut list is added.
- Phase 0 (now slice S0) is small: a record/replay harness and 10 golden box matches first, then only the `CricketCore` module.
- Modules: 3 instead of 7 (`CricketCore`, `GullCricket`, `CricketTests`). Further splits only on a measured problem.
- Determinism holes fixed: AI decisions and player input are applied inside the fixed step (today they are polled per render frame); one seed hierarchy with separate random streams per subsystem; an integer step clock; all per-ball physics randomness drawn at release or contact.
- One glossary of final type names. Leftovers such as `FMatchState`, `FDeliveryResult`, `FBallFlight`, two `FContactResult`s and two `FBowlerSkill`s are resolved.
- Replays: one mechanism (re-simulate the ball from its record) instead of three different ring buffers.
- Saves hold the match log only. Resume and stats fold logged outcomes and never re-simulate.
- Rules now target the MCC Laws 2026 edition: Law 18.11 (new batter on strike after a catch), free-hit protection beats wide permissions, boundary only on ground contact beyond the rope (Law 19), 2026 overthrow and boundary-catch rules, super over as ICC plays it.
- Physics fixes: swing force direction, bounce and drag numbers that reproduce today's box ball, an impulse bounce with friction, bat and pad contact time solved within the step.
- AI: brains see noisy perception structs, never the true sim. The shot score is expected runs minus the value of a wicket. One run-out estimator for fielders and runners. A metrics harness with numeric bands runs from the first slice.
- Animation: the anim proxy becomes stateless (pose from snapshot and sim time only), shot clips and sim shot profiles come from one source, umpires are added, and the third-umpire view draws the sim's fact.
- New short sections: core loop and modes (nets/practice as tutorial, scenarios), juice and audio, umpires, perf budget for the fanless M4 Air (throttling, 60 fps cap), developer loop without Live Coding, how we work (step template), risk register, decision log, glossary.
- Self-hosted Mac CI is replaced by a local `Scripts/check.sh` gate and an optional nightly script.

## Goal

Make GullCricket the best-feeling box/gully cricket game, inside Unreal Engine 5.9, and generalise the engine only where a feature needs it. The design keeps the door open to a full outdoor ground (rope, 11 a side, leather ball, LBW, a short limited-overs format) as a later venue and format preset, built from the same core.

This replaces the original goal ("turn GullCricket into a general cricket game engine, with box cricket as one preset"). The panel recommended it and the user chose it on 18 December 2026 (decision D-009).

The plan builds on the code that exists today (about 11,000 lines of C++ by the original count; the uploaded subset the panel read was about 5,900: rules, ball flight, batting, bowling, toss, fielders, running, computer batter, the batter rig, poses, scoreboard, playtester and 20 automated tests). Most of it is kept and generalised rather than rewritten. No person has played the game yet (`docs/PLAYTEST.md`), so the first step is to play it.

Sections 1 to 5 were drafted area by area after reading the current code. This overview settles where they overlapped, and the sections have been edited to match it.

## Core principles

1. **The simulation is the truth.** Ball, fielders and runners step together in one fixed 240 Hz, world-free C++ simulation. Actors, animation, cameras and UI only display it. This is how the ball already works (`FDeliverySim`), and it is what makes testing, replays and the third umpire possible.
2. **Everything that decides runs inside the step.** AI brains and run deciders are called inside the fixed step at named decision points. Human input is queued and applied at the next step boundary, recorded with its step index. The sim clock is an integer step count (`int32 Step`; time = `Step * StepSeconds`). So the same seed and inputs give the same ball at any frame rate. (Today `TickLiveBall` polls the computer batter once per render frame; fixing that is part of slice S0a.)
3. **One seed hierarchy.** `MatchSeed` is stored in the log. Each ball's seed is `Hash(MatchSeed, Innings, DeliveryIndex)`, and each subsystem gets its own child stream (`contact`, `field`, `throw`, `batAI`, `bowlAI`, `runAI`). Toss and AutoBat have their own streams. Adding a draw in one system never shifts another's outcomes. `FBallPhysics::Step` itself takes no random stream: per-ball randomness is drawn at release or contact and stored in the ball state or plan.
4. **Facts in, outcome out.** The sim reports facts (pitched, hit pad, edged, grounded beyond the rope, bails off, batter grounded). A pure rules engine turns those facts into one ball outcome. Nothing else decides runs or wickets.
5. **One ball-by-ball log.** Every score, scorecard, over strip, result and save is built by folding the logged outcomes of an append-only match log. Replays re-simulate from the per-ball record, but history never depends on re-simulation.
6. **Everything a venue or format might change is data, text first.** Formats, venues, ball and pitch types, teams, players, shot and bowler definitions, field placements and difficulty are data. Presets are C++ factory functions in Core (so headless tests need no assets), with tuning tables in JSON or CSV that Claude can edit and diff. Binary `.uasset`s only where editor UI is really needed. Box cricket is just a set of those presets.
7. **Player and computer go through the same door.** A human and an AI both produce a shot intent, a delivery intent, a run call or a captain decision, and the same models resolve them. The AI sees noisy perception structs, never the true sim or the human's input.
8. **Play it, don't just watch it.** Every slice ends with the user playing it and rating it, not only a clip. Feel is tuned by a person; the playtester bot guards regressions.
9. **Runs well on a fanless M4 MacBook Air.** 60 fps, capped at 60, with a measured budget per system that still holds after 15 minutes of thermal throttling (Section 5C).

**Rules edition.** The rules target the MCC Laws of Cricket, 2026 edition (in force 1 October 2026), plus the current ICC Men's T20I playing conditions for full-ground presets. Law-driven code and the law test table cite the law or clause number.

## Layers and modules

There is one hard module boundary: an Engine-free `CricketCore`. Everything that touches `UWorld` stays in the existing `GullCricket` module, organised by folders. Tests get their own module. The panel recommended this over the original 7 modules: each extra module costs a Build.cs, an `_API` macro, a relink on a fanless laptop and new circular-dependency errors, and UBT cannot enforce rules like "interfaces only" anyway. Further splits happen only when a measured build-time or dependency problem justifies them (open question 2).

```
CricketCore  (Core + CoreUObject only; runs headless)
   Rules/   FPlayingConditions (+ preset factories), FCricketRulesEngine, IVenueScoring, FMatchLog,
            FScorecard, FMatchController (state machine), FResultCalculator
   Sim/     FBallPhysics, FDeliveryModel, FContactModel, FBallPredictor, FDeliverySim,
            FFieldPlay, FFielderMotion, FInterceptSolver, FTakeModel, FRunnerPair,
            FRunOutEstimator, FDeliveryRecord
   AI/      ICricketBatterBrain, ICricketBowlerBrain, ICricketCaptainBrain, FMatchSituation,
            readouts (FBallReadout, FRunReadout), FPressureModel
   Commentary/ FCommentaryGenerator
        |
GullCricket  (Engine; the game)
   Data/          UMatchFormatAsset, UVenueAsset, UTeamAsset, UPlayerAsset, ... (thin wrappers
                  over Core structs, loaded from JSON/CSV where possible)
   Game/          game mode, player controller, Enhanced Input, actors that display the sim,
                  UMatchEventBus, recorder, playtester
   Presentation/  animation, rig, MetaHuman, cameras, replays, umpires, sound
   UI/            HUD, scorecard, menus, view models, commentary feed

CricketTests (developer module; Low-Level Tests if they work on Mac)
```

Core rules: no `UCLASS` and no Engine types in `CricketCore` (USTRUCT and UENUM are fine). No `UCurveFloat`, Gameplay Tags or asset loading in Core; curves are plain piecewise-linear structs, baked from data at match start. Types that cannot be reflected (`TOptional`, `TStaticArray`, `TFunctionRef`) stay in non-reflected structs. Keep Core's public headers few and stable, since any change rebuilds every dependent.

**Event bus contract.** `UMatchEventBus : UWorldSubsystem` holds exactly three typed native delegates: `OnLogEntry(const FLogEntry&, int32 EntryIndex)`, `OnSimFacts(TConstArrayView<FDeliveryEvent>)` batched once per frame (never per 240 Hz step), and `OnPhaseChanged(ECricketPhase Old, ECricketPhase New)`. A listener created late (a resumed save, the scorecard opened mid-match) builds its state from `FScorecard` or `FMatchLog` first, then subscribes. Presentation and UI only listen and never change match state; commands go through the player controller or `UMatchFlowSubsystem`. Not used: GameplayMessageRouter, GAS, StateTree for match flow, Mass, Gameplay Tags in Core.

## Settled overlaps between sections

| Topic | Decision |
|---|---|
| Folder and module names | Section 1 said `Cricket/`, Section 2 `Sim/`, Section 4 `CricketSim`. All go into `CricketCore`, as `Rules/`, `Sim/` and `AI/`. |
| Match state types | `FMatchLog` (log) and `FScorecard` (folded from the log) replace `FMatchState`; `FBallOutcome` replaces `FDeliveryResult`. All sections now use the new names. |
| Per-ball records | History and replay data are split. `FBallRecord` (facts plus outcome) is history: saves, scorecards and stats fold it. `FDeliveryRecord` (ball seed, stream ids, plan, inputs by step index, preset ids, tuning and animation hashes) is stored inside it and is used only for replays and goldens. A tuning-hash mismatch disables the replay, never the save. |
| Replay buffer | One mechanism: when a replay starts, re-simulate the ball from its `FDeliveryRecord` into a temporary `TArray<FSimSnapshot>` at the full 240 Hz. Slow motion, scrubbing, the third umpire and highlights all use it, with bounce and contact as exact keyframes. No standing ring buffer. (The panel split here: the animator preferred a 60 Hz, 30 s ring for scrubbing plus re-simulation for slow motion; the engineer preferred re-simulation only. Recommended: re-simulation only, since a ball lasts under 20 s and re-simulates far faster than real time. Add the ring later only if scrubbing across several balls is wanted.) |
| Throws | Real ball flights with an error cone (Section 4), using the same physics step (Section 2). |
| LBW and edges | The contact model (Section 2) records pad impact point, predicted path to the stumps and edge facts. The rules engine (Section 1) judges them. Default: perfect umpire, no DRS (open question 4). |
| Boundaries | Physics reports ground contact beyond the rope and rope touches, not the path crossing the rope line. A ball in the air over the rope is still live (Law 19). Fielding reports where a fielder's feet were on each touch. Section 1 judges. |
| Contact and intent structs | One `FShotIntent`, one `FContactResult` (Section 2), one `FDeliveryIntent`, one `FBowlerSkill`, one `FDeliveryModel` (see Glossary). Timing grade is derived from the face offset, so there is one source of truth for "edge". |
| AI inputs | Brains get perception structs (`FBallReadout`, `FRunReadout`, `FBatterProfileView`), never `FDeliverySim` or the opponent's plan or input. Fielders and the umpire use the true predictor. |
| Animation timing | The sim owns positions and timing; no root motion. Every actor has `EvaluateAt(snapshot, simTime)`, a pure function used by live play and replays alike. Clips may be sampled at sim-decided times (Section 5A). |
| Navigation | Simple steering inside the sim, with one `FFielderMotion` model shared by steering and intercept solving. No NavMesh, CharacterMovement or Mass for fielders and runners. |

## Glossary of final type names

Use these names everywhere. Older names in brackets are retired.

| Name | What it is | Where |
|---|---|---|
| `CricketCore` | Engine-free module for rules, sim and AI (not `CricketSim`) | Core |
| `FPlayingConditions` | All match configuration; presets `Box6()`, `T10()`, `T20()`, `ODI()` as C++ factories (replaces `FHouseRules`) | Core/Rules |
| `UMatchFormatAsset` | Editor wrapper over `FPlayingConditions` (not `UCricketFormatAsset`; `UHouseRulesAsset` retired) | Game/Data |
| `FBallOutcome` | One ball's resolved outcome (not `FDeliveryResult`) | Core/Rules |
| `FBallRecord`, `FLogEntry`, `FMatchLog` | Log entries and the append-only log; the save | Core/Rules |
| `FInningsScore`, `FScorecard` | Views folded from the log (not `FInningsState`, `FMatchState`) | Core/Rules |
| `FMatchController` | Rules state machine | Core/Rules |
| `FMatchDriver` | Owns `FMatchController` plus `FDeliverySim` for the game mode | Game |
| `ABoxCricketGameMode` | Kept and slimmed; renamed `ACricketGameMode` once thin (not `ACricketMatchMode`) | Game |
| `FBallPhysics` | Ball step (not `FBallFlight`) | Core/Sim |
| `FVenueGeometry` | Venue shapes; implements `IGroundShape` for fielding (replaces `GullBox` constants) | Core/Sim |
| `FBallPredictor`, `FBallTrajectory` | True prediction; fielding's `FBallForecast` is an `FBallTrajectory` | Core/Sim |
| `FDeliveryIntent` | What the bowler (human or AI) wants (not `FBowlerIntent`) | Core/Sim |
| `FDeliveryModel` | Intent to `FDeliveryPlan` (not `FDeliveryPlanner`) | Core/Sim |
| `FShotIntent` | What the batter wants (not `FShotInput`, `FSwing`) | Core/Sim |
| `FShotProfile` | Sim data for one shot: bat plane, reach box, contact time, sweet-spot path | Core/Sim |
| `UShotDefinition` | Asset per shot: `FShotProfile` plus clips and HUD text (replaces `UShotLibrary`) | Game/Data |
| `FContactResult` | Bat, pad or body contact result (one definition, Section 2) | Core/Sim |
| `FBatterSkill`, `FBowlerSkill`, `FFielderSkill` | One definition each (`FBowlerSkill` as in Section 3) | Core |
| `UPlayerAsset` | A cricketer (not `UCricketerProfile`) | Game/Data |
| `UFieldPlacement` | A named field (not `UFieldPresetAsset`) | Game/Data |
| `FFieldingSide`, `FFielderMotion` | Fielding at run time (not `FFieldingTeam`) | Core/Sim |
| `FRunnerPair`, `FRunOutEstimator` | Running and run-out risk (not `FRunningPair`) | Core/Sim |
| `FSimSnapshot` | One step of sim state for animation and replays | Core/Sim |
| `AReplayDirector` | Plays re-simulated snapshots (no `FReplayBuffer`, no `FSimSnapshotRing`) | Game/Presentation |
| `UCricketCameraDirector`, `ACricketCameraRig` | Cameras (not `UCameraDirector`, which clashes with the GameplayCameras plugin) | Game/Presentation |
| `UDifficultyAsset` | Cognition, execution and assist multipliers | Game/Data |

## Match flow in one ball

1. `FMatchController` is in `PreDelivery`. The captain brain (player or AI) has set the bowler and field.
2. The bowler brain (or player input) produces an `FDeliveryIntent`. `FDeliveryModel` turns it into an `FDeliveryPlan`, drawing the ball's hidden randomness (swing factor, seam, bounce variability) from the ball's streams now.
3. `FDeliverySim` steps the ball at 240 Hz. At release the batter brain gets an `FBallReadout` (noisy for the AI) and produces an `FShotIntent`; human input is applied at the next step boundary. `FContactModel` resolves bat, pad or body contact at the exact contact time inside the step.
4. On contact, `FInterceptSolver` assigns fielders jobs. `FTakeModel` resolves catches and stops. Throws fly. `FRunnerPair` runs on calls, which brains make at named decision points from an `FRunReadout`.
5. The sim emits facts. `FCricketRulesEngine::Resolve` produces an `FBallOutcome`. The controller appends an `FBallRecord` to `FMatchLog` and moves to `BallDead`, `OverEnd`, `InningsBreak` or `ResultCheck`.
6. `UMatchEventBus` tells cameras, umpires, commentary, HUD and sound what happened. The match save (the log) is written.

## What exists vs what is new

| Area | Exists today | New in this plan |
|---|---|---|
| Rules | Box rules resolver, house rules, match and innings state, free hit, eliminator | Match log as truth, checked state machine, house-rule variants as named presets; later for the full ground: leg-byes, penalty runs, LBW, hit wicket, obstructing, boundary scoring per Law 19, T10/T20 presets, super over |
| Ball physics | Fixed-step flight, bounce, nets, simple spin kick, delivery planner | Ball/pitch/venue specs, impulse bounce with friction, contact time inside the step, shared predictor; later swing, seam and rope |
| Batting | Timing grades, drive and loft, cover drive fitted to video, 333-bone rig | Auto-selected shots (defend, leave, drive, pull, cut, plus loft), early/late feedback, outcome reason line, "getting set" meter, edges and pads; later footwork and per-zone skill |
| Bowling | Player bowling with aim, computer bowling | Bowler types, a few readable variations, bowling plans with visible batter weak zones; foot-plant no-balls only for full ground or Pro |
| Fielding | 6 fielders, catches, throws, run outs, stumpings (partly dice-based) | Shared motion model, skill-weighted catches, real throws, geometric direct hits, frame-timed run outs; later named field positions and 11 fielders |
| Running | Running pair, run outs | Yes/no/wait calls, AI run decider on a shared run-out estimator, short runs, overthrows, frame-timed run outs |
| AI | Computer batter (polled per render frame) | Brains inside the step, perception readouts, expected-value shot choice, difficulty assets, metrics harness with bands |
| Cameras and replays | Behind-batter camera, debug views | Replay last ball, highlights, a small camera director; later umpires on the ground and a third-umpire view |
| UI | One scoreboard widget, menus, toss | HUD with large chase line, event banners, scorecard, modes (nets/tutorial, quick match, scenarios), view model, commentary |
| Juice and audio | Event-to-sound map (`UGullSounds`) | Timing-graded bat sounds, impact pause, net ripple, banners, crowd and kids reactions |
| Data and saves | Rules in a data struct, settings in ini | Text-first data, versioned JSON log save and resume, personal records |
| Testing | 20 automation tests, fuzz, playtester bot, recording | Record/replay harness and goldens first, law table, determinism check, metrics bands, perf table, local `check.sh` |
| Known debt | Elbow jump at 240 fps; pull, straight and leg-side shots borrow the cover drive; keeper still covers part of the pitch (PLAYTEST bug 5) | Each gets an id (KD-1 to KD-3) so the playtester's exemptions are tracked, and S1 fixes them |

## Game design: core loop and modes

The plan was almost all engine. This is the game it serves.

**Identity pillars (box/gully).** Nets as visible targets (ground into the back net is 4, on the full is 6, a side net is 1 and the ball stays live, the roof is a dead ball). House rules as content. The camera behind the batter. Short, social, local play.

**Loops.**
- Per ball (10 to 15 s): read the delivery, pick a direction and ground or loft, time the press, get a juicy, explained result, make a run decision. This is the loop to polish first.
- Per over (about 1.5 min): a new bowler with a visible type and tendency, the required rate moves, the player adjusts risk.
- Per match (10 to 15 min for 6 overs a side): set or chase a total; the result screen shows top moments and personal bests.
- Between matches: a light Street Ladder (should): 5 or 6 neighbourhood teams, each with a house-rule twist and a signature bowler, unlocking venues and kits. Personal records (highest score, fastest 30, best figures) come free from the log.

**Modes**, all built from existing rules, presets and the log:

| Mode | Priority | Notes |
|---|---|---|
| Quick Match | must | Today's flow, with format, venue and difficulty |
| Nets / Practice | must | Pick bowler type, line, length, pitch marker; timing readouts. Doubles as the tutorial: first launch goes to a 1-over guided nets session (aim, ground vs loft, timing, how nets score), then a 2-over match with prompts |
| Last-Over Scenarios | should | A preset match state, such as "14 needed off 6, 2 wickets" (about 2 min each) |
| Super Over / Eliminator | should | Standalone; the eliminator already exists |
| Local 2-Player | should, if open question 5 says yes | Pass-the-pad batting vs bowling, or "most runs off one over" |
| Target Nets | could | "Hit the back net on the full", "ricochet off the side net into the gap" |

House-rule variants (one-tip-one-hand, roof out, last man stands, street obstacles) are named presets with a description in the menu, not just toggles (could).

## Phased roadmap

The roadmap is cut into playable slices, not layers. Each slice ends with a build the user plays and rates, not only a clip. The real bottleneck is the user's review and feel-testing time, not code speed, so slices are sized in reviewable steps (see "How we work"). Box cricket keeps playing the same through every slice unless a change is meant, and the goldens prove it.

| Slice | What gets built | You can play | Done when | From old phases |
|---|---|---|---|---|
| A. Play and tune today's box game | The user plays at least 10 matches (keyboard and pad). Log boundaries per over, wickets, win rate and feel notes. Tune timing windows (40/90/150 ms today) and the boundary rate (under 2 fours per 100 balls today). Tuning values move to cvars or JSON so they reload without a C++ build. | Today's game, tuned | The user says a match felt good and the numbers are in agreed bands, or tuning is explicitly parked (open question 6). Goldens are frozen only after this. | new |
| S0. Foundation (small) | 0a: record/replay harness. Brains and input inside the step, seed hierarchy, integer step clock, `FDeliveryRecord` per ball, `-GullReplay=<file>`, 10 box matches recorded as JSON goldens in `Tests/Golden/`, chunk-size determinism test, `Scripts/check.sh`. 0b: extract `CricketCore` (Rules + Flight, Core/CoreUObject only); move `UHouseRulesAsset` out; presets as C++ factories. | The same box game; any recorded match replays | Goldens unchanged (or re-baselined on purpose), test count unchanged, same events at 1/30, 1/60 and 1/240 s chunks, `check.sh` green | 0 (part), 5C |
| S1. Box batting feel | Auto-selected shots in Simple controls (defend, leave, drive, pull, cut, plus loft) with their own clips or pose curves; Standard controls (front/back modifier, defend/leave key); contact time solved in the step; early/late timing bar and an outcome reason line; juice and audio pass; "getting set" meter; keeper never covers the pitch; AI metrics harness with box bands. | Batting in the box that looks and feels different per shot | Every shot type has been played by the user in the box, pose audit passes, KD-1 to KD-3 closed, boundary rate in band, user rates it | 3 (part), 6 (part) |
| S2. Match log, saves and modes | `FMatchLog`, `FScorecard`, `FMatchController`, `UMatchEventBus` (three delegates); game mode decomposition; versioned JSON log save and resume; scorecard screen; Quick Match, Nets/Practice tutorial, Super Over mode; replay last ball. | Quit mid-match and resume; the tutorial; a scorecard | Fold equals rebuild after every fuzz match, resume after quit, eliminator keeps the original scores, a save from S2 still loads at every later slice | 0 (rest), 7 (part) |
| S3. Opponent and bowling | AI brains with readouts, expected-value shot score, `FRunOutEstimator`, decision points, difficulty (cognition, execution, assists); bowling plans with visible weak zones; box variations; fielding upgrades in the box (shared motion, real throws, geometric direct hits, frame-timed run outs, skill-weighted catches); Last-Over Scenarios; Local 2-Player if approved. | A smarter opponent, scenarios, maybe 2-player | Metrics in bands at each difficulty, playtester "Timed" bots show the win-rate curve (about 70/50/30% on Easy/Normal/Hard), user plays a scenario | 4 (part), 5 |
| S4. Box polish | HUD split with big chase line, event banners, commentary lines, highlights reel, Street Ladder and personal records, small camera director (3 shots), named house-rule presets, packaged-build perf pass and 15-minute soak. | A finished box game | Full menu flow; 60 fps after 15 minutes on the Air; user plays a ladder run | 6 (part), 7 |
| S5. Big ground: oval slice (optional, needs open question 1) | `FPlayingConditions` full-ground parts, boundary scoring per Law 19, T10 preset (T20 as data), greybox oval, leather ball with impulse bounce and drag, 11 fielders from one static placement, umpire characters and signals. | A short match on an oval | A T10 match plays on screen to a result; box goldens unchanged; physics property tests pass | 1, 2 (part), 4 (part) |
| S6. Big ground: laws and depth (optional) | LBW with a perfect umpire, hit wicket, leg-byes, penalty runs, super over per ICC, powerplay limits, law table complete; swing and seam; named field placements and intercept jobs; captain brain; run-out third-umpire view. | A full T10/T20 match with real laws | Law table green; full-ground metrics bands hold; a close run out shows the sim's crease fact | 1, 2, 4, 6 (rest) |
| Later or cut | See the cut list. | | | |

S2 and S3 can partly overlap once S1 is in, since they meet only at sim facts and log entries. S5 and S6 start only if the user wants a full ground.

**Definition of done (every slice).**
1. All automation tests pass, including the unchanged box regression suite (`RulesTests`, `MatchTests`).
2. `Scripts/check.sh` is green (build, tests, 200-match fuzz, goldens, `playtest.sh --quick`).
3. Goldens match, or were re-baselined on purpose with the diff in the commit message.
4. Metrics bands hold for the presets the slice touches.
5. A perf line (median and p95, packaged build) is recorded in `docs/PERF.md`.
6. A save from the previous slice still loads, or is migrated.
7. The user has played it and rated it.
8. This plan's status markers, the decision log and the risk register are updated.

**Cut list**, ranked: cut from the top first if time runs short.
1. Visual regression with perceptual diffs.
2. x86 cross-build goldens.
3. Self-hosted CI runner.
4. Career and season saves (keep personal records).
5. ODI preset tuning (keep the data row).
6. DRS and the third-umpire frame-step UI (keep "replay last ball").
7. Broadcast camera director beyond three shots.
8. Reverse swing, ball wear and Magnus beyond a simple drift.
9. CommonUI and MVVM (plain UMG and a C++ view model).
10. MetaHuman for anyone but the striker.
11. Fatigue and stamina.
12. Boundary relay catches and second-fielder boundary saves.
13. Powerplay field enforcement (keep the data).
14. Adaptive difficulty.
15. The whole big ground (S5 and S6), if open question 1 is answered "box only".

Already out of scope: DLS, follow-on, multi-day and declarations. Online play is out unless open question 5 says otherwise.

## How we work

The user approves every step and commits after each approval, so each step must be small and leave evidence.

**Step template** (one commit, written before the code):
- Goal (one line)
- Files touched
- Acceptance criteria, tests named first
- How to see it (command or clip, and what to play)
- Out of scope
- Rollback

Claude proposes the step, the user approves it, Claude implements it, `check.sh` passes (its one-line summary goes in the commit message), the user plays or watches it, then commit. Caps: about 400 hand-written changed lines per step; pure moves are exempt if tests and goldens prove them. If a step needs a third session, stop and re-plan. Short-lived branches with squash merges (never force-push), and a tag per slice (`s0-foundation`, ...) so there is always a playable build to go back to. This plan changes with the code.

## Open questions for the user

Each question lists the options and the panel's recommendation. Answers go into the decision log.

1. **What is the game?** *Answered 18 December 2026: (a), see D-009.* (a) Box/gully cricket is the main game; a full ground is a later, optional venue. (b) A full-ground simulator is the main target and box cricket is one preset (the original plan). (c) Box only, full ground cut. **Recommended: (a).** The box is the unique part, suits the camera and one developer, and full-ground 11-a-side is the most crowded, costly corner of cricket games. The gameplay engineer and producer were neutral on identity but agreed the box slices should come first either way.
2. **How many modules?** (a) 3: `CricketCore`, `GullCricket`, `CricketTests`. (b) The original 7. **Recommended: (a)**, splitting more only on a measured problem (gameplay engineer and producer agree).
3. **Which format for a full ground, if any?** (a) A short format first (T10 or 5 to 6 overs), T20 as a data preset, ODI as an untuned data row only. (b) T20 first (the original default). (c) T20 and ODI. **Recommended: (a).** Sessions stay short; ODI is hours of play and a big balancing job.
4. **Umpire mistakes and DRS?** (a) Perfect umpire, no DRS; keep the enum values so the log never changes. (b) Tunable umpire error with DRS reviews later. **Recommended: (a).** LBW stays off in box cricket. DRS only matters on a full ground and costs a third-umpire camera, replays and ball tracking.
5. **Two players?** (a) Local two-player on one Mac as a "should" mode; online out of scope. (b) No multiplayer. (c) Online later. **Recommended: (a).** Gully cricket is social, and the intent design already allows it. Online would force cross-machine float determinism now.
6. **Box tuning first?** Finish (or explicitly park) box tuning in slice A before S0 freezes goldens. **Recommended: finish it.**
7. **Weekly time budget?** It sizes the slices. The producer estimated about 110 to 165 steps before "later", roughly 4 to 12 months at 3 to 8 approved steps a week.
8. **Which cut-list items are must-haves for you?**
9. **Default camera on a full ground?** (a) Behind the batter everywhere (designer). (b) Broadcast view behind the bowler (original plan). **Recommended: (a)**, with the broadcast view as an option.

## Decision log

Settled by this revision. Answered open questions are added here.

- D-001 Custom fixed-step sim; no Chaos, Mover, NavMesh, CharacterMovement or Mass for players.
- D-002 Brains and input are applied inside the step; one seed hierarchy; integer step clock.
- D-003 The save is the match log only; resume and stats fold outcomes; replays re-simulate when the tuning hash matches.
- D-004 Replays re-simulate into a temporary snapshot array; no standing ring buffer.
- D-005 No DLS, no follow-on, no multi-day.
- D-006 Rules target MCC Laws 2026 edition plus current ICC T20I conditions.
- D-007 Local `check.sh` gate instead of CI; nightly script optional.
- D-008 Determinism is guaranteed for the same binary on the same machine only.
- D-009 (user, 18 Dec 2026) Box/gully cricket is the main game. A full ground is a later, optional venue (slices S5 and S6).

## Risk register

Section risk lists point here. Likelihood and impact are H, M or L.

| Id | Risk | L/I | Trigger | Mitigation | Status |
|---|---|---|---|---|---|
| R1 | Feel is untested by a human; tuning by bot alone | H/H | Any input or timing change | Slice A first; user plays every slice; bots guard regressions only | Open |
| R2 | Frame-rate-dependent AI and input break determinism | H/H | Today's per-frame polling | S0a moves brains and input into the step; chunk-size test | Open |
| R3 | Refactor breaks the working box game | M/H | Module extraction, game mode split | Goldens first; pure-move commits; one playtest per step | Open |
| R4 | Save and log schema drift | M/H | Enum or struct change | JSON with enums by name, frozen numeric values, `MigrateLog` chain, one golden log per schema version | Open |
| R5 | Animation debt for new shots is the long pole | H/M | Each new shot or action | Clips from the video-fit exporter; `FShotProfile` derived from clips; pose audit | Open |
| R6 | LBW and edge facts are wrong or unfair | M/M | Full-ground slice | Contact time solved in the step; property tests; perfect umpire | Open |
| R7 | Event ordering ties (catch on the rope, run out and boundary) | M/M | Same-step facts | Stable order defined by the sim; table tests | Open |
| R8 | Scope creep (full ground, MetaHuman squads, career) | H/H | New features proposed | Cut list; slices end in a playable build; open question 1 | Open |
| R9 | No Live Coding on Mac makes every C++ change slow | H/M | Every C++ edit | Headless Core test filter; tuning in cvars or JSON; Section 5C developer loop | Open |
| R10 | Thermal throttling on the fanless Air | H/M | Long sessions, replays at LOD0 | 60 fps cap; GPU budget 10 ms cold; dynamic resolution floor; 15-minute soak | Open |
| R11 | AI-written code nobody reviews deeply | M/H | Large steps | Acceptance tests first; 400-line cap; `check.sh` summary in each commit | Open |
| R12 | One machine for development and tests | M/M | Machine down or busy | Everything runnable by hand; nightly only on AC power and idle | Open |
| R13 | CommonUI or MVVM unstable on 5.9 | M/L | UI slice | Plain UMG plus a C++ view model by default | Open |
| R14 | Dismissal mix and run rates drift from targets | M/M | Physics or fielding changes | Metrics harness with bands in every slice | Open |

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

Folder `Rules/` in the `CricketCore` module (Core and CoreUObject only; extracted in S0):

| Type | Job |
|---|---|
| `FPlayingConditions` | All configuration for one match: format, extras, dismissals, venue scoring, tie-break, fielding restrictions. Replaces `FHouseRules`. |
| Preset factories | `FPlayingConditions::Box6()`, `T10()`, `T20()`, `ODI()` in C++, so Core tests and the headless fuzz need no assets. House-rule variants are named presets too. |
| `UMatchFormatAsset` | Game-module data asset wrapping `FPlayingConditions`, for editor overrides only (`DA_Format_Custom`). Not in Core. |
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
UENUM() enum class ETieBreak : uint8 { None = 0, SuperOver = 1, Eliminator = 2, BoundaryCount = 3 };  // BoundaryCount: custom house option only
USTRUCT() struct FFieldingRestriction { int32 FromOver; int32 ToOver; int32 MaxOutsideCircle; };
USTRUCT() struct FPlayingConditions {
  FMatchFormat Format; FExtrasRules Extras; FDismissalRules Dismissals;
  EVenueScoring Scoring = EVenueScoring::Boundary;  FBoxNetRuns NetRuns;  // used only by box
  ETieBreak TieBreak = ETieBreak::SuperOver; int32 MaxTieBreaks = 0;   // 0 = repeat until a winner (fuzz has a hard cap)
  TArray<FFieldingRestriction> Powerplays;  // empty means off
  FPlayingConditions ForTieBreak() const;   // 1 over, 2 wickets (box eliminator keeps its 3 players rule)
  void MakePlayable();                      // today's clamps, plus bowler limit vs overs and players
};
```

#### Events and outcome

The world keeps reporting facts only. New facts needed for full cricket:

- Boundaries follow Law 19: `GroundedBeyondBoundary { bFirstGroundContact }` (first ground contact beyond the rope; six if no bounce since the bat), `TouchedRope`, and per-touch fielder facts `FielderTouch { bGroundedBeyondBoundary, bAirborneFromOutside }`. A ball in the air over the rope is still live. Under the 2026 Law 19.5.2 a fielder who goes outside may touch the ball in the air once and must then land wholly inside; otherwise it is a boundary. Box keeps `HitNet`.
- `PadImpact { EPitchLine Pitched; bool bImpactInLine; bool bWouldHitStumps; bool bShotOffered; bool bBatFirst }`. The ball physics section (Section 2) computes the projection; the rules only judge it.
- `HitBody` (for leg-byes), `HitWicketByBatter` (while receiving the ball, which lasts until the batter regains balance, Law 35), `Obstruction { bStriker }`, `HitTwice`, `RunShort`, `DeadBallCalled`.
- `Overthrow` only for a throw directed at the stumps, to stop runs or for a run out; a misfield is not an overthrow (Law 19.8, 2026).
- `BallFinallySettled`, which includes the ball stationary on the ground (Law 20.1.1.1, 2026).
- Run outs and stumpings need the ball held "with complete control" (Appendix A2.7, A2.8), so `FTakeModel` reports control on each take.
- Every event that involves a fielder carries a `FielderId` so catches, run outs and stumpings can be credited.

These facts come from Sections 2 and 4; the fact format is agreed between Sections 1, 2 and 4 before S5.

```cpp
// Numeric values are frozen: explicit, append only, checked by a static test. Logs write enums by name.
UENUM() enum class EDeliveryCall : uint8 { Legal = 0, Wide = 1, NoBall = 2 };
UENUM() enum class ERunSource   : uint8 { Bat = 0, Bye = 1, LegBye = 2 };
UENUM() enum class EDismissalKind : uint8 { None = 0, Bowled = 1, Caught = 2, LBW = 3, RunOut = 4,
  Stumped = 5, HitWicket = 6, ObstructingField = 7, HitBallTwice = 8, TimedOut = 9, RetiredOut = 10,
  RetiredNotOut = 11, HitRoof = 12 };   // TimedOut, Retired*: enum only, not modelled
UENUM() enum class EBoundary : uint8 { None, Four, Six };
USTRUCT() struct FBallOutcome {
  EDeliveryCall Call; int32 CallPenalty;      // the 1 for a wide or no-ball
  ERunSource RunSource; int32 Runs;           // runs completed or boundary allowance
  EBoundary Boundary; int32 PenaltyRuns;      // 5-run awards on this ball
  FDismissalInfo Dismissal;                   // kind, who is out, bowler credit, fielder, which end
  bool bEndsSwapped;                          // from crossings for runs and run outs; Law 18.11 for catches
  bool bNextIsFreeHit;
  bool CountsAsBallFaced() const { return Call != EDeliveryCall::Wide; }
  bool IsLegal() const { return Call == EDeliveryCall::Legal; }
};
```

`FCricketRulesEngine::Resolve` keeps today's order of checks and adds the new ones:

1. Delivery call: no-ball outranks wide; a ball hit by the bat is never wide.
2. Dismissal, then protection, in this order. Free-hit protection first: on a free hit only the no-ball set stands (run out, obstructing, hit-twice), even if the ball is also called wide, so stumped off a wide free hit is not out (ICC 21.19.2). Then the no-ball set on a no-ball. Then wide permissions on a wide: run out, stumped, hit wicket, obstructing. A catch off a no-ball is still checked; if fair, the batting side gets only the no-ball extra. LBW is judged with the standard order: pitched outside leg is not out, impact outside off with a shot offered is not out, then it must be hitting.
3. Runs: `IVenueScoring` gives the boundary or net value. Completed runs are added for side/keeper nets, ignored for a box straight net, and for an outdoor boundary the batters get the greater of the allowance or completed runs plus the run in progress (Law 19.8).
4. Run source: bat if `HitBat`; leg-bye if the ball hit the body and a shot was offered or the batter took evasive action, otherwise the runs are disallowed; bye otherwise. A wide with runs scores them all as wides; a no-ball keeps bat, bye or leg-bye.
5. Free hit carries if the free-hit ball was itself a wide or no-ball.
6. Ends. For runs and run outs, `bEndsSwapped` comes from the actual crossings, so short runs and run outs at either end come out right. When the striker is caught, the incoming batter takes the striker's end unless the over has ended, whatever the crossing (Law 18.11). Batters may turn back without penalty; only a deliberate short run is penalised (Law 18.5, 2026, enum only).

#### The ball-by-ball log

```cpp
UENUM() enum class ELogEntryKind : uint8 { MatchStart, Toss, InningsStart, OverStart, Ball,
  PenaltyAward, BatterIn, BatterRetired, BowlerChange, InningsEnd, MatchEnd };
USTRUCT() struct FBallRecord {
  int32 Innings, Over, BallInOver;           // BallInOver counts every delivery, LegalIndex only legal ones
  int32 LegalIndex; int32 BowlerId, StrikerId, NonStrikerId;
  bool bWasFreeHit; FBallOutcome Outcome;
  TArray<FDeliveryEvent> Facts;              // audit, and re-running the resolver in tests only
  FDeliveryRecord Replay;                    // seed, stream ids, plan, inputs by step; replays only
};
USTRUCT() struct FMatchLog { int32 SchemaVersion; int32 MatchSeed; FPlayingConditions Conditions;
  FMatchSetup Setup; TArray<FLogEntry> Entries; };  // FLogEntry = kind + payload (ball record or small struct)
```

`FScorecard::Apply(const FLogEntry&)` folds one entry's logged `Outcome` in O(1), so the live game updates incrementally, and `FScorecard::Rebuild(const FMatchLog&)` folds from scratch. Neither re-resolves facts or re-simulates, so a rules bug fix never rewrites an old scorecard; a separate test-only path re-runs `Resolve(Facts)` to catch regressions. A test asserts fold and rebuild match after every match in the fuzz suite.

The log is serialised as JSON (`FJsonObjectConverter`), with enums written by name, a `SchemaVersion`, and a `MigrateLog(Json, FromVersion)` chain run on raw JSON before loading. A newer version than the build is refused. Schema version 1 is fixed at the end of S2, and one golden log per schema version stays in `Tests/Golden/` (not `Content/`) for ever. Batter figures gain dismissal text ("c Smith b Jones"), dots, maidens, wides and no-balls per bowler, partnerships and fall of wickets, all derived.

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

Powerplays: `GetFieldingRestriction(OverIndex)` returns the active limit, including the on-side limit (at most 2 fielders behind square on the leg side). The fielding section must place fielders inside it; if it reports a violation at release, the engine calls a no-ball (ICC 21.11 via 28.4). Field changes are not allowed on a free hit except to correct a breach (21.19.3). Off when `Powerplays` is empty, which is the box preset. The in-match over-rate penalty is out of scope (no real clock).

#### Results

```cpp
UENUM() enum class EResultType : uint8 { InProgress, WonByRuns, WonByWickets, Tie, NoResult };
USTRUCT() struct FMatchResult { EResultType Type; int32 WinnerTeam; int32 Margin;
  int32 TieBreaksPlayed; bool bDecidedByTieBreak; bool bDecidedByBoundaryCount; };
```

Margin by wickets is `WicketsToEndInnings() - Wickets` of the chasing side, so it is correct when the last batter stands. A tie with `TieBreak == SuperOver` appends two one-over innings, as ICC plays it now: in the first super over the side that batted second bats first; in each later one the side that batted last in the previous super over bats first; two wickets end a super over innings; a batter dismissed in an earlier super over cannot bat again; fielding restrictions are those of the match's last over. `MaxTieBreaks = 0` repeats until there is a winner (a hard cap guards fuzz runs); a positive value lets the result stand as a tie after that many. Super over innings are flagged and left out of personal records and stats. All innings stay in the log, so the original match score is never lost.

Not modelled: DLS (there is no interruption model, and quit-and-resume replaces interrupted matches), follow-on and multi-day. Timed out, retired, deliberate short runs and DRS exist as enum values only, so the log schema does not change if they come later.

#### Presets

| | Box 6 | T10 | T20 | ODI |
|---|---|---|---|---|
| Players, overs, bowler limit | 6, 6, 1 | 11, 10, 2 | 11, 20, 4 | 11, 50, 10 |
| Scoring | Box nets | Boundary | Boundary | Boundary |
| LBW, leg-byes | Off, off | On, on | On, on | On, on |
| Last batter stands | Yes | No | No | No |
| Tie-break | Eliminator | Super over | Super over | Super over |
| Powerplays | None | Overs 1-3, 2 out; then 5 out | Overs 1-6, 2 out; overs 7-20, 5 out | 1-10: 2, 11-40: 4, 41-50: 5 |
| Status | Main game | First full-ground preset if open question 3 says so | Data preset | Data row only, not tuned |

The T10 numbers are a proposal for this game, not an official format. Check the T20 and ODI rows against the current ICC playing conditions PDFs before S6. House-rule variants (one-tip-one-hand, roof out, last man stands) are named presets built on Box 6.

### Changes to existing code

1. `HouseRules.h`: `FHouseRules` becomes the box section of `FPlayingConditions`. `UHouseRulesAsset` moves out of the Rules folder into the game module in S0 (it is the one thing keeping Rules from being Engine-free), as a deprecated asset with `FPlayingConditions ToConditions() const`, until the box game reads `FPlayingConditions::Box6()` directly. The house-rules menu in `ABoxCricketGameMode::ListMenu/ChooseMenuItem` edits `FPlayingConditions` fields instead.
2. `DeliveryTypes.h`: append new `EDeliveryEventType` values and a `FielderId`; keep existing values in place, and give every enum explicit numeric values now (today `EDismissal` has box-only `HitRoof` between `RunOut` and `Stumped`; its value is frozen, not reordered). A static test pins each value. `FDeliveryResult` is replaced by `FBallOutcome`. `ByeRuns` is ambiguous (byes vs wides vs leg-byes) and is split into `RunSource` + `Runs`. `ToShortString()` moves to `FBallRecord` and learns "lb", "4", "6", "5p".
3. `BoxCricketRules.cpp`: the switch over events becomes `FCricketRulesEngine::Resolve`; the net block moves verbatim into `FBoxNetScoring`. Every assertion in `RulesTests.cpp` must still pass with the Box 6 preset.
4. `MatchState.cpp`: `ApplyDelivery` becomes `FInningsScore::Apply(FBallRecord)`. Strike uses `bEndsSwapped` instead of `RunsThatMoveStrike() % 2`. The new-batter placement after a run out is kept. After a catch the new batter goes to the striker's end unless the over has ended (Law 18.11); today's code is checked against this with a table test. Fours and sixes come from `Outcome.Boundary`, not from comparing `BatRuns` against net values (today a 4 off a side net plus 3 runs would be miscounted if the net values change). `StartNextOver` loses bowler picking. `FMatchState` becomes `FScorecard` with `TArray<FInningsScore>` and an innings kind (Main, TieBreak).
5. `BoxCricketGameState.h`: `EMatchPhase` keeps only presentation and menu states and adds `ECricketPhase RulesPhase` mirrored from the controller. `Match`, `Rules`, `Eliminator`, `LastResult` become `FScorecard`, `FPlayingConditions`, derived tie-break count, and the last `FBallRecord`. `IsPlayerBatting()` reads the batting team id from the current innings instead of `bSecondInnings != bPlayerBatsFirst`.
6. `BoxCricketGameMode.cpp`: `ScoreBall` becomes `Controller.CompleteBall(Sim.GetEvents())`; `AfterDeadBall`, `StartEliminator`, `FinishMatch` collapse into `Controller.Advance()` plus a switch on the new phase. `SkipComputerInnings` loops `Deliver/CompleteBall/Advance`. `CallToss` and `StartMatch` call `SubmitToss` and `ChooseToBat`. `GullPlaytester` and `ScoreboardWidget` read `FScorecard`.
7. Tests: keep `RulesTests.cpp` and `MatchTests.cpp` as the box regression suite. Add `LawsTests.cpp`, driven by a law table (`Tests/Laws/laws.csv` or JSON: case id, law or clause, facts, before-state, expected outcome) so cases can be added without C++ (LBW table, leg-byes, hit wicket, obstructing, wide with runs, no-ball plus byes, free hit carry, free hit called wide and stumped = not out plus 1 wide, caught then new batter on strike, boundary plus run in progress, the three rope cases, overthrow vs misfield, penalty runs), `StateMachineTests.cpp` (illegal commands rejected, bowler limits, no consecutive overs, super over sequence), `LogTests.cpp` (incremental fold equals rebuild, log round-trips through serialization).

### Risks and open questions

Cross-cutting risks are in the overview's risk register (R4, R6, R7). Section notes:

- **LBW depends on flight prediction.** The rules engine is only as good as the `PadImpact` facts. Agree the fact format with the ball physics section early. The default is a perfect umpire (open question 4); if error is ever wanted, a `FUmpireModel` between facts and resolver keeps the engine deterministic.
- **Event ordering.** Facts arriving in the same step (boundary and catch on the rope, run out and boundary) need a stable tie-break order defined by the sim, or replays will diverge.
- **Log schema versioning.** Handled by JSON with enums by name, frozen numeric values, `SchemaVersion` and `MigrateLog`, all in place before the first save ships in S2.
- **Laws change.** The Laws changed on 1 October 2026. Re-check the law table against each new MCC edition and ICC update.
- **Running laws.** Short runs, a run in progress at the moment of a boundary or run out, and overthrows to the boundary all need crossing data from the running model, which today only reports completed runs.
- **Box rules that are not laws** (roof out, net catch, last batter alone, eliminator with 3 players) stay as flags. The risk is the resolver growing `if (box)` branches; keep them behind `IVenueScoring` and `FDismissalRules`.
- **Penalty runs** need a source of truth for when they apply (ball hitting a helmet on the ground, illegal fielding). Most need fielding and world support; the controller command exists from day one, the triggers can come later.
- **Open:** retired hurt and an injured bowler's incomplete over; whether the player can pick the batting order. Decided: a match can be saved and resumed at any dead ball (never mid-ball); `TimedOut` and appeals are not modelled and umpire decisions stay automatic.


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

Keep everything in the world-free `Sim/` folder of `CricketCore`, no `UObject` in the hot path, `FRandomStream` only, fixed 240 Hz step. Unreal types are allowed only for plain data (`FVector`, `TArray`). The game layer reads results and draws them. 240 Hz is more than accuracy needs, but it is the code's tuning basis and costs almost nothing for one ball, so it stays.

```
FBallSpec + FSurfaceSpec + FVenueGeometry   (data, from presets)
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
    float DragK = 0.013f;              // k = rho*Cd*A/(2m), per metre. Tennis preset must reproduce today's 0.013
                                       // (Cd about 0.36 in effect, not 0.6); leather about 0.007-0.008
    float LiftPerSpin = 0.0f;          // Magnus scale, tuned; target drift of a few tens of cm for spinners
    FPiecewiseCurve SwingConventional, SwingReverse;  // C_S over speed; plain piecewise-linear structs
    float RigidCOR = 0.58f;            // ball on a rigid surface (steel/concrete), about 0.58-0.65 for leather
    float BatCORScale = 1.f;           // softer tennis ball gives a lower bat e_A
    float SeamGrip = 0.f;              // how much a seam-up ball deviates off the pitch
};
// One surface struct, looked up by position: pitch rectangle, outfield, nets.
struct FSurfaceSpec { float BounceFactor /*0.5-0.7 x RigidCOR*/, Mu /*friction*/, RollDecel, Variability; };
```

Wear is ball age in overs, read from the match log, not a per-delivery accumulator. Reverse swing blends the two C_S curves by wear (new balls reverse only weakly at high speed; old balls reverse more and at lower speed); there is no hard sign flip at a threshold. Humidity is not a physics input.

**Reference table to tune against** (leather): swing mostly 0 to 0.3 m, about 0.5 m at most with a new ball; finger spin about 19 to 22 rev/s, wrist spin about 24 to 27 rev/s; turn a few degrees; bounce at the batter 0.15 to 0.4 m; vertical COR on a pitch about 0.3 to 0.45 with 0.75 to 0.9 of speed kept; drag k about 0.007 to 0.008 /m. The tennis-ball box preset keeps today's numbers (k = 0.013 /m, bounce 0.56, grip 0.84) mapped onto the surface model.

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

Box cricket becomes a preset: `Nets` = 5 planes, no `Boundary`, `FBallSpec::Tennis()`, `FSurfaceSpec::Turf()`. A full ground is `Nets` empty, an elliptical `Boundary` of about 65 m, `FBallSpec::LeatherRed()`. `FVenueGeometry` implements `IGroundShape` for fielding. `TOptional` and similar members keep this struct non-reflected. The rules engine (Section 1) owns what a net or rope is worth; physics only reports touching it.

#### Ball state and step

```cpp
struct FBallState
{
    FVector Position, Velocity;
    FVector SpinAxisRate;      // rad/s, world space: drives Magnus in the air and turn off the pitch
    float SeamYawDeg;          // seam angle to the flight direction (0 = upright and straight)
    float SeamWobble;          // 0..1
    int8 RoughSide;            // +1/-1, which side is rough, for reverse swing
    bool bSeamUpright;         // for seam movement at the bounce
    int32 Step = 0;            // canonical clock; Time = Step * StepSeconds
    uint16 Bounces = 0;
    EBallPhase Phase;          // Air, Rolling, Held, Dead
    FBallDraws Draws;          // per-ball random values drawn at release or contact (swing factor,
                               // seam deviation sign and size, bounce variability per bounce, wobble)
};

class FBallPhysics
{
public:
    static constexpr float StepSeconds = 1.f / 240.f;
    static void Step(FBallState&, const FBallContext&, TArray<FBallContact>& Out);   // takes no random stream
};
struct FBallContext { const FBallSpec* Ball; const FVenueGeometry* Venue; FBallColliderMask Colliders; };  // surfaces come from the venue
```

`Step` draws nothing. Every random quantity that affects the ball is drawn once, at release (from the plan) or at contact, and stored in `FBallState::Draws`. So the predictor equals live play bit for bit, replays need no extra data, and LBW projection is exact.

Forces per step (semi-implicit Euler at 240 Hz, as today, plus the exact gravity term `x += v*dt + 0.5*g*dt^2`; no RK4):
- Gravity, and drag `-k * |v| * v` with `k = FBallSpec::DragK`.
- Magnus `LiftPerSpin * (SpinAxisRate x v)`, small for a seam-up leather ball, modest for spinners (drift and dip), larger for tennis and tape balls. No spin decay in flight.
- Swing: a side force perpendicular to v, toward the side the seam faces: `a = 0.5*rho*A*v^2*C_S/m` along `normalize(n - (n.v)v)` (horizontal), where `n` comes from `SeamYawDeg` and `C_S` is the blend of the conventional and reverse curves by wear, scaled by wobble and the drawn swing factor. (The original `SeamAxis x v` gives a vertical force for an upright seam: lift, not swing.) "Late swing" needs no special code. This is a gameplay model, tuned against the reference table, not CFD.

Surface contact uses the `FSurfaceSpec` at the contact point (pitch, outfield or net), with the contact point interpolated inside the step (as stumps already are), not clamped. A bounce is one impulse:
- Normal: `vz' = -e * vz`, with `e = Ball.RigidCOR * Surface.BounceFactor`, plus the drawn variability (uneven bounce).
- Tangential: an impulse against the contact-point slip velocity, the smaller of `Mu*(1+e)*|vz|` (sliding) and the amount that stops the slip (the 2/7 grip cap for a solid sphere). Spin is updated from the same impulse.
- This one model gives spin turn, pace loss, "slower balls turn more", the top-spinner kicking on, backspin skidding and spin decay at the bounce, replacing `TurfGrip`, `Pace`, `Turn` and the flat `SpinKick`. Seam movement = `SeamGrip * drawn size * drawn sign`, larger when `bSeamUpright`.
- Rolling on the outfield is a constant deceleration (`RollDecel`), so "does it reach the rope?" has a closed form for AI and fielders. Today's exponential roll stays in the tennis preset until the box goldens are re-baselined.

Colliders checked each step, all by swept segment so fast balls cannot tunnel:
- Stumps: the existing plane crossing as the broad phase, then a cylinder per stump at both ends, with a "bails dislodged" threshold on impact speed so a feather touch can stay not out. The rebound comes from the cylinder normal instead of `Velocity *= 0.35`, so deflections to the keeper and onto the other stumps look right in replays (could).
- Nets: planes with restitution and grip, as today, in a fixed, documented order (a corner can give two bounces in one step; a test covers the roof-and-net corner).
- Boundary (Law 19): the ball's ground track against the rope curve, tested only at ground contact or when the ball is below rope height plus radius. Emits `GroundedBeyondBoundary { Position, bFirstGroundContact }` and `TouchedRope` (the rope as a tube 5 to 10 cm in radius). A ball in the air over the rope keeps flying, since a fielder may still catch or parry it; `BallAirborneOverRope` is emitted for cameras and commentary only. Fielders report grounded or airborne-from-outside state on each touch (Section 4). The rules engine ends the ball.
- Fence or sight screen beyond the rope: optional reflecting plane, for show only.
- Batter body: capsules for pads and body come from the contact model per step (below), so they move with the batter.

#### Delivery model

`FDeliveryPlanner` becomes `FDeliveryModel`. It takes the one `FDeliveryIntent` and one `FBowlerSkill` defined in Section 3 (the `FBowlerIntent` and second `FBowlerSkill` drafted here are retired):

```cpp
FDeliveryPlan FDeliveryModel::Plan(const FDeliveryIntent&, const FBowlerSkill&, const FVariationDef&,
                                   const FBallContext&, FRandomStream& BowlStream);
```

Steps: pick release point from the bowler's arm, side of the wicket and height; set spin rate and seam yaw from type and variation; scatter the target by skill and release error; draw the ball's hidden values into `FBallDraws`; solve the release velocity with the existing bisection `AimAt` (now including swing and Magnus because it steps the real physics; an analytic first guess is optional); then a second line correction pass as `Plan` does today. For the full ground or Pro controls, the no-ball is decided from `FDeliveryIntent::CreaseError` (front foot against the popping crease), not a chance roll; box Simple controls keep one release press. The plan keeps `PitchPoint`, `Difficulty` and adds predicted `ArrivalAtBat` and `LineAtStumps` for the batting side and the true predictor.

#### Contact model (bat, pad, body)

Replace the timing-only `Judge` with a small geometric model that stays cheap and deterministic:

```cpp
// FShotIntent is defined in Section 3 (the FShotInput drafted here is retired).
struct FBatPose    { FVector SweetSpot; FVector Face; FVector SwingDir; float HalfWidth, Length; };   // at contact time
UENUM() enum class EContactKind : uint8 { Miss = 0, Middle = 1, InsideEdge = 2, OutsideEdge = 3, TopEdge = 4, Pad = 5, Body = 6 };
struct FContactResult      // the only definition; Section 3 adds ShotFit and the HUD reads Quality from here
{
    EContactKind Kind; FVector2D FaceOffset; FVector ExitVelocity; FVector ExitSpin; FVector Point;
    float ContactTime;           // exact, solved inside the step
    float Quality;               // from the face offset
    ETimingQuality Timing;       // Miss/Edge/Good/Perfect, derived from Kind and FaceOffset, plus the early/late sign
    float ShotFit;               // from Section 3
    bool bBeaten;                // no bat contact
};
```

The contact model is a hybrid: input decides where on the face the ball meets the bat and how fast the bat moves; a small physical formula decides the exit; an aim pull steers the result toward the player's intent. That is what keeps Simple two-button controls fair while Pro uses the same physics.

1. Footwork moves the batter's stance and the contact plane (`ContactX` becomes per-shot: forward for front foot and down the track, back for back foot). This changes the predicted arrival time and the ball's height and line at contact, so playing back to a short ball is easier, as in real cricket.
2. Each shot type defines a bat path: a swept rectangle around the time of contact, from `FShotProfile` (plane angle, reach box, contact time `Lead`, sweet-spot path, ideal ball height and line, power scale, default loft). `FShotProfile` is derived from the shot's animation clip at import, so the sim's bat and the drawn bat agree (Section 5A); a data test checks they match.
3. Contact time is solved analytically inside the step: interpolate the ball between the step's start and end, and the bat pose along its path, to the exact sub-step time where the ball centre crosses the bat plane. Evaluate the face offset there, apply the impulse, and integrate the rest of the step. Never resolve at "the first step past `BatArrival`", which is up to 4.2 ms or about 16 cm late at 38 m/s. There is no stepped bat collider and no Chaos: a bat and ball close at about 68 m/s, 28 cm per step, far more than an edge's width.
4. Timing error moves the bat along its path; line and height error from the ball's real position versus the shot's ideal box give a 2D offset on the face. The offset picks the kind: near the sweet spot is Middle, past a side is an inside, outside or top edge, beyond the face is Miss. `ETimingQuality` for the HUD is derived from this, so there is one source of truth for "edge".
5. Exit velocity: normal component `v_n' = e_A(d) * (-v_in_n) + (1 + e_A(d)) * V_bat_n`, with `e_A` about 0.25 to 0.3 at the sweet spot (15 to 25 cm from the toe on the centre line), falling to about 0.1 at the toe and edges, times `BatCORScale` for a tennis ball. Tangential: `v_t' = (1 - f) * v_in_t + f * V_bat_t` with a small `f`, which gives glances and late cuts that use the pace. A dead bat (V near 0) gives a 4 to 10 m/s block. Then blend the horizontal direction toward the player's aim by `Quality^2 * AimAssist` (a difficulty value); the vertical launch stays physical, from face angle plus loft, so mistimed lofts still balloon into catches. Edges tilt the face normal sharply, so they fly fine.
6. If the bat misses, solve the ball's path against pad and body capsules the same analytic way, with capsules posed from the shot profile at contact time, not from the animation. A pad hit records the facts LBW needs: pitch point, impact point, whether the batter was playing a shot, and a projected path to the stumps from the true `FBallPredictor`.

Seeded scatter stays, but comes from the ball's `contact` child stream so adding a draw elsewhere does not change shot outcomes in existing tests.

#### Prediction for AI and fielders

`FBallPredictor` wraps "copy state and step" so everyone uses one path:

```cpp
struct FBallTrajectory { TArray<FBallSample> Samples; /*every Nth step*/ TArray<FBallContact> Contacts; };
FBallTrajectory FBallPredictor::Run(FBallState, const FBallContext&, float MaxSeconds, int32 SampleEvery = 4);
bool FBallPredictor::FirstAt(const FBallTrajectory&, TFunctionRef<bool(const FBallSample&)>, FBallSample& Out);
```

There are two uses of one function:
- **True prediction**, from the real state including `FBallDraws`: fielders find their intercepts, the keeper and slips read edge trajectories, and LBW projects from the pad with the bat and pads removed (Hawk-Eye style; any "umpire's call" margin is a rules setting). Fielding's `FBallForecast` (Section 4) is this trajectory.
- **Perceived prediction** for the AI batter: the predictor run on the nominal ball, without the hidden seam and bounce draws, plus noise scaled by skill and difficulty. This is Section 3's `FBallReadout`. Otherwise the AI would never be beaten by seam movement.

Each prediction is computed once per change of state (release, bat, deflection, throw) and cached on `FDeliverySim`, not every frame. Cost is small: a full trajectory is at most about 1,500 steps, microseconds. The AI batter scores candidate shots with the contact formula only and simulates flight for the chosen one.

#### Events to the rules engine

Physics emits facts only. Extend `EDeliveryEventType` with: `Pitched` (first bounce, with position for LBW and wides), `HitPad`, `HitBody`, `Edged` (with kind), `GroundedBeyondBoundary` (with `bFirstGroundContact`), `TouchedRope`, `BallAirborneOverRope` (presentation only), `HitFence`, `BailsOff`. No "entered catch zone" event is needed: catches stay a fielding fact (`Caught` with `bOnTheFull`). `FDeliveryEvent` gains `FVector Position` and a `uint8 Detail` field. Box nets keep `HitNet` with `ENetType`. The rules engine turns these into runs, extras and dismissals, as `FBoxCricketRules::Resolve` does today.

#### Rendering and replay

- The sim never reads a frame time. The game mode calls `FDeliverySim::Advance(DeltaSeconds)`, which runs whole 240 Hz steps and keeps the remainder in a `double` accumulator; `ACricketBall` draws `GetDisplayPosition()` and a spin rotation from `SpinAxisRate` for show. This is the existing pattern and stays.
- Brains and input run inside the step (overview principle 2). `FDeliverySim::StepOnce` calls the batter, bowler and run brains at their decision points (Section 3) and applies queued human input whose step index has been reached. Today `TickLiveBall` calls `WantsToSwing` and `WantsToRun` once per render frame before `Advance`, so at 30 fps the AI swings up to about 33 ms late against a 40 ms window. Fixing this is S0a.
- A ball is fully replayable from `FDeliveryRecord { BallSeed, stream ids, FDeliveryPlan, FShotIntent and run calls by step index, preset ids, tuning hash, animation hash }`. Input is stored by step index, not wall time.
- Seeds: `BallSeed = Hash(MatchSeed, Innings, DeliveryIndex)`, with child streams `contact`, `field`, `throw`, `batAI`, `bowlAI`, `runAI`; toss and AutoBat have their own streams. Today one stream seeded from `GenerateNewSeed()` feeds the toss, every ball's seed and AutoBat, so any extra draw shifts every later ball.
- Determinism rules: one thread, fixed order of collider checks, no `FMath::FRand` (only passed-in streams), no randomness inside `Step`, no physics engine (Chaos) in the sim, integer step clock. Scope: guaranteed for the same binary on the same machine (D-008). Goldens compare events and scores first; the exact state hash is a secondary check, regenerated on Xcode or engine upgrades. Cross-architecture determinism (`-ffp-contract=off`, custom trig) is only for a future online mode.

#### Testing

Keep `Tests/FlightTests.cpp` and `FuzzTests.cpp` passing on the box preset. Add these headless property tests:
1. No-drag flight matches the analytic parabola within 1 cm over 2 s; with drag, terminal velocity equals `sqrt(g/k)`; a ball dropped from 2 m onto a rigid plane with e = 0.58 rebounds to about 0.67 m.
2. Prediction equals live, bit for bit, for many seeds, including after bounces with variability.
3. Energy never rises at a bounce, net or bat contact with a still bat.
4. Mirror symmetry: a left-arm bowler or left-handed batter mirrored in Y gives a mirrored trajectory (this would have caught the swing-direction bug).
5. Swing and turn reference bands: new ball, 36 m/s, 20° seam deflects 0.25 to 0.6 m at 15 m; new-ball reverse at 40 m/s is at most a third of conventional; old ball reverses at 36 m/s; a finger spinner at 22 rev/s turns 2 to 6° on a turning pitch; turn grows with `Mu` and is larger for slower balls.
6. No tunnelling at 45 m/s through stumps, rope or nets across seeds and sub-step phases, and bat contact offset independent of step phase.
7. Edge rate rises with timing error, and edges go fine of square more often than not.
8. The three rope cases: caught over the rope by a fielder grounded inside is not a boundary; first bounce beyond the rope is six; rolling into the rope is four.
9. Box preset compatibility: existing `FlightTests` pass with tennis k = 0.013 /m, e = 0.56 and grip 0.84 on the new surface model.
10. LBW projection matches a known path; replay hash per preset; a fuzz run prints a pitch map and swing/turn histogram against the reference table.

### Changes to existing code

- `Flight/BoxGeometry.h`: keep the `GullBox` constants but use them only to build `FVenueGeometry::Box()`. All other code reads the venue from `FBallContext`.
- `Flight/BallFlight.*`: becomes `FBallPhysics`. `Step` takes a context and no random stream; constants move into `FBallSpec` and `FSurfaceSpec`. `SpinKick` is replaced by `SpinAxisRate` and the impulse bounce. A shim maps the old kick to a spin rate for one migration commit only; it is deleted once the box goldens are re-baselined on purpose. `PredictAtX`, `PredictFirstBounce`, `AimAt` move onto `FBallPredictor` and `FDeliveryModel`.
- `Flight/DeliveryPlanner.*`: becomes `FDeliveryModel`. `FBowlingTuning` stays as the computer bowler's ranges and feeds `FDeliveryIntent` and `FBowlerSkill`. `ReleasePoint()` stops being a constant.
- `Flight/Batting.*`: `Judge` and `Strike` become `FContactModel::Resolve(ball, shot, bat pose)`. `FBattingTuning` timing windows stay and add per-shot profiles. The box game can keep a "simple" profile that reproduces today's outcomes.
- `Flight/DeliverySim.*`: keeps its role as the orchestrator. It holds a `FBallContext`, calls brains and queued input inside `StepOnce`, solves contact time inside the step, adds pad and boundary handling, and caches predictions. The throw becomes a real flight through `FBallPhysics` (with a seeded accuracy error) instead of a lerp, so overthrows and direct hits come from physics.
- `Rules/DeliveryTypes.h`: new event types and the position and detail fields listed above.
- `Game/CricketBall.*`: add spin rendering and seam orientation for show, and pick the mesh and material from `FBallSpec`.
- `Flight/Fielding.cpp`, `ComputerBatter.cpp`: switch their private step-ahead loops to `FBallPredictor`.

### Risks and open questions

- Floating point determinism across platforms: UE5 `FVector` is double, and compilers may fuse multiply-adds differently on Apple Silicon versus x64. Scoped to "same binary, same machine" (D-008); cross-machine lockstep would need `-ffp-contract=off` and custom trig, and is only relevant if online play is ever approved (open question 5).
- Tuning versus realism: swing, seam and spin numbers are tuned by feel against the reference table above, with a debug view showing predicted path and pitch map.
- Bisection aim cost: low. One full prediction is microseconds, and the AI batter scores candidate shots with the contact formula only.
- Contact model depth: decided by Section 3. In Simple controls the game infers the shot from aim and predicted length; the hybrid contact keeps that fair.
- LBW in box cricket is off by default; the full format needs it. The projection is physics, but "umpire's call" margins and pitched outside leg are rules settings, owned by Section 1.
- Animation sync: the batter animation must reach the contact point at the simulated contact time. The sim must lead and animation must follow (warp or blend), never the reverse.
- Changing `SpinKick`, the bounce model and step order will shift existing seeded test outcomes. Do it in one migration commit that re-baselines the box goldens on purpose (with the diff), then delete the shim.


## 3. Batting, bowling, input and AI decisions

This section covers what the player presses, how a press becomes a shot or a delivery, the attributes that scale the outcome, and how the computer bats, bowls and captains. Physics of flight, rules and scoring belong to other sections; here we only consume `FDeliverySim`, `FBallPhysics`, `FContactModel` and the scorecard.

### Exists today

- `Source/GullCricket/Flight/Batting.h/.cpp`: `FBattingModel::Judge` grades a swing into `ETimingQuality` (Miss, Edge, Good, Perfect) from `TimingError` against `FBattingTuning` windows (0.04 / 0.09 / 0.15 s) and a reach box. `Strike` turns `FSwing` (2D aim, `bLofted`, timing error) into a velocity: edges fly square or behind, early swings drag to leg, late ones slice to off. One shot shape only; no footwork, no shot type, no per-player skill.
- `Source/GullCricket/Flight/ComputerBatter.h/.cpp`: `FComputerBatter::Face` rolls a timing error (triangular spread scaled by `FDeliveryPlan::Difficulty`), a loft chance boosted by `PressureFor(RunsNeeded, BallsLeft)`, a leave decision for wide balls, and a random gap angle from a fixed list. `WantsToRun` compares throw-in time with run time plus caution. It does not look at the line, length or type of ball.
- `Source/GullCricket/Flight/DeliveryPlanner.h/.cpp`: `EDeliveryStyle` (Fast, Medium, OffSpin, LegSpin), `EReleaseQuality` (Perfect, Good, Loose, Overstepped). `Plan` picks a random ball from `FBowlingTuning` ranges. `PlanChosen` takes the player's spot (length, line) and release error, and scatters the ball on a poor release. Release point is a box-cricket constant. `ClampSpot` hard-codes box dimensions.
- `Source/GullCricket/Game/BatterPawn.h/.cpp`: owns all input. `CreateControls` builds a `UInputMappingContext` in code: an `AimAction` (WASD, arrows, left stick), `LoftAction` (Shift), and one action per `EGullCommand` (Hit, HitLofted, SendBack, Accept, One..Four, Up/Down/Left/Right, Pause). Commands are forwarded to the game mode through `FOnGullCommand`. Also plays the swing (`PlaySwing`, `FollowBall`, `SetTimeToBall`) and shows the aim arrow.
- `Source/GullCricket/Game/BowlerCharacter.h/.cpp`: run-up and action animation only (`StartRunUp(Seconds)`, `GetHandLocation`). The game mode decides the ball.
- `Source/GullCricket/Game/BoxCricketGameMode.h/.cpp`: turn flow and all input interpretation. `HandlePlayCommand` maps Hit to swing, then to run call; One..Four pick `State().Style`; Hit in `DeliverySetup` starts the run-up and a second Hit in `RunUp` calls `LetGo(PhaseTime - (RunUpSeconds - ReleaseLead))`. `TickBowlingAim` moves `Spot` with the aim stick. `TickAutoBat` (cvar `gull.AutoBat`) is a crude test bot. Tuning structs (`FBattingTuning`, `FBowlingTuning`, `FComputerBattingTuning`) are `UPROPERTY` members on the game mode.
- `Source/GullCricket/Game/CricketPoses.h/.cpp`, `BatterRig.h`: one procedural shot `CricketPoses::Shot(From, Time, Lead, Angle, bLofted, Reach)` parameterised by angle and loft, plus stance, getting ready and the bowling action. Right-handed only.

What is good and should be kept: pure, deterministic, `FRandomStream`-driven models that are unit-tested (`Tests/FlightTests.cpp`, `FuzzTests.cpp`) and can be played out headless (`FComputerBatter::PlayOut`). The new design keeps that split: plain C++ models in `CricketCore` (`Sim/` and `AI/`), thin actors in `Game/`. One known problem: `ComputerBatter.h` documents `WantsToRun` as "ask every frame", and the game mode polls both AI calls per render frame; Section 2 moves them inside the step.

### Proposed design

#### 1. Shot model (batting)

Replace "aim + loft" with an explicit intent that both the player and the AI produce:

```cpp
UENUM() enum class EShotType : uint8 { Leave, Defend, Drive, Loft, Pull, Cut, Sweep, Glance };
UENUM() enum class EFootwork : uint8 { Auto, Front, Back, Advance };

struct FShotIntent
{
    EShotType Type = EShotType::Drive;
    EFootwork Feet = EFootwork::Auto;  // v1 uses Auto, Front, Back; Advance is Pro and later
    FVector2D Aim = {0, 1};      // direction on the ground, batter's frame (off side positive)
    bool bLofted = false;
    float Aggression = 0.5f;     // Pro only, later; fixed at 0.5 in Simple and Standard
    int32 PressStep = 0;         // sim step of the button, used for the timing error
};
```

In Simple controls the shot type is chosen by the game, not the player: the player gives direction plus ground or loft, and the game picks defend, drive, pull, cut or flick from the aim and the predicted length, then animates and resolves it as that shot. That gives shot variety in output, not input, and fixes the "cover drive for everything" debt (KD-2). The v1 shot set is defend, leave, drive, pull, cut, plus loft; sweep and glance come later.

`UShotDefinition` (one per shot type, in the game module) holds the shot's `FShotProfile` (Section 2; derived from its clip), the ideal length and line bands (cm from stumps), allowed aim arc, launch pitch range, power multiplier, base edge risk, preferred footwork, the clip and the HUD name. The batting model calls `FContactModel::Resolve` (Section 2) and fills `ShotFit` into the one `FContactResult`:

```cpp
static FContactResult Resolve(const FBattingTuning&, const FShotProfile&, const FShotIntent&,
                              const FBatterSkill&, const FBallState& AtBat, int32 TimingErrorSteps, FRandomStream& Contact);
```

`ShotFit` (0..1) scores how well the chosen shot suits the ball: a pull to a full ball or a cut to a ball on the stumps fits badly. The effective timing windows are `Tuning.PerfectWindow * Skill.TimingScale * Lerp(1, 0.5, 1 - ShotFit) * SetnessBonus`. Poor fit raises edge and miss chance (through the face offset), which is where bowled, LBW and caught behind come from (the rules section reads `bBeaten` and the ball position to judge LBW and bowled). Timing grades stay Miss, Edge, Good, Perfect, with an early/late sign.

Required HUD output after every shot (not optional): a timing bar with "EARLY 60 ms" or "LATE", and a one-line reason after a dismissal or mistimed shot built from `ShotFit` and timing, such as "Late, and a pull to a full ball". Randomness is accepted when it is explained.

"Getting set": the human batter has a visible form meter. It fills as the batter survives balls (leaving well also fills it), slightly widens the timing window through `SetnessBonus`, and resets for a new batter. The AI uses the same set-ness in `FMatchSituation`.

Footwork `Auto` picks front or back from the predicted pitch length; in Standard controls an explicit wrong choice shrinks `ShotFit`. Leave is a real choice: no contact, and if the ball hits the stumps or pad the rules decide.

Left-handed batters mirror the aim X and the pose. This is one flag on `FBatterSkill` and one mirror in `CricketPoses::Shot`.

#### 2. Delivery model (bowling)

```cpp
UENUM() enum class EBowlerType : uint8 { Fast, FastMedium, Swing, OffSpin, LegSpin, LeftArmOrthodox, LeftArmWrist };
// Values frozen; v1 uses 4-5 per type (Stock, Bouncer, Yorker, Slower, plus one swing or spin variation).
UENUM() enum class EDeliveryVariation : uint8 { Stock = 0, Bouncer = 1, Yorker = 2, Slower = 3, Inswing = 4,
  Outswing = 5, Cutter = 6, Googly = 7, Arm = 8, Flipper = 9, Doosra = 10 };   // 6-10: later, data only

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

A bowler type's variations and their `FVariationDef`s (speed range, swing or drift amount, spin rate, seam deviation, length bias, accuracy penalty) live in a text table (CSV or JSON), wrapped by a thin `UBowlerTypeDefinition` only if editor UI is needed. `FDeliveryPlanner::PlanChosen` becomes `FDeliveryModel::Plan` (Section 2). Release point comes from the bowler's arm, side of the wicket and the venue geometry, not the constant in `ReleasePoint()`. `ClampSpot` takes the pitch length from the venue. The current computer `Plan` becomes the AI bowler choosing an `FDeliveryIntent` and calling the same function, so the player and the computer share one path.

Release: box Simple controls keep one timed release press and the aim spot, as today; in gully cricket a no-ball is a nuisance, not a skill test. For the full ground or Pro controls only, the run-up adds a first "plant" press that sets `CreaseError` from a moving foot marker; `CreaseError > 0` is a front-foot no-ball, decided by the rules section. Higher `Effort` speeds the marker. Release quality scatter keeps the current `Perfect/Good/Loose` grades, scaled by `FBowlerSkill::Accuracy`.

The fun of bowling is a contest of plans: after a few balls the HUD shows the batter's weak zones, and set-ups (two bouncers then a yorker) are rewarded. The release bar can confirm a perfect release with a visible cue.

#### 3. Player attributes

```cpp
USTRUCT() struct FBatterSkill
{
    bool bLeftHanded = false;
    float Zones[8];            // timing scale per shot zone: fine leg, square leg, midwicket, straight, cover, point, third man, lofted
    float VsPace = 1.f, VsSpin = 1.f;
    float Power = 1.f, Temperament = 0.5f, RunningSpeed = 1.f;
};
USTRUCT() struct FBowlerSkill { EBowlerType Type; float Pace, Accuracy, Movement, Variation, Stamina; };  // the only definition
USTRUCT() struct FFitness  { float Energy = 1.f; float RecoverPerOver = 0.15f; };  // later (cut list 11)
```

`UPlayerAsset` (or a row in a CSV-backed `UDataTable`) bundles name, kit, `FBatterSkill`, `FBowlerSkill`, `FFielderSkill` and role (opener, keeper, all-rounder). Squads are arrays of players in a `UTeamAsset`. Box teams show 3 to 4 readable traits on a player card (Timing, Power, Pace or Spin, Fielding), mapped onto these structs; the 8 zones stay internal. Fatigue is deferred; when it comes, it lives in runtime state (`FPlayerMatchState`): bowling drains by `Effort * StaminaCost`, running drains by runs, rest between overs recovers.

#### 4. Input (Enhanced Input, assets not code)

Move the mappings out of `ABatterPawn::CreateControls` into `IMC_*`/`IA_*` assets so they can be rebound and shown in UI. Those assets are binary, so a C++ or Python builder (like `Scripts/create_assets.py`) generates them from a source table, which keeps the bindings reviewable as text. `AGullPlaytester` must drive the same input actions.

Three control schemes, all as data:
- **Simple (default):** WASD or left stick to aim, a ground key and a loft key, as today. Shot type and footwork are automatic. Fully playable on a MacBook keyboard; this is the scheme that gets the polish.
- **Standard:** Simple plus a front/back foot modifier (one held key or bumper) and a defend/leave key. One extra reading decision per ball.
- **Pro (later):** dedicated shot buttons, Advance, analogue aggression and the bowling plant press.

Bindings:
- `IMC_Batting`: `IA_ShotAim` (Axis2D: left stick, WASD), `IA_Ground`, `IA_Loft`, `IA_FootModifier` (Standard), `IA_DefendLeave` (Standard), `IA_Run`, `IA_SendBack`.
- `IMC_Bowling`: `IA_BowlAim` (Axis2D) for the target marker, `IA_Variation` (D-pad cycles, 1..5 keys), `IA_WicketSide`, `IA_StartRunUp`, `IA_Release`; `IA_Plant` and `IA_Effort` for Pro only.
- `IMC_Captain`: field menu, bowling change (full ground).
- `IMC_Menu`: existing menu navigation.

The shot table lives in `UShotSelectionMap` (text-backed rows: scheme, button, aim arc, footwork, predicted length band, resulting `EShotType`), so it can be tuned without C++.

New component `UCricketInputComponent` (on the player controller, not the pawn) swaps mapping contexts by phase and emits `FShotIntent` / `FDeliveryIntent` updates through delegates. A new `ACricketPlayerController` owns it, so the batter pawn no longer owns the camera and input together, and local two-player (pad per player) becomes possible.

#### 5. AI: one interface for player and computer

```cpp
class ICricketBatterBrain  { virtual FShotIntent Decide(const FBallReadout&, const FMatchSituation&, FRandomStream& BatAI) = 0;
                             virtual ERunCall WantsRun(const FRunReadout&, const FMatchSituation&, FRandomStream& RunAI) = 0; };
class ICricketBowlerBrain  { virtual FDeliveryIntent Decide(const FOverPlan&, const FBatterProfileView&, const FMatchSituation&, FRandomStream& BowlAI) = 0; };
class ICricketCaptainBrain { virtual FCaptainOrders OnEvent(ECaptainEvent, const FMatchSituation&) = 0; };
```

**Rule: brains never see the sim, the true future, or the opponent's intent, plan or input; only readouts.** Each brain has its own random stream (overview principle 3), so an AI tuning change does not shift physics or catch draws or break goldens.

`FMatchSituation` is a read-only snapshot from the rules section: runs needed, balls left, wickets left, required and current rate, phase (powerplay, middle, death), partnership, batter set-ness (balls faced), and the format. `FBallReadout` is what a batter can see after release: the perceived prediction (Section 2) of pitch point and line at the stumps, with noise scaled by skill and difficulty, plus speed and type. `FRunReadout` is built by the sim: ball position and velocity, the nearest fielder's distance and heading, partner state, with noise scaled by `RunJudgement` and difficulty. The AI bowler sees an `FBatterProfileView`, never the human's input.

AI decisions are plain C++ scored rules (dual utility). Not behaviour trees or StateTree: decisions are few and event-triggered, and Core has no Engine. Response curves are plain piecewise-linear structs, baked from data at match start (no `UCurveFloat` in Core).

**Decision points.** Brains are called inside the 240 Hz step at these moments only, never per tick: release (batter shot), bat contact, after the 0.2 s run lockout, each crease arrival ("another?"), gather, fumble or overthrow (re-evaluate), every 0.1 s during a `Wait` call (up to 0.6 s), over end, wicket and phase change (captain). The human brain is polled at the same points for a pending, step-stamped intent of the same type the AI produces.

- `FAIBatter` (replaces `FComputerBatter`): reads the delivery and scores each legal shot as expected value: `U(shot) = E[runs | shot, ball, field] - λ(situation) * P(out | shot, ball, field)`. `P(out)` comes from `ShotFit`, zone skill and the catchers in the aim arc; `E[runs]` from the gap and boundary distance on that line. `λ` is the value of a wicket in runs, defined in `FPressureModel` (which replaces `PressureFor`): it falls as balls run out, falls with wickets in hand, and rises for a new batter. (The original `ShotFit * SkillZone * RiskTolerance` multiplied every option by the same factor, so it could not change which shot wins.) Rank categories handle overrides: "leave or defend only" when the ball is unplayable or λ is huge, "must hit" when 4 are needed off the last ball. A softmax with the difficulty's temperature picks within the top category. Aim goes toward gaps in the current field instead of the fixed `Gaps[]` array. Timing error stays the triangular roll, scaled by skill and difficulty.
- `FAIBowler`: at the start of an over builds an `FOverPlan` (six intents, e.g. stock, stock, bouncer, stock, yorker, slower for death overs) from plan templates per bowler type and phase. Each ball it nudges the target toward the batter's weakest zones (lowest `FBatterSkill::Zones`). Per-innings struggle memory is deferred.
- `FAICaptain` (full ground): picks the next bowler by quota and freshness (respects max overs per bowler and no consecutive overs) and sets fields from a lookup table of `UFieldPlacement`s per phase, bowler type and batter hand. Batting-order promotion, strike-rotation requests and declarations are cut from the first release.

The human side is the same interfaces backed by input: `FPlayerBatterBrain` returns the pending intent built by `UCricketInputComponent`. The match code calls the brain without knowing who is behind it, which also lets `gull.AutoBat` and the playtester use the real AI.

**Metrics harness.** `gull.SimMatches N preset difficulty` plays headless AI vs AI and writes a CSV: run rate by phase, wickets per innings, dismissal mix, boundaries per 100 balls, dot-ball share, 200+ frequency (full ground), chase win rate, innings length and run outs per match. Tests assert bands, not means. It starts in S1 and runs in every slice. Box bands are a design decision taken after slice A (today: under 2 fours per 100 balls, the computer won 52 of 69 matches, and the dismissal mix is about 24% caught and 27% run out). Proposed full-ground T20 bands for Normal vs Normal: 8.0 to 10.5 runs per over, caught 55 to 70% of wickets, run out 5 to 12%, stumped 1 to 5%, chasing side wins 40 to 60%.

#### 6. Difficulty

`UDifficultyAsset` (Easy, Normal, Hard, Legend) holds multipliers only, no logic, in three groups:
- **Cognition** (AI): readout noise, reaction delay, shot-selection temperature, λ bias (a reckless AI on Easy), run-judgement noise.
- **Execution** (AI): timing spread, bowler accuracy, plan adherence.
- **Assists** (human): timing window scale, pitch marker (on by default on Easy), aim pull, wider release bar.

Batting and bowling difficulty are separate, with two visible sliders: "My timing window" and "Computer bowling accuracy". Settings pick one asset; the game mode applies it once at match start.

Fairness rules: difficulty never changes hidden player attributes in quick play (only a labelled "Legend" team may); the AI never reads the human's input or plan; both teams use the same fielding model; no outcome-level rubber-banding (catch rolls, edges and physics never change with the score). On Easy the AI bowler gets a visible "loose ball budget" (one or two full tosses or long hops per over, not secretly worse physics), and filtered randomness stops streaks such as three drops in a row. Adaptive difficulty is deferred; if added, it changes cognition only, at most once per over, with a dead zone, and is off in the last two overs and the super over.

Validation: AI vs AI does not measure difficulty for a human. Playtester "Timed" bots at errors of 0.04, 0.08 and 0.12 s play against each difficulty, targeting a win-rate curve (about 70/50/30% for the middle bot on Easy/Normal/Hard), confirmed by the user playing.

#### Data flow per ball

1. Captain brain sets bowler and field at over start (on events: over end, wicket, new phase).
2. Bowler brain (or player input) fills `FDeliveryIntent`; `FDeliveryModel::Plan` makes `FDeliveryPlan`.
3. Batter brain (or queued input) fills `FShotIntent` at release; the sim resolves contact through `FContactModel` at the exact contact time.
4. Running calls come from `WantsRun` at each decision point, on an `FRunReadout`. Outcome goes to rules and scoring.

### Changes to existing code

- `Flight/Batting.*`: add `EShotType`, `EFootwork`, `FShotIntent`, `FContactResult`, `Resolve`. Keep `Judge` and `Strike` as the Drive/Loft path so current tests still pass; `FSwing` becomes a thin adapter until callers move.
- `Flight/DeliveryPlanner.*`: becomes `FDeliveryModel`. `EDeliveryStyle` maps onto `EBowlerType` plus `EDeliveryVariation`; `PlanChosen` and `Plan` both route through the intent-based `Plan`. `ReleasePoint` and `ClampSpot` read venue geometry instead of constants.
- `Flight/ComputerBatter.*`: becomes `FAIBatter` behind `ICricketBatterBrain`; `PressureFor` moves into a shared `FPressureModel` that defines λ and also counts wickets. `WantsToSwing` and `WantsToRun` stop being polled per frame and are called at decision points inside the step.
- `Flight/DeliverySim.*`: `Swing(Aim, bLofted)` becomes a queued, step-stamped `FShotIntent`; stores `FContactResult`; builds `FBallReadout` and `FRunReadout`.
- `Game/BatterPawn.*`: remove `CreateControls`, `EGullCommand` handling and `ReadAim`; keep presentation (`PlaySwing` takes `EShotType` and footwork). Add mirror for left-handers.
- New `Game/CricketPlayerController.*` and `Game/CricketInputComponent.*`; `Content/Input/` holds the `IMC_*` and `IA_*` assets. `Config/DefaultInput.ini` unchanged apart from removing anything the code-built context relied on.
- `Game/BoxCricketGameMode.*`: `HandlePlayCommand`, `TickBowlingAim`, `LetGo`, `TickAutoBat` move into the player controller and brains. Tuning `UPROPERTY`s move into text-backed data (cvars or JSON that reload without a C++ build), so box cricket is a preset (short pitch, two bowler types, box field positions).
- `Game/BowlerCharacter.*`: take run-up length and pace from `FBowlerSkill`; support over/round the wicket and left arm. The foot-plant moment for the crease marker is Pro and full ground only.
- `Game/CricketPoses.*`: new shots (defend, leave, pull, cut, back-foot variants) come as clips from the video-fit exporter (Section 5A), with `FCricketerPose` kept as the procedural layer and a left-hand mirror. `Shot()` keeps its signature for Drive/Loft.
- Tests: extend `FlightTests` with shot-fit cases (pull to a short ball beats pull to a yorker), and the metrics harness with bands per preset and difficulty.

### Risks and open questions

Cross-cutting risks are in the risk register (R1, R5, R14). Section notes:

- **Feel is untested by a human.** Every input change must be played by the user, not only by the bot (R1).
- Control complexity: settled as Simple (default), Standard and Pro-later, all as data. The hybrid contact (Section 2) keeps Simple fair while Pro uses the same physics.
- Animation coverage: each new shot needs a clip and must look right for both hands. This is the long pole (R5); the video-fit exporter is the mitigation.
- LBW and edges need the ball's path past the bat; the one `FContactResult` hands the rules section `bBeaten` and the pad facts without the batting code knowing the laws.
- Balancing AI: the metrics harness runs from S1. Every AI decision is deterministic from its own stream so failures replay.
- Field-aware aiming depends on the fielding section exposing placements in batter-frame angles; until then the AI batter keeps the fixed gap list.
- Multiplayer: intent structs are small and serialisable. Local two-player needs only a second input component (open question 5); online is not planned.
- Decided: difficulty scales assists and AI cognition and execution, never hidden player attributes. Open: should the player captain get a one-press "auto field" on the full ground?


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

1. Fielding and running stay in `CricketCore/Sim`, stepped at the same fixed 240 Hz as the ball. Each delivery's seed gives separate child streams for fielding takes (`field`), throws (`throw`) and runner AI (`runAI`); every draw happens in a fixed order inside the step. The same seed and the same inputs give the same ball, frame for frame, and a change in one system's draws does not shift another's. This is what makes replays, third-umpire checks and the 3,000-ball fuzz tests possible.
2. Ground geometry comes from the venue preset (`FVenueGeometry`, Section 2), not from `GullBox` constants. Fielding only asks `IGroundShape` (implemented by `FVenueGeometry`) for "is this point inside the field", "distance to boundary" and "where are the stumps".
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
- A plain lookup table (format phase, bowler type, batter hand) maps to a placement: powerplay vs middle vs death, pace vs spin. The captain AI (Section 3) picks one per over; the player can pick from a short list between balls. Placements are text-backed data. The separate `UFieldPlanBook` and `UFieldPresetAsset` are dropped.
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
    void Step(const FBallState& Ball);                  // steering for all fielders, one sim step
    int32 GetBallWinner() const;                        // fielder who will meet the ball first
};

// One motion model for both prediction and stepping.
struct FFielderMotion {
    static float TimeToReach(const FFielderState&, FVector2D Point);   // analytic: reaction, accel, turn, braking
    static void  Step(FFielderState&, FVector2D Target);               // the same model, one sim step
};
```

#### Who goes where when the ball is hit

`FBallForecast` (an `FBallTrajectory` from the true `FBallPredictor`, Section 2) is built once per hit and after any change to the ball: it runs `FBallPhysics::Step` forward up to 6 s on a full ground (3.5 s in the box), keeping one sample every 4 steps (contacts kept exactly): time, position, height, speed, "still in the air", "grounded beyond the boundary". Cost: about 360 samples, cheap.

For each fielder and each sample, `FInterceptSolver` calls `FFielderMotion::TimeToReach` (reaction + accelerate to top speed + turning cost), not a straight-line `Dist / Speed`. Steering uses `FFielderMotion::Step`, the same model, so fielders do not aim for intercepts they then miss by a few frames ("fielder jogs past the ball"); a test steps a fielder to the predicted point and checks arrival within ±2 sim steps over a grid of headings and distances. A fielder's intercept is chosen like this:
- Catchable on the full: the first sample where the fielder arrives before the ball (minus reach, plus dive reach for a fielder rated to dive). A catchable ball is never allowed to bounce.
- Ground ball: the sample that minimises `arrive + pickup + throw flight to the end in danger` (the "best play"), not just the earliest reachable sample. This attacks balls heading deep.

Then:

- Ball winner: the best intercept. If the ball is in the air at that sample and reachable below `CatchHeight`, the task is `Catch`; otherwise `Chase` (stop it). On `Replan` the current winner keeps the job unless a new one is at least 0.15 s better (hysteresis), so two fielders do not swap back and forth.
- Catch call: if two fielders can both get under a skier, the one with the earlier arrival and higher `CatchSafe` calls; the other drops to `Back` behind him. This is a deterministic tie break (index order last), so no two fielders collide under a catch.
- Backer up: the next fielder whose intercept is later than the winner's goes to a point on the ball's line 10 to 15 m behind the winner, to cover a fumble.
- Stumps: keeper to the striker's stumps, bowler (or mid-on / mid-off if the bowler is the winner) to the bowler's stumps. A third fielder backs up throws at the end the runners are most likely to be run out at.
- Boundary rider: on a full ground, if the forecast reaches the boundary before any intercept, the nearest deep fielder still runs to cut the ball off along the rope (a "save" attempt, using `IGroundShape::DistanceToBoundary`). The rest walk in a few steps and hold. Second-fielder boundary saves come later (cut list 12).
- Relay: one relay fielder only when the forecast stop point is beyond `ArmRange`.
- Everyone else: hold position and face the ball (keeps the scene alive at no logic cost).

#### Steering and navigation

Plain kinematic steering inside the sim (`FFielderMotion`): seek/arrive with top speed, acceleration, braking distance and a turn-rate limit, and a rule that keeps fielders off the pitch strip unless chasing. A light separation force applies only to untasked fielders (Hold, walk-in), since it would break the prediction for tasked ones. During the delivery no fielder or keeper may stand in the camera's view of the pitch zone (fixes PLAYTEST bug 5, KD-3). A fielder is a 2D point with velocity; the body is pure animation.

Why not the alternatives:
- NavMesh / `AAIController::MoveTo`: a cricket field is an open convex area with no obstacles; pathfinding adds nothing, and NavMesh queries run on the world's frame rate, which breaks the fixed-step determinism and keeps the logic out of world-free tests.
- `UCharacterMovementComponent`: frame-rate dependent, floats drift between runs, and its collision would make replays diverge.
- Mass Entity: designed for hundreds to thousands of agents. We have 11 fielders and 2 runners; the overhead and the learning cost buy nothing. Revisit only if we add a crowd (crowd can use Mass independently).

The actor side interpolates between the previous and current sim step (as `GetDisplayPosition` already does for the ball). Locomotion v1 is a speed blend space plus start, stop and plant-and-turn clips chosen from sim events, with stride phase taken from the distance travelled in the snapshot, so feet land in the same place in every replay. Motion Matching is an optional later upgrade for fielder locomotion only.

#### Catches and ground fielding

```cpp
struct FTakeAttempt { float BallSpeed, Height, Stretch, ReactionLeft, RunDistance; bool bDive, bCatch, bOverBoundaryEdge; };
struct FTakeOutcome { enum { Clean, Fumble, Dropped, MissedEntirely, Deflected } Kind; bool bCompleteControl; FVector NewVelocity; };
class FTakeModel { static FTakeOutcome Resolve(const FTakeAttempt&, const FFielderSkill&, FRandomStream& Field); };
```

- Catches stay a skill-weighted probability, by choice (it is the industry norm; a catch is not geometric the way a direct hit is). `Difficulty` is computed from today's terms in `TakeChance` (speed, suddenness, stretch, run) plus height (shin and above-head are harder), dive, and keeper vs fielder. `Chance = lerp(Skill.CatchSafe, floor, Difficulty)`. This keeps the existing tuning feel and only adds per-player skill.
- Hard catches must look hard: a dive, a late reaction, a ball at the shins or overhead. A dolly is not dropped unless its probability is really that low. Drops then read as fair.
- Outcomes beyond held/spilled: `MissedEntirely` (ball goes past, fielder keeps running), `Deflected` (parried, ball changes direction, may go to the boundary or be caught by a second fielder, which the replan picks up for free). Fumble on the ground costs `BusyUntil` time but keeps the ball near the fielder. `bCompleteControl` feeds run outs and stumpings (Appendix A2.7, A2.8).
- Boundary catch: fielding reports, for each touch, the ball position and whether the fielder was grounded beyond the rope or airborne from outside (Law 19.5.2, 2026). The rules module decides legality. Relay catches at the rope (toss up, step back in) come later (cut list 12).
- Player-timed catching is deferred; the player picks the throw end. AI uses the dice.
- Tuning targets for the full ground: the real dismissal mix is about 63% caught, 17% bowled, 8% run out, 6% LBW and 3% stumped. Today's box tallies are about 24% caught and 27% run out; the box target is a design decision (Section 3, metrics harness).

#### Throws

Throws become real ball flights, not lerps:

```cpp
struct FThrowPlan { EThrowTarget Target; /* Keeper, BowlerEnd, Relay */ int32 Receiver; FVector Aim; float Speed; bool bAtStumps; };
class FThrowPlanner { static FThrowPlan Choose(const FFielderState& Holder, const FRunnerPairState& Runners, const FFieldingSide& Side, const IGroundShape&); };
```

- Which end: `FRunOutEstimator` (see running) gives, for each end, the margin `runner's seconds to safe ground - (pickup + release + flight + break time)` and `P(out) = logistic(-Margin / σ)`, where σ grows with distance and shrinks with `Accuracy`. The thrower uses true values. Throw at the end with the bigger chance; if neither end is under threat, throw to the keeper (or to the bowler if nearer) to stop further runs. Today's rule (`> -0.25 s`) becomes the "go for it" threshold, tunable per team aggression.
- Relay: if distance to the target is above `Skill.ArmRange`, throw to the relay fielder (assigned in `OnBallStruck` for balls heading deep). The relayer catches and rethrows with a short `BusyUntil`.
- Accuracy: aim point = stumps (direct hit attempt) or receiver's gloves, with an error cone whose width grows with distance, hurry, off-balance pickup and lower `Accuracy`, drawn from the `throw` stream. Then `FBallPhysics` flies it. A direct hit is purely geometric: the ball volume touching the stump volume in a sim step. No more separate "direct hit" dice; expect the direct-hit rate to move a lot from today's flat 0.4.
- Overthrows: a throw that misses stumps and the receiver keeps rolling under `FBallPhysics`; the backer up chases it. Under the 2026 Law 19.8 only a throw directed at the stumps (or to stop runs or for a run out) is an overthrow, so the throw carries an `Overthrow` flag and a misfield does not. If it reaches the boundary the rules module scores 4 plus runs completed plus the run in progress if the batters had crossed. `bOverthrown` (careful throw after a wild one) stays as a cone shrink, since `PLAYTEST.md` shows it was needed.

#### Run outs, stumpings and the third umpire

Run out and stumping are decided from facts recorded in the sim step, not from a dice roll:

- `FWicketBreak { int32 Step; EPitchEnd End; EBreakCause Cause; /* DirectHit, GlovesOrHand, Bowled */ }` when the bails come off (ball hits stumps, or a holder with complete control within reach of stumps at that end "whips the bails").
- `FRunnerState::GroundedPastCreaseAt` records the first step at which the bat or a foot is grounded behind the popping crease (see running below). In the air does not count, matching Law 30; a bat that bounces up after grounding is still in (Law 30.1.2, with a test case).
- Out if, at `FWicketBreak.Step`, the runner who owns that end (`OutAt` logic, generalised) has no grounded contact behind the crease. Stumping uses the same check at the striker's end when the keeper holds a legal ball with complete control, the striker has left the crease (has moved forward or overbalanced in the batting model) and no run is attempted. The flat 35 percent stumping roll stays behind a flag until the batting model exposes the striker's back-foot position, so the fielding work does not block on Section 3; then it is deleted.
- Close calls: if the margin is under 3 sim steps (12.5 ms) either way, the sim marks the event `bReferral`. On the full ground the game pauses, re-simulates the ball from its record (Section 5A), plays the moment frame by frame from two angles, then shows the decision. The overlay draws the sim's crease fact, not the rendered bat. The decision is already known from the sim; the review is presentation, which keeps it deterministic and testable. The third-umpire view is S6 (cut list 6).

```cpp
// Everything EvaluateAt needs, so the pose is a pure function of (snapshot, t). Not reflected (TStaticArray).
struct FActorSnap { FVector2D Pos; float Heading, Speed, DistanceTravelled; uint8 ActionId; int32 ActionStartStep;
                    TStaticArray<int32,4> ActionEventSteps; /* take, throw release, dive start, contact */ };
struct FSimSnapshot { int32 Step; FBallState Ball; TStaticArray<FActorSnap,11> Fielders; TStaticArray<FRunnerState,2> Runners;
                      FActorSnap Striker, Bowler; EShotType Shot; EFootwork Feet; int32 HolderIndex; uint8 BailsOn; };
```

There is no standing replay buffer. When a replay starts, the ball is re-simulated from its `FDeliveryRecord` into a temporary `TArray<FSimSnapshot>` at the full 240 Hz (see "Settled overlaps"). The tests check that the replay matches the call.

#### Running between wickets

```cpp
enum class ERunCall : uint8 { None, Yes, No, Wait };
struct FRunnerState { int32 Batter; float X; float Y; float Vel; EPitchEnd GoingTo; bool bGrounded; int32 GroundedPastCreaseAt; /* step */ float StaminaFactor; };
class FRunnerPair {                       // replaces FRunningPair
public:
    void Call(int32 Caller, ERunCall Call, int32 Step);  // either batter can call; striker calls in front of square, non-striker behind
    void Step(const FRunnerSkill Skills[2]);
    int32 OutAt(EPitchEnd End) const;    // unchanged meaning
    float SecondsToSafety(EPitchEnd End) const;
    bool HasCrossed() const;             // for which runs count when one is out
    bool WasShortRun() const;
};
struct FRunOutEstimator {                // shared by FThrowPlanner (true values) and FRunDecider (perceived values)
    static float Margin(const FRunOutInputs&, EPitchEnd End);
    static float POut(float Margin, float Sigma);     // logistic(-Margin / Sigma)
};
```

- Calls: `Yes` sets off, `No` stays, `Wait` re-evaluates every 0.1 s for up to 0.6 s while the caller watches the fielder. Mix-ups are not a separate dice roll; they come from the AI partner's perception noise (`RunJudgement`), so they look like the batter's fault and scale with skill. Mix-ups come only from the AI partner, so the player is never blamed for the AI.
- AI partner may refuse once: when the human calls Yes and the partner's `P(out)` is above a high threshold, the partner shouts No (shown in the UI). A second human call always overrides.
- Player vs AI: the player controls the striker's calls with the current keys (`One`/`Two` becomes `Yes`, `SendBack` becomes `No`). `FRunDecider` (AI) decides for computer batters and for the non-striker from an `FRunReadout`, never from the exact `FDeliverySim::SecondsUntilThrownIn`: it runs when `E[runs] - λ(situation) * P(out) > 0`, with `P(out)` from `FRunOutEstimator` on perceived values (noise from `RunJudgement` and difficulty, fielder skill seen as a team average) and the same `λ` as shot selection. So one knob, the value of a wicket, drives shots and running, and death-over run outs rise naturally. Decision points: after the 0.2 s lockout, at each crease arrival, and on a fumble or overthrow.
- Movement: accelerate to top speed, slow down to turn (`TurnSeconds` becomes a deceleration plus turn time per batter), slide the bat in. Runners run a little off the pitch line (Y offset) so they do not run on the strip and so the two pass each other visibly.
- Grounding: a runner who arrives at the crease grounds the bat if they "slide" (AI slides when the margin is under 0.3 s, so not every run looks frantic; the player can hold a key to dive). `bGrounded` is false while the runner is leaping or the bat is lifted. This feeds run-out adjudication.
- Short run: if a runner turns before `GroundedPastCreaseAt` is set at that end, the run is flagged short and the rules module deducts it.
- Overthrows and boundaries: the runner pair keeps running while the ball is live; the rules module combines `RunsCompleted`, `HasCrossed()` and boundary events.
- Last batter stands (house rule): `FRunnerPair` gets a single-runner mode. The lone batter runs to the far crease and back for each run, is out at either end, and strike never changes. Today the game simply disables running; the new mode keeps the house rule playable with running.

#### Tests

- Pure tests per class: placement resolver, intercept solver (cover cuts off a drive, nobody reaches a six, two fielders under a skier do not both go), `FFielderMotion` predicted arrival equals stepped arrival within ±2 steps, take model monotonic in difficulty, throw planner chooses the endangered end, relay used beyond arm range, run-out adjudication at frame edges (grounded one frame before break = not out; bat bouncing up after grounding = not out).
- Determinism test: play 500 balls twice with the same seed, hash every snapshot, hashes must match. Run at 30 and 144 display fps to prove frame rate does not matter (this needs the brains-inside-the-step fix from S0a).
- Keep the existing match tallies (`MatchTests.cpp`) for both presets, with separate expected ranges for box and full ground.

### Changes to existing code

- `Flight/Fielding.*`: `FFieldingTeam` becomes `FFieldingSide`; `EFieldRole` is replaced by `EFieldPosition` plus `UFieldPlacement`; `HomeOf` moves to the box preset (`UFieldPlacement` data, with a test pinning today's numbers). `FFieldingTuning` becomes the default `FFielderSkill`. `TakeChance` and `Spill` move into `FTakeModel` with the same formula as the starting point. `Advance`'s straight-line lerp becomes `FFielderMotion`.
- `Flight/Running.*`: `FRunningPair` becomes `FRunnerPair` with 2D positions, per-batter calls and grounding. Throw fields move out of `FRunningTuning` into `FFielderSkill`. `StumpingChance` stays behind a flag until the back-foot fact exists, then is deleted.
- `Flight/DeliverySim.*`: `StepHeldBall`, `StepThrow`, `Throw`, `ReceiverAt`, `RunOut` move into a `FFieldPlay` helper owned by the sim; throws use `FBallPhysics`. The sim can emit `FSimSnapshot`s on request (for replays) and emits `bReferral` on events. Hard-coded `ReceiverRange`, `StumpAimHeight`, `MaxSecondsWithRunning` become preset values.
- `Flight/BoxGeometry.h`: only the box preset reads it; fielding reads `IGroundShape`.
- `Game/FielderCharacter.*`: driven by fielder index, not role cast (`static_cast<EFieldRole>(Index)` in `ShowFielders` goes). Adds dive, slide and catch animations keyed off sim events.
- `Game/BoxCricketGameMode.cpp`: `ShowFielders` / `ShowRunners` move to the ground-agnostic `FMatchDriver` and the actors that display it; the run keys move to the player controller (Section 5B decomposition). The referral pause and replay view come with the third-umpire work.
- `Tests/MatchTests.cpp`: role assertions change to positions; new tests listed above.

### Risks and open questions

Cross-cutting risks are in the risk register (R7, R14). Section notes:

- Tuning drift: moving from dice to geometry for direct hits and stumpings will change the match tallies. Plan: land the geometric version behind a flag and retune until the metrics bands and `MatchTests` ranges hold, then delete the dice path.
- Forecast cost on a big ground with 11 fielders and replans after every deflection is small (a few thousand intercept checks); measure it once on the Air with an Insights trace.
- Stumping needs the batting model to expose the striker's foot position; the dice stumping stays behind a flag until then.
- Player control in the field: AI fields by default and the player picks the throw end. Player-timed catches and manual fielder control are out of scope for the first full-ground release.
- Third-umpire presentation needs cameras and UI from Section 5; the sim side (referral flag, re-simulation) can ship first.
- Run-out law details (runner out of ground when the bat bounces up after grounding is not out, Law 30.1.2; complete control for run outs and stumpings, Appendix A2.7 and A2.8) are in the law table.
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

**Sim owns timing; clips plus a procedural layer.** Keep the rule that the sim owns positions and timing. But hand-keyed C++ pose structs alone will not scale to about 10 shot types × front/back foot × angles, several bowling actions, dives, throws, keeper takes and umpire signals. The hybrid, all on the anim worker thread:

1. **Clip layer.** A `UAnimSequence` (or a pose-key asset) sampled at an explicit time, not ticked (Sequence Evaluator). Each clip carries sync markers (`BackFootDown`, `FrontFootDown`, `Release`, `Contact`, `Take`, `ThrowRelease`). When an action starts, a piecewise-linear time remap puts each marker on the sim's event time (for example, the run-up is time-warped so `FrontFootDown` lands at the sim's front-foot step). This is motion warping in time, not root translation.
2. **Root.** The sim sets the actor transform. Root motion is stripped from clips at import but kept as a curve, so the sim's dive and slide kinematics can be tuned to match the clip.
3. **Procedural layer.** The existing `FCricketerPose` offsets (`ReachFor`, lean, look-at, grip) as an additive or override layer through a custom anim node, so the C++ knowledge is kept.
4. **IK last**, in code inside the proxy: bat sweet spot to the ball at `Contact`, hands to the ball at `Take`, feet to the sim's planted positions, each bounded by `MaxReachCm` so a miss still looks like a miss. The sim, not the animation, decides contact; animation only makes the bat look like it met the ball.

Blending uses anim-graph layered blends (Layered Blend per Bone) instead of a hand-written `FPoseStack` with per-limb masks.

**One source for the bat.** `UShotDefinition` (Section 3) holds each shot's clip, and `FShotProfile` (bat plane, reach box, `Lead`, sweet-spot path) is derived from that clip at import. A data test checks they agree within a tolerance. The same goes for the bowler's run-up and release. Sim facts the skeleton must obey: front-foot landing, the striker's back foot, the grounded bat or foot behind the crease, the fielder's hand at the take, and the release point.

**Authoring.** The project's video-fit pipeline (Apple Vision, two views, fitted skeleton; docs/POSES.md) is its best source of cricket motion. Add an exporter that writes the fitted skeleton as a 30 to 60 fps `UAnimSequence` on `SK_BatterRig` with sync markers at the fitted moments; `IK_BatterRig` and an IK Retargeter carry it to Rocketbox and MetaHuman. New shots, actions and takes are then "fit video, export clip, set markers". The Python import of the existing literal `Drive` table stays as a one-off migration. Fielding and bowling clips are grouped the same way (`UBowlingActionLibrary`, `UFieldingActionLibrary`).

**Motion sources and licences.** Own-recorded two-phone video (side-on and front-on) for cricket actions. Epic's Game Animation Sample for fielder and runner locomotion (UE EULA; keep in the private repo). Mixamo only as placeholders. CMU only after checking its terms. Every clip gets a row in docs/ASSETS.md (source, licence, retargeted to what). No real player's name in anything that ships.

**Selection.** `FPoseSelector` (pure C++, no UObject) picks the clip from sim inputs: the `EShotType` and footwork chosen by the batting model, reach from `CricketPoses::ReachFor`. Blend times live in the shot definition.

**Root motion versus code-driven.** The sim owns positions of runners, fielders and bowler (`FRunnerPair`, `FFieldingSide`), and the actor follows the sim. Footwork inside the crease is a pose offset, not root motion. This keeps replays exact and the sim testable without animation.

**Pose from sim time.** Every animated actor exposes `FCricketerPose EvaluateAt(const FSimSnapshot&, float SimTime)`. Pose depends only on (snapshot, t): no frame-to-frame state in the anim proxy. The proxy receives a copied `FSimSnapshot` in `PreUpdate`; worker-thread evaluation never reads the live sim. Stride phase comes from distance travelled, not an accumulated `JogTime`. Live play and replays then call the same function and get the same pose, which is what makes replays cheap. Any remaining smoothing is presentation-only, and replays pre-roll from the start of the ball as a safety net.

**Cameras.** `ACricketCameraRig : AActor` owns a pool of `UCameraComponent`s, one per shot type, and blends between them with `APlayerController::SetViewTargetWithBlend` or an internal spring. The behind-the-batter view is the default batting view in every venue; it is the game's identity and the view players read the delivery from. Other shots are used only after contact. (The original plan made `BowlerEnd` the default on a full ground; that is open question 9.) Shots:

| Shot | Use |
|---|---|
| `BatterEnd` | Default gameplay view behind the batter, in the box and on any ground, and when the player bowls |
| `BowlerEnd` | Broadcast option behind the bowler, raised, long lens (about 8 to 15° FOV) (full ground) |
| `FollowBall` | Spring-arm that tracks the ball after a hit, with look-ahead from predicted flight |
| `FielderCam` | Over the shoulder of the fielder chasing or catching |
| `Wide` | High boundary-side view for long hits and run outs |
| `SquareLeg`, `StumpCam` | Run outs, stumpings, LBW review |

**Camera director.** `UCricketCameraDirector : UWorldSubsystem` (named to avoid the GameplayCameras plugin's `UCameraDirector`; that plugin is deliberately not used) listens to sim events and picks a shot through a small priority table in plain C++ first, data later. The first director has three shots: batter view, `FollowBall` after a hit, and `Wide` for sixes and run outs. More shots (`FielderCam`, `SquareLeg`, `StumpCam`) come with the full ground. Rules:
- Minimum hold time (0.6 s) to avoid flicker, and a "player control" lock so the batting view never cuts before the swing resolves.
- No spoilers: in live play the director chooses shots only from facts that have already happened plus who is chasing. Predicted flight may be used for framing only. Replays may use the future.
- Keep cuts on one side of the pitch (180° rule) except the reverse-angle replay.
- Box cricket uses the smallest table (no boundary, nets instead).

**Replays.** One mechanism. `FDeliveryRecord` (CricketCore) holds the ball seed, stream ids, `FDeliveryPlan`, tuning and animation hashes, and inputs by step index (shot intent, run calls, send-backs, release error). When a replay starts, `AReplayDirector` re-simulates the ball from its record into a temporary `TArray<FSimSnapshot>` at the full 240 Hz, with bounce and contact as exact keyframes. A ball lasts under 20 s and re-simulates far faster than real time, so there is no standing ring buffer (the snapshot ring of 30 s at 240 Hz, and the other two sizes, are dropped; see "Settled overlaps"). `AReplayDirector` hides the HUD, takes control of the live actors, poses them through `EvaluateAt` (pre-rolling from the start of the ball), and drives its own camera list. If the tuning hash differs, the ball is marked "replay unavailable"; if the animation hash differs, the replay warns that clips have changed. Features:

- **Replay last ball** on demand (S2), and slow motion as a replay time scale (0.1 to 1.0), not `t.Dilation`, so the live sim is never slowed. In replays: motion blur off, anim update-rate optimisation off, LOD0 on featured actors.
- **Highlight reel**: `UHighlightPicker` scores each ball's record (wicket, six, four, close run out, maiden end) and keeps the top N per innings; the reel re-simulates them, so it costs storage only for records.
- **Third-umpire views** (full ground, S6): frame step, freeze at `StumpsBroken`, `StumpCam` and `SquareLeg`, with the crease line overlay. The overlay draws the sim's fact (`GroundedPastCreaseAt`, the striker's back-foot X, the bails-off step), with the rendered bat or foot drawn beside it; if they disagree the sim wins on screen, and the pose audit checks they are within 1 cm at the decision frame. LBW ball tracking reuses `FBallPredictor` and is deferred with DRS.

**Umpires.** Real cricket needs umpires, and the plan had none. On the full ground: 2 on-field umpire characters (Rocketbox, low LOD) with a small signal library (out, four, six, wide, no-ball, bye, leg-bye, free hit, dead ball) driven by `FBallOutcome` events, plus a third-umpire screen for referrals. That makes 15 skinned characters in the perf budget. In the box, a signal-only umpire for wides and no-balls is a "could".

**Juice and audio.** Impact feel has an owner and is part of S1, not polish at the end:
- Timing-graded bat sounds (distinct cracks for Perfect, Good, Edge).
- A short impact pause or camera kick on a perfect hit (a few frames of presentation time only; the sim is never paused).
- Net ripple and a rattle sound on 4s and 6s; a ball trail on lofted shots.
- `UEventBanner` (FOUR, SIX, OUT, FREE HIT) and the timing bar.
- Crowd and neighbourhood kids reacting; optional street-slang commentary lines (English or Hinglish) through `FCommentaryGenerator` as a tone option.
- A perfect bowling release confirmed by a visible cue.
`UGullSounds` grows from an event-to-sound map into a small table keyed by event and timing grade.

#### Changes to existing code

- `CricketPoses.cpp` literal tables move to assets through a one-off import script; the functions remain as thin samplers so the playtester's joint checks keep working.
- `FCricketerAnimProxy` becomes stateless: the per-frame limits (`GripTurn`, elbow-way hysteresis, `Time`/`JogTime` accumulation) are derived from the pose at t and a fixed small lookback, or from sim time. A test checks the pose live equals the pose in replay (bone-transform hash at fixed sim times, live vs re-simulated). The proxy gains bat and hand IK targets.
- `UMetaHumanBatter` stops posing `UPoseableMeshComponent`s bone by bone on the game thread. The MetaHuman body gets its own anim instance (runtime retarget or Copy Pose node on the worker thread), with the face and outfit as Leader Pose followers, so the 10% outfit grow hack goes. `UBatterRig` becomes debug or editor only unless its extra bones drive visible deformation. Gameplay LODs: striker body LOD1 (LOD0 only in replays), head LOD3 or lower under the helmet with the face rig off; everyone else Rocketbox or body LOD2 to LOD3.
- `ABatterPawn` loses its camera; the camera rig and director take over, with `gull.View` kept as a director override.
- `BoxCricketGameMode::TickLiveBall` writes inputs and seeds to the recorder (S0a).

#### Risks

- Pose assets can drift from the playtester's joint limits. Mitigation: the playtester runs every clip through `CheckJoints` offline, also from the batter camera where poses are mostly seen (see C).
- MetaHuman cost on the Air: only the striker is a MetaHuman (cut list 10).
- Cuts during the player's input window feel unfair; director rules lock the camera until input is resolved.
- Re-simulation replays break if tuning or clips change between record and replay; the record stores both hashes, and the replay is refused or warned. Saves are never affected.

### B. UI, data and save

#### Exists today

- `UScoreboardWidget` (Source/GullCricket/Game/ScoreboardWidget.h, .cpp): one UMG widget built in C++ (`RebuildWidget`) that draws score, overs, chase, this over, batter line, free hit, messages, help text, the release bar and a text menu. It polls `ABoxCricketGameState`, and exposes `GetScoreText` and `GetMessageText` for the playtester.
- Menus, toss and match flow live in `ABoxCricketGameMode` (BoxCricketGameMode.h: `OpenMenu`, `ChooseMenuItem`, `StartToss`, `CallToss`, `StartMatch`) with `EGullMenu` and `EMatchPhase` in BoxCricketGameState.h.
- Data: `FHouseRules` and `UHouseRulesAsset : UPrimaryDataAsset` (Rules/HouseRules.h) with `Content/Data/DA_HouseRules_Default`. Tuning structs (`FBattingTuning`, `FBowlingTuning`, `FFieldingTuning`, `FRunningTuning`, `FComputerBattingTuning`) are `UPROPERTY`s on the game mode.
- Save: menu choices go to `GGameUserSettingsIni` through `GConfig` (`LoadSettings`, `SaveSettings`). No `USaveGame`, no match resume, no stats.
- `UGullSounds` (GullSounds.h) is a plain event-to-sound map.
- One module, `GullCricket` (GullCricket.Build.cs), depending on Core, CoreUObject, Engine, InputCore, EnhancedInput, UMG, AnimationCore, Slate, SlateCore. Rules, Flight, Game and Tests are folders, not modules.

#### Proposed design

**HUD and scorecard.** Split the one widget into a small set of C++ widgets, built in C++ as today (Widget Blueprints only where layout really needs them, since they are the hardest assets for a Claude-driven workflow to change and review):

- `UCricketHUD` (root), `UScoreBug` (top bar: score, overs, run rate, target, required rate), a large, always-visible chase line ("need 14 off 6"), `UThisOverStrip`, `UBatterBowlerPanel`, `UInputPrompt` (release bar, shot hint, timing bar), `UEventBanner` (FOUR, SIX, OUT, FREE HIT), the outcome reason line and the "getting set" meter. Banners, timing feedback and the chase line are in the first HUD pass (S1), not polish.
- `UScorecardScreen`: full batting and bowling cards, fall of wickets, extras, partnership. Reads `FScorecard`, `FBatterFigures`, `FBowlerFigures` directly.
- A `UCricketHUDViewModel : UObject` with getters, a dirty flag and a "changed" delegate, built from `FScorecard` and bus events. Widgets reformat text only when it changes.
- Keep `GetScoreText` style accessors on the view model so the playtester reads exactly what is shown.

**Menus.** A `UMatchFlowSubsystem : UGameInstanceSubsystem` owns menu state, replacing `EGullMenu` handling in the game mode, so the game mode only runs the match. Screens: `UMainMenuScreen` (modes: Quick Match, Nets/Practice, Scenarios, Super Over, Local 2-Player if approved), `UMatchSetupScreen` (format, venue, overs, named house-rule presets, batting and bowling difficulty), `UTeamSelectScreen` (team, batting order, kit), `UTossScreen`, `UPauseScreen`, `UResultScreen` (top moments and personal bests). First launch goes to the guided nets tutorial (see "Game design: core loop and modes"). Built as C++ widgets first; CommonUI (gamepad navigation and back stacks) and the MVVM plugin are a decision for S4, not the design (cut list 9).

**Commentary text.** `FCommentaryGenerator` in CricketCore, pure C++, turns `(FBallOutcome, FDeliveryEvent list, FScorecard before and after)` into one line, using phrase tables in a CSV-backed `UDataTable` (`FCommentaryLine { ETrigger; Conditions; FText Template; Weight; }`) with `FText::Format` arguments ({Batter}, {Bowler}, {Runs}, {Shot}). Picking uses the ball's own stream, so commentary is deterministic and testable. Phrase sets include an optional street-slang tone. It feeds a ball-by-ball log panel and later audio callouts.

**Data-driven config.** Text first. Formats, tuning tables (shots, bowler types, field placements, difficulty), commentary and law cases are C++ defaults plus CSV or JSON (CSV-backed DataTables where the editor needs them), so Claude can edit and diff them without the editor open. `.uasset` data assets only where editor UI is really needed (venues, player bodies, teams):

| Asset | Contents |
|---|---|
| `UTeamAsset` | name, short name, kit colours, logo, squad (`TArray<TSoftObjectPtr<UPlayerAsset>>`) |
| `UPlayerAsset` | name, handedness, role, `FBatterSkill`, `FBowlerSkill`, `FFielderSkill`, the 3 to 4 card traits, body and MetaHuman reference (soft), bowling action clip |
| `UVenueAsset` | map (soft), `EGroundKind` (Box, Oval), `FVenueGeometry` settings, surfaces, camera director table |
| `UMatchFormatAsset` | editor wrapper over `FPlayingConditions` for custom formats; presets come from C++ factories |
| `UFieldPlacement` | named field (attacking, defensive, death, box default) as polar spots, per bowler type and handedness; text-backed |
| `UDifficultyAsset` | cognition, execution and assist multipliers (Section 3) |
| `DT_Commentary`, `DT_ShotTypes` | CSV-backed DataTables for text and shot parameters |

Box cricket then is `FPlayingConditions::Box6()` plus `DA_Venue_GullBox`, and a full ground is `T10()` or `T20()` plus `DA_Venue_Oval`. Tuning structs stay plain `USTRUCT`s so CricketCore can use them without UObjects; assets wrap them.

Asset Manager rules: register primary asset types in `DefaultGame.ini` (`PrimaryAssetTypesToScan`), use `TSoftObjectPtr` for MetaHuman bodies and venue maps, load asynchronously in menus, and add a cook check in the `Cricket.Data.*` tests, so packaged builds do not silently miss assets that work in the editor.

**SaveGame.**

- Settings stay in the ini through `GConfig`. No `UCricketSettingsSave` unless it removes code.
- `UMatchSaveGame` holds the `FMatchLog` (with `MatchSeed`, conditions, setup and asset ids) and nothing derived: no `FScorecard`, no separate seed. Saved as JSON at every dead ball. Resume rebuilds the scorecard by folding logged outcomes and asserts it matches a cached checksum; it never re-resolves or re-simulates, so a tuning change never breaks a save. The `FDeliveryRecord`s inside the log give replays only when the tuning hash matches; otherwise those balls are "not replayable". Writes go to a temporary slot, then swap, keeping the last 2 or 3 saves, so a crash mid-write cannot lose the match (verify `AsyncSaveGameToSlot` atomicity on 5.9).
- Personal records (highest score, fastest 30, best figures) and Street Ladder progress are folded from finished logs, not stored twice; super over innings are excluded. Full career and season saves are cut list 4.
- Every save has a `SchemaVersion` and a `MigrateLog` step; loading a newer version than the build refuses rather than corrupting. Enum numeric values are frozen (Section 1).

**Module boundaries.** Three modules (see "Layers and modules"; open question 2):

| Module | Type | Contains | May depend on |
|---|---|---|---|
| `CricketCore` | Runtime | Rules, log and scorecard, `FDeliverySim`, ball physics, fielding, running, AI brains and readouts, records, commentary generator, pose selector maths | Core, CoreUObject (USTRUCT and UENUM only; no UCLASS) |
| `GullCricket` | Primary game | Folders `Data/`, `Game/`, `Presentation/`, `UI/`: data assets, game mode, actors, input, recorder, playtester, animation, cameras, replays, umpires, sound, HUD, menus | CricketCore, Engine, EnhancedInput, UMG, Slate, AnimationCore, AnimGraphRuntime |
| `CricketTests` | Developer | Automation tests (or Low-Level Tests if they work on Mac), fuzzers, golden logs | CricketCore, GullCricket |

Dependency rules: CricketCore never includes Engine, actors or anything visual, and it is fully testable headless (enforced by its Build.cs having no Engine dependency). Data flows one way: Core produces events and state; the game owns actors and timing; presentation and UI only observe through the three typed delegates on `UMatchEventBus` and never change match state. Commands from UI go through `UMatchFlowSubsystem` or the player controller. Folder discipline keeps Presentation and UI from depending on each other; a folder becomes a module only if build times are measured and hurt, or a dependency violation actually happens.

#### Changes to existing code

- Move Rules/ and Flight/ into `CricketCore` as pure-move commits, proven by an unchanged test count and matching goldens; `CRICKETCORE_API` for Core types. `UHouseRulesAsset` moves to `GullCricket/Data`.
- Decompose the 1,009-line `ABoxCricketGameMode` as named steps, one playtest each: menus and toss to `UMatchFlowSubsystem`; input to `ACricketPlayerController`; ball flow to an `FMatchDriver` that owns `FMatchController` plus `FDeliverySim`. Scoring and phases then live in the driver, and the thin game mode is renamed `ACricketGameMode`.
- Rebuild `UScoreboardWidget` as `UCricketHUD` plus view model; keep the playtester accessors.
- `AGullPlaytester` stays a friend of the game mode for now, but reads through the event bus and view model where possible.

#### Risks

- The `CricketCore` extraction is a mechanical move; do it in pure-move commits after the goldens exist (S0), with all tests and a playtest before and after (R3).
- CommonUI and MVVM add plugin weight and learning cost; the default is plain C++ widgets and a C++ view model (R13).
- Save compatibility: tuning changes only disable replays, never saves; the log schema is versioned with one golden log per version (R4).
- Large squads of MetaHumans are not affordable on an M4 Air; `UPlayerAsset` defaults to Rocketbox bodies and reserves MetaHuman for the striker.

### C. Testing and tooling

#### Exists today

- 20 Automation tests in Source/GullCricket/Tests: `RulesTests.cpp` (NetScoring, Extras, Dismissals, Strike, RunOutEnds, LastBatter, InningsEnd), `FlightTests.cpp` (Aim, Stumps, Shots, Timing, Bowling, PlayerBowling), `MatchTests.cpp` (WholeMatch, Fielding, Running), `OverTests.cpp` (Simulated), `FuzzTests.cpp` (WildMatches with random `FHouseRules`, Playable, GreedyRuns). All run without a world, using `EditorContext | ClientContext | ProductFilter`.
- `AGullPlaytester` (Game/GullPlaytester.h, .cpp): plays the real game through keys in many styles (BatFirst, Chase, Slogger, Masher, Chaos, WildBowler, MenuFiddler, CoverDriver and more) and checks score invariants, strike, screen text, places, joint limits, and per-frame shot quality. `-GullRecord` saves frames for video.
- `Scripts/playtest.sh`: runs headless (`-nullrhi -nosound -benchmark -fps=N`) with fixed seeds and frame rates from 5 to 240, greps `PLAYTEST` lines, fails on problems, ensures or asserts, and stops after 7 minutes. docs/PLAYTEST.md logs results (for example 92 matches and 2,166 balls with one known elbow jump at 240 fps).
- `gull.MetaHumanFps` logs frame rate; no automatic performance budget. No CI configuration in the project.

#### Proposed design

**Developer loop on a Mac.** Live Coding appears to be unavailable on macOS (forum reports; check Editor Preferences > Live Coding on 5.9), so every C++ change means close the editor, build, reopen. That is the biggest iteration cost in the project, and the plan is built around it:
- Tuning values live in cvars or JSON that reload at runtime, so feel tuning needs no C++ build.
- A fast headless Core loop: `UnrealEditor-Cmd ... -nullrhi` filtered to `Cricket.Core.*` (or Low-Level Tests if they work on Mac), runnable in seconds without opening the editor.
- `Scripts/check.sh` (below) is the gate before every commit; a git pre-push hook can call it.

**Unit tests (CricketTests).** Keep the simple automation tests and group them by module: `Cricket.Core.Rules.*`, `Cricket.Core.Sim.*`, `Cricket.Core.AI.*`, `Cricket.Core.Commentary.*`, `Cricket.Data.*` (every data asset loads and cooks, every shot's `FShotProfile` matches its clip, formats pass `MakePlayable`). Rules for a full ground (boundaries, LBW, overthrows, byes and leg byes, dead ball) come from the law table (Section 1), one row per case: `struct FRuleCase { FString Law; TArray<FDeliveryEvent> Facts; FScorecard Before; FBallOutcome Expected; }`. Enum values have a static test.

**Fuzz tests.** Extend `FuzzTests.cpp` style to: random formats and venues (box and oval), random inputs per ball, and invariant checks (runs and balls never decrease, legal balls per over, wickets at most players minus one unless last batter stands, every ball ends dead within a time limit, ball stays inside the venue bounds, fold equals rebuild). Run a short fuzz (200 matches) in `check.sh`, and a long fuzz sized by wall-clock time (for example 30 minutes) in the nightly script. A failing case prints its seed and format so it can be replayed.

**Metrics harness.** `gull.SimMatches` (Section 3) runs in `check.sh` with a small match count and asserts bands per preset; the nightly runs more.

**Record and replay (built first, in S0a).**

- Golden logs: 10 to 20 recorded box matches as JSON under `Tests/Golden/` (outside `Content/`, so they are never cooked or routed through LFS), with the expected final scorecard. A test re-simulates each from its records and compares events and scores first, the exact state hash second. Any change that alters outcomes re-baselines goldens on purpose through a `--rebaseline` script that prints balls and runs changed; the commit message says why.
- Determinism check, in every run: simulate the same record at different `Advance` chunk sizes (1/30, 1/60, 1/240 s) and assert identical events and state. This protects the fixed-step design and needs brains and input inside the step.
- No x86 cross-build check (there is no x86 machine and the target is Apple Silicon only).

**Playtester bot and recordings.**

- Keep `AGullPlaytester` and its styles. Add "Timed" styles at fixed timing errors (0.04, 0.08, 0.12 s) as human proxies for difficulty, and later full-ground styles (Fielder, Captain who changes fields, Reviewer who triggers third-umpire replays). The playtester drives the same `IA_*` input actions as a person.
- Make every playtest run write its match log, so any reported problem can be reproduced with `-GullReplay=<file>` without re-running the bot.
- Pose and animation checks: a `-GullPoseAudit` mode that sweeps every shot clip across reach and angle ranges and runs `CheckJoints`, the bat-to-ball distance check, the live-equals-replay pose hash and the sim-fact check (rendered bat or foot within 1 cm of the sim's crease fact), with no match at all, also from the batter camera. Known debt (KD-1 elbow jump at 240 fps, KD-2 shots borrowing the cover drive, KD-3 keeper covering the pitch) is listed by id, so the playtester's exemptions do not hide new regressions.
- Visual regression with perceptual diffs is cut (cut list 1); the user's clip review and play covers it.

**Performance budget for the fanless M4 Air.** Target 60 fps (16.6 ms), with the frame rate capped at 60 (`t.MaxFPS 60` or a fixed frame rate) so the GPU does not race to 120 Hz on a ProMotion display and throttle; the sim is frame-rate independent, so the cap costs nothing in gameplay. The Air's GPU loses about 20% under sustained load, so the gate is the run after 15 minutes, not the cold run. Budget at 1440x900, Lumen and Nanite off as in Config/DefaultEngine.ini:

| Area | Budget |
|---|---|
| Game thread total | 6 ms |
| Sim (240 Hz steps, about 4 per frame) and predictions | 0.5 ms |
| Anim evaluate, 15 skinned characters (11 fielders, 2 batters, 2 umpires) | 2.0 ms (worker threads) |
| MetaHuman striker, when on | 2.5 ms (worker threads once posing moves to an anim instance; today it is game thread) |
| UI (HUD and scorecard) | 0.5 ms |
| Render thread | 8 ms |
| GPU | 10 ms cold, 13 ms throttled |
| GPU: skinned characters (15) | measured; distant fielders at 15 to 30 Hz anim updates (Animation Budget Allocator or URO beyond about 40 m) |
| GPU: shadows | measured; capsule shadows or a short CSM distance for distant fielders |
| Memory | under 4 GB resident |

Safety valve: dynamic resolution or TSR with a screen-percentage floor (for example 70%), rather than cutting characters. GPU skin cache only if it measures better on Metal. Crowds, if any, are impostor cards or instanced meshes, never MetaHuman Crowds.

Measurement is a ritual at each slice end, not a gate on every commit: a packaged Development or Test build (not the editor), a scripted 2-over match with a fixed camera, `-csvprofile` 3 times, median and p95 recorded per slice in `docs/PERF.md`, and a 15-minute soak at slice ends. Each perf sample logs the macOS thermal state (`NSProcessInfo.thermalState`), so throttled samples are labelled. A slice fails only on a sustained regression (for example a median worse by more than 10% over 3 runs). For detail: Unreal Insights traces (`-trace=cpu,frame,gpu`) with `TRACE_CPUPROFILER_EVENT_SCOPE` on `FDeliverySim::Advance`, `AimAt`, fielding forecasts, the anim proxy and the HUD; `stat anim` and draw calls; Xcode Instruments or a Metal frame capture for the GPU.

**Local gate instead of CI.** GitHub-hosted macOS runners (3 CPUs, 7 GB RAM, 14 GB SSD) cannot hold UE, and a self-hosted runner on the same fanless Air the user works on adds only a dashboard. So:
- `Scripts/check.sh`: build `GullCricketEditor`, run `-ExecCmds="Automation RunTests Cricket; Quit" -nullrhi -unattended` with `-ReportExportPath`, the 200-match fuzz, goldens and the chunk-size check, the metrics bands (from S1), then `Scripts/playtest.sh --quick` (3 styles, 1 match each). It prints one PASS or FAIL line. Claude runs it before every approval request and pastes the line into the commit message.
- `Scripts/nightly.sh` (optional): run from launchd only when on AC power and idle (for example 02:00): full `playtest.sh`, long fuzz by wall-clock time, pose audit. Results go to `Saved/Nightly/<date>/` and a one-line summary.
- GitHub Actions with a self-hosted runner only if a second always-on Mac appears; the workflow then just calls `check.sh`.

#### Changes to existing code

- Tests move to a `CricketTests` module and gain module-based names; existing names keep working via a prefix alias during transition.
- `Scripts/playtest.sh` gains `--quick`, `--perf` and `--replay <file>` options and a one-line summary for `check.sh`.
- New `Scripts/check.sh`, `Scripts/nightly.sh` and a `--rebaseline` goldens script.
- `FDeliverySim` gains a recorder hook (inputs by step index and seeds) and a `GetSnapshot()` call; no behaviour change beyond moving brains into the step.
- Add Insights trace scopes to the sim, predictions, `FCricketerAnimProxy::Evaluate`, `UMetaHumanBatter::Pose`, and the HUD.

#### Risks

- Golden logs make every tuning change a test change; keep goldens few (10 to 20 matches) and update them through the rebaseline script, and freeze them only after slice A.
- Headless runs use `-nullrhi`, so they miss render and GPU cost; perf runs with the GPU in a packaged build on the Air.
- One machine for development and tests (R12); everything stays runnable by hand.
- Thermal throttling makes perf numbers noisy (R10); compare medians over several runs, label throttled samples, and alert only on sustained regressions.


