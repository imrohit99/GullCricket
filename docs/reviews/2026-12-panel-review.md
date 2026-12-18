# Six developers say: build the game, not the engine

All six reviewers think the core of the GullCricket architecture plan is right, and all six think the roadmap is wrong for one person. The core they like is a cricket simulation that runs on its own clock, separate from Unreal's world, with a ball-by-ball match log as the single record of what happened. The plan spends roughly four phases on engine work (seven code modules, a full Laws-of-Cricket pass, a ball-physics rewrite) before anything a player would feel. Meanwhile no person has played the current box cricket game yet. Across the six notes the edits that recur most are these. Shrink the first phase to one clean "core" module. Fix a hidden timing bug that makes results depend on frame rate. Clean up about a dozen conflicting type names. Save only the match log, and do it early. Replace the planned build-server setup with one local check script. Cut the roadmap into slices that each end in something you can play. The biggest open question is identity. The game designer wants box/gully cricket to stay the main game, with batting feel built first. The producer wants a playable path towards a T20 match on an oval. The plan as written assumes the full ground is the main target. That choice, and a few others listed at the end, belong to you as the owner. Once they are made, most of the panel's edits fall into place.

A note on sources. Each section below is drawn from one reviewer's written notes. Each was written from a specialist's point of view, as an independent input. The reviewers worked from a partial upload: mostly header files, few `.cpp` files and no tests. The engineer counted about 5,900 lines against the plan's "about 11,000", so some claims about current behaviour rest on headers and docs. Claims about the plan itself refer to section headings in `docs/ARCHITECTURE.md`.

## The panel at a glance

| Panelist | One-line verdict | Their single most important ask |
|---|---|---|
| Senior gameplay/engine programmer | Right shape, over-built infrastructure, one real timing bug | Three modules, not seven; move AI decisions inside the fixed sim step |
| Sports game designer | Sound software, poor game plan | Play it and tune it first, then make box batting feel great |
| Physics programmer | Good approach, a few formulas and numbers are wrong | Fix the swing direction, ball-bounce and drag numbers; solve bat contact exactly |
| AI programmer | Sound and solo-sized; the risks are in the details | AI sees noisy "perception", never the true future; one value-of-a-wicket knob |
| Technical animator | Sim-owns-timing is right; hand-coded poses won't scale | Make replays look exactly like live play; switch to timed animation clips |
| Indie producer/QA | Engine plan, not a game plan | Re-cut into playable slices with a definition of done; saves early |

## Six reviewers, six lenses

### Senior gameplay and engine programmer: "the same shape I would choose"

The engineer's verdict is that the core idea is right. They mean a world-free, fixed-step, seeded simulation, plus a pure rules resolver, plus an append-only log, with Unreal actors used only to display things. But **the plan is over-scoped in its infrastructure**. It asks for seven modules in Phase 0, about 20 data asset types, an event bus, a "snapshot ring" plus re-simulation, and CommonUI with MVVM. It is also inconsistent in about a dozen type names.

Reading the code turned up **a real determinism bug**. "Determinism" means the same inputs always give the same result. The game mode asks the computer batter whether to swing or run **once per rendered frame**, before the simulation advances. At 30 fps the AI can swing up to about 33 ms late, against a 40 ms "perfect" timing window. So the same seeded ball can play out differently at different frame rates. The plan's own test ("run at 30 and 144 fps to prove frame rate does not matter") would fail today. The fix is small: run AI decisions inside the fixed simulation step, and queue human input for the next step.

On modules, the engineer would make **exactly one hard boundary**. That is `CricketCore`, which has no Unreal Engine dependency, plus the existing game module and a tests module. Each extra module adds build files and linking work, and new ways to get circular-dependency errors. Unreal's build tool cannot enforce the plan's subtler rules anyway. Folders inside one module give most of the readability benefit.

They also flag a missing item: **Live Coding appears unavailable on Mac**, based on forum reports from UE 5.0 to 5.2 with no Epic reply ([UE forum](https://forums.unrealengine.com/t/in-mac-where-is-the-livecoding-settings-the-settings-are-missing-the-livecoding-console-does-not-appear/586868)). That would mean every C++ change is "close editor, build, reopen". That loop, not the module graph, is the biggest iteration cost, and the plan never mentions it. This is unconfirmed for 5.9 and worth checking in Editor Preferences.

Other asks:

- Save files hold only the match log.
- Replays re-simulate from the stored record, and the snapshot ring goes.
- The event bus becomes three typed signals.
- Presets such as T20 or box become C++ functions, so tests need no editor assets.
- The 1,009-line game mode gets a named plan for splitting it up.

Expect float results to match only "same build, same machine". That is fine for single-player, but tests should compare events and scores first ([Gaffer On Games](https://gafferongames.com/post/floating_point_determinism)). **No GAS, StateTree, Mass, Mover or Lyra message router.**

### Sports game designer: "a sound piece of software architecture, and a poor game plan"

The designer's view is the bluntest. The plan turns "a small, distinctive game that no human has yet played into a general cricket simulator". The first change a player would notice comes in Phase 3. The project's own `PLAYTEST.md` says no person has played the game, that fours come at fewer than 2 per 100 balls, and that the computer won 52 of 69 bot matches. `BASELINE.md` says tuning was the approved next step.

Their reorder starts with a new **Phase "-1: Play it"**. You play ten real matches on keyboard and pad, record how they feel, and tune. Next comes **"Box batting feel"**. That means 4 to 5 shots the game picks automatically from your aim and the ball's length, early/late timing feedback on screen, a one-line "why" after a dismissal, impact sounds and "juice", and a visible "getting set" meter. The full module split waits until a full ground is actually approved.

This follows what reviewers of commercial cricket games keep saying. Batting feel is both the main draw and the main source of frustration ([GamingBolt on Cricket 24](https://gamingbolt.com/cricket-24-review-ashes-to-ashes)). Randomness is tolerated when it is explained ([Operation Sports](https://www.operationsports.com/mlb-the-show-26-will-likely-not-eliminate-perfect-perfect-outs-and-here-is-why-that-is-ok/)).

The designer wants **box/gully cricket to stay the main identity**. The nets turn every shot into a visible target puzzle. House rules are cheap content. Full-ground 11-a-side simulation is the most crowded, most expensive corner of the genre. Even the big studio's 2025-26 release still draws fielding complaints ([Stevivor, Cricket 26](https://stevivor.com/reviews/cricket-26-review/)).

Their answers to the plan's open questions:

- **Main target:** box/gully is the main game.
- **Umpire mistakes and DRS:** no.
- **Format:** no ODI. If a full ground ever comes, use T10 or 6 overs.
- **Multiplayer:** local two-player on one Mac is worth doing; online is not.

They also want:

- **Simple controls as the polished default.** Cut the plan's "Pro" scheme (J/K/L/I shot buttons, Shift+W advance, an analogue aggression axis) from the first version.
- **Difficulty that changes only assists and timing windows**, never hidden player stats.
- **The behind-the-batter camera as the default view everywhere.**
- **No two-press no-ball bowling mechanic** in box cricket.
- **New modes:** nets/practice as the tutorial, last-over scenarios, and a "street ladder" instead of seasons.
- **A new "core loop and session" section** in the plan.

### Physics programmer: "the plan is in good shape," but some numbers are wrong

The physics reviewer would make the same main choice the plan makes: a custom fixed-step ball sim, with AI prediction using the same step function. Their problems are specific.

The planned **swing force formula points the wrong way**. As written (`SeamAxis × v`), an upright seam gives a mostly vertical force, which is lift, not swing. The **leather-on-turf bounce value of 0.56 is really a value for a ball on concrete or steel**. Lab pitches give about 0.3 to 0.45 ([Howard 2012, Cambridge](https://www-geo.eng.cam.ac.uk/sites/default/files/howard.pdf); [Cross, Physics of Cricket](https://www.physics.sydney.edu.au/%7Ecross/cricket.html)).

The drag figure in the plan's comments ("Cd about 0.6") would give the box tennis ball about 50% more drag than today. That would break the plan's own "box plays the same" check unless the tennis preset reproduces today's value exactly.

Real swing is small. In ball-tracking data, **44 to 53% of deliveries barely swing at all** ([Grimshaw et al. 2024](https://www.cambridge.org/core/services/aop-cambridge-core/content/view/389B2E66A420FF51FAB3EC2186AFE0AE/S2633425924000047a.pdf/review_and_reassessment_of_the_aerodynamics_of_cricket_ball_swing.pdf)), so a game where every ball hoops will feel wrong.

Two design rules matter more than the formulas.

1. **Draw all of a delivery's randomness at release.** That covers swing amount, seam movement and uneven bounce, all stored in the ball state, so the step function itself takes no random numbers. Then the AI's prediction exactly equals what happens.
2. **Solve bat contact time exactly within a step.** Today the bat is judged on the first step past the arrival time. That can be up to 4.2 ms late, or about 16 cm at 38 m/s, which is huge once edges are decided by centimetres.

Two further points:

- **The rope logic contradicts the Laws.** A ball in the air over the rope is still live. A boundary needs ground contact beyond it. The 2026 Laws also changed airborne catches beyond the rope ([ESPN](https://www.espn.co.uk/cricket/story/_/id/45506991/mcc-changes-rule-make-boundary-catching-bunny-hops-illegal)).
- **Keep 240 Hz.** It is the tuning basis, and it is cheap.

For a solo developer they would cut the free 3D seam axis, humidity, altitude and in-flight spin decay. Keep the analytic contact model, add a small physical bounce model with friction, and protect it all with property tests. Examples: energy never rises, a mirrored left-hander gives a mirrored path, and prediction equals live play.

### AI programmer: "sound and suits one person," with four worries

The AI reviewer backs plain C++ scored decisions over behaviour trees or StateTree. Cricket decisions are few and triggered by events: one shot per ball, a run call at each crease, captain choices per over. StateTree also pulls in Unreal Engine dependencies the core is meant to avoid ([Epic: State Tree](https://dev.epicgames.com/documentation/unreal-engine/overview-of-state-tree-in-unreal-engine)).

Their four worries:

1. **The AI can read the sim's true future.** The run-decision interface is handed the whole simulation, including the exact throw-in time. So it never makes a believable misjudgement, and run-outs come only from injected dice. It should get a noisy "perception" struct instead.
2. **The batter's shot score has a maths flaw.** Multiplying every shot by the same risk factor cannot change which shot wins. Score each shot instead as expected runs minus "the value of a wicket" times the chance of getting out. That one knob produces powerplay, middle-overs and death-overs behaviour, and the same knob drives running.
3. **Every system draws from one shared random stream.** So any AI tweak reshuffles physics and catch results and breaks the saved test replays.
4. **No numeric targets for "believable" until Phase 5.**

On fielding, the reviewer would make three changes:

- Use one motion model for both "how long to reach the ball" and actual movement, with a test holding them together. This prevents the classic "fielder jogs past the ball" bug.
- Pick the intercept point that gets the ball back to the danger end fastest.
- Keep catches as skill-weighted chance, but make hard catches look hard.

The current box tallies are about 44% bowled, 24% caught and 27% run out. Real T20 is roughly 63% caught and 8% run out, from an approximate, AI-generated analysis of IPL data ([CricMind](https://www.cricmind.ai/news/ipl-record-how-batters-get-out-dismissal-anatomy-2008-2025)). So a **stats harness with target bands should start in Phase 1**, not Phase 5.

Difficulty should act on AI thinking first, AI execution second and player assists third, with **no outcome rubber-banding**. This follows racing-game practice ([Melder, Game AI Pro](http://www.gameaipro.com/GameAIPro/GameAIPro_Chapter42_A_Rubber-Banding_System_for_Gameplay_and_Race_Management.pdf)). Even Big Ant had to patch AI run calls and keeper decisions after launch ([Big Ant patch notes](https://board.bigant.com/t/20-november-2023-extended-patch-notes/933)). So spend effort on those core decisions, not on breadth.

### Technical animator: "sim owns timing — keep it; hand-keyed poses — replace them"

The animator agrees the simulation should own positions and timing. But they think hand-written C++ pose tables, which worked for one carefully fitted cover drive, **will not scale**. The plan implies roughly 10 shots times front and back foot, plus bowling actions, dives, throws, keeper takes and umpire signals.

Their hybrid has three layers:

1. Real animation clips, played at a time the sim chooses, with markers such as "front foot down" and "contact" stretched to land on the sim's event times.
2. The existing C++ pose code, kept as an adjustment layer on top.
3. IK (automatic limb placement) last, to put the bat on the ball and the feet on the sim's foot plants.

The source for those clips should be the project's own video-fitting pipeline, exported as clips, since **no free cricket motion capture exists**. Epic's Game Animation Sample can supply fielder running, used inside Unreal under the EULA ([Unreal blog](https://www.unrealengine.com/en-US/blog/game-animation-sample)). Mixamo can supply placeholders.

Their sharpest catch is that **replays won't match live play** today. The animation code carries state from frame to frame: grip-turn limits, elbow hysteresis, a jog timer. So scrubbing, slow motion or a frame-step third-umpire view gives slightly different poses, most visibly at the elbows that already jump. Poses must depend only on the sim snapshot and the time. The snapshot must therefore carry each player's action and its key event times, not just positions.

Several more items are graded "must":

- **The third-umpire overlay must draw the sim's crease fact**, not the rendered bat.
- **The sim's bat shape and the animation's bat shape need one source.**
- **The plan's `UCameraDirector` clashes with an existing engine class** of that name ([Epic API](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/GameplayCameras/UCameraDirector?lang=en-US)).
- **The three conflicting replay-buffer specs need reconciling.**

On the M4 Air, use **MetaHuman for the striker only**. Fielders and the two umpires the plan forgot (15 characters in all) should be Rocketbox or low-detail bodies. Mac MetaHumans are limited to cards-only hair and no ray tracing ([Epic MetaHuman LOD specs](https://dev.epicgames.com/documentation/en-us/metahuman/platform-support-and-lod-specifications-for-metahumans)).

The M4 Air's GPU loses about 20% under sustained load ([Notebookcheck](https://notebookcheck.net/The-passively-cooled-M4-SoC-makes-the-competition-look-old-Apple-MacBook-Air-13-M4-base-model-review.1002534.0.html)). So budget the GPU at about 10 ms cold, and make the 15-minute warm run the real test.

### Indie producer and QA: "an engine plan, not a game plan"

The producer's core point is about shape. The phases are cut by layer: rules, then physics, then batting, then fielding. Layer phases leave long stretches where the game is "in pieces". The first new playable thing is a greybox oval in Phase 2. An 11-a-side T20 arrives in Phase 4. Saves come last, in Phase 7, even though the plan itself says save versioning must exist "before any save feature ships".

They propose **six playable slices**:

- **S0 Foundation:** box plays as today, plus save and resume, plus a scorecard built from the log.
- **S1 Oval slice:** a 5-over T20 on a greybox oval, 11 static fielders, 4s and 6s.
- **S2 Real T20 rules.**
- **S3 Batting and bowling depth.**
- **S4 Fielding and running.**
- **S5 Opponent AI and menus.**
- **Later or cut:** cameras, replays, third umpire, career stats, ODI.

That comes to about 110 to 165 PR-sized steps, or roughly 4 to 12 months at hobby pace. This is their estimate. They note that your review and playtest time, not Claude's coding speed, sets the pace.

Every slice gets a written **definition of done**:

- tests pass;
- a quick playtest is clean;
- a 200-match fuzz run is clean;
- the saved test replays match;
- a performance number is recorded;
- old saves still load;
- you have reviewed a clip.

They want **box tuning finished or explicitly parked before Phase 0** freezes today's behaviour into saved test replays.

On rules, the plan was written before the **MCC 2026 Laws edition (in force 1 October 2026)** ([MCC](https://www.lords.org/getmedia/72990a68-98cd-4c6e-89ac-a2dce54533ad/Ten-major-changes-to-Laws-for-2026-edition_5.pdf)). It also misses a 2022 law: after a catch, **the new batter takes strike** ([MCC 2022 changes](https://www.kentcricket.co.uk/wp-content/uploads/MCC-Law-Changes-October-2022.pdf)). It never says which wins when a free hit is called wide. ICC clause 21.19.2 says free-hit protection wins, so a stumping is not out ([ICC Clause 21](https://icc-cricket.com/news/mens-t20i-match-clause-21-no-ball)).

On tooling, **GitHub's hosted Mac runners (3 CPUs, 7 GB RAM, 14 GB disk) cannot host Unreal** ([GitHub Docs](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)). A self-hosted runner on the same fanless Air adds little. One local `check.sh` script should be the gate before each approval, with an optional overnight script when on power. Add a risk register, a decision log and a step template.

## Where the panel agrees

Agreement is unusually strong on the foundations. **All six keep the world-free, fixed-step simulation and the match log as the single record.** Nobody wants Chaos physics, GAS, Mass, StateTree for match flow, Motion Matching for timed actions, or online play.

**Four reviewers flag the plan's internal contradictions**: the engineer, physics programmer, animator and producer. These include:

- two different `FContactResult` structs;
- two `FBowlerSkill`s;
- `UCricketFormatAsset` versus `UMatchFormatAsset`;
- leftover `FMatchState` and "follow-on" in later sections;
- three replay-buffer sizes.

They want them settled in a glossary before Claude implements both names in different phases.

**Three reviewers converge on how randomness and timing work**: the engineer, AI programmer and physics programmer. They want separate random streams per system, derived from one match seed. All decisions should happen at defined points inside the fixed step, never per rendered frame. All of a delivery's random draws should happen at release. Together these make "same seed, same inputs, same match" actually true. That promise underpins saved test replays, replays and any third-umpire view.

**The engineer, designer and producer all shrink Phase 0.** The engineer and producer both land on one core module now, with other modules later "only if a measured problem appears". **The engineer and producer agree on saves.** Store only the log, rebuild the scorecard from recorded outcomes (never by re-simulating), version the format early, and treat "replay unavailable after a tuning change" as normal. **The same two agree on tooling.** Use a local check script, not a self-hosted CI Mac. Cut the x86 cross-build and visual regression. Prefer text data (CSV, JSON or C++ presets) that Claude can edit and diff without the editor open.

**On scope, the designer, AI programmer and producer independently cut the same things**:

- **Bowling:** delivery variations down to 4 or 5 per bowler type.
- **AI captain:** no multi-day declarations.
- **Physics:** no reverse swing or ball wear for now.
- **Formats and broadcast:** no ODI tuning, and DRS deferred or cut.
- **Progression:** career seasons deferred.

The **designer, AI programmer and producer all want numbers and a person in the loop earlier**: boundary rates, dismissal mix and win rates measured from the start, and confirmed by your own play, not only by the bot. **The animator and producer agree MetaHuman should be for the striker only.**

## Where the panel splits

The disagreements are mostly about what the game is and what comes first. A few are technical and smaller.

| Question | Position A | Position B | What it hinges on |
|---|---|---|---|
| Main identity | **Designer:** box/gully is the game; full ground is a later, optional venue | **Producer** (and the plan): build towards a T20 on an oval; the AI and physics reviewers write for the full ground too | Your answer to open question 1 |
| What comes first | **Designer:** play and tune, then box batting feel; engine work only when a feature needs it | **Producer:** S0 foundation (core module, log, saves) then an oval slice. **Engineer:** first a record-and-replay harness, then extract the core | Whether you value feel now or a cleaner base for growth |
| Module count | **Plan:** seven modules in one change | **Engineer:** three (core, game, tests). **Producer:** extract only the core. **Designer:** defer the split | Little real dispute among the panel; it is panel versus plan |
| Replays | **Engineer:** drop the snapshot ring; always re-simulate from the record | **Animator:** keep a 60 Hz, 30 s ring for scrubbing, plus 240 Hz re-simulation for slow motion | Whether scrubbing needs a stored ring; both agree on re-simulation |
| Third umpire and DRS | **Designer and producer:** no DRS; third umpire later or cut | **Animator:** if a third umpire exists, it must draw the sim's crease fact; add on-field umpires | Scope, not correctness |
| Bowling no-ball | **Designer:** drop the two-press foot-plant mechanic for box | **Animator and producer:** keep foot-plant no-balls (timed run-up, S3) | Box-only versus full-ground game |
| Default camera | **Designer:** behind the batter everywhere | **Animator:** broadcast bowler-end long lens, with poses checked from that view | Identity again |
| How a phase is judged | **Designer:** "you played it and rated it", because a clip cannot show feel | **Producer:** clip reviewed, plus a test, fuzz and performance checklist | Both can be true; add play to the checklist |
| Performance as a gate | **Animator:** the 15-minute warm run is the pass/fail gate | **Producer:** a ritual at slice ends that fails only on sustained regressions | How strict you want to be |
| Animation pipeline | **Animator:** move to timed clips exported from video fitting | **Plan:** keep code-driven poses | How many new shots and actions you want |

The two big splits are related. If box/gully is the identity, the designer's order follows naturally, and much of the physics, rules, umpire and camera work moves into an optional "big ground" phase. If a T20 on an oval is the goal, the producer's slices are the better route. Even then, the designer's "play and tune first" step and their batting-feedback items still fit cheaply at the front.

**A hybrid is available, and I'd recommend it**, because it captures most of both views:

1. Park or finish box tuning with real play.
2. Build the small foundation: core module, timing fix, log and save, saved test replays.
3. Do a box batting-feel slice.
4. Decide about the oval only after that.

The replay split is narrower than it looks. Both reviewers re-simulate. The only question is whether to keep a cheap 60 Hz ring for scrubbing.

## Consolidated edits to the plan

The tables below merge the six reviewers' edit lists and remove duplicates. "Must" means change the plan before approving it. "Should" means change it before the phase it affects. "Could" means nice to have. Where reviewers rated an item differently, the table says so. Several "musts" depend on your identity decision, and are marked "if full ground" or "if box-first".

### Must

| # | Edit | Where in the plan | From |
|---|---|---|---|
| 1 | Answer the open questions and rewrite the Goal to match. Either "best-feeling box/gully game, generalise only as needed" or "a path to T20 on an oval with box as a preset". Record the answers in a new decision log. | Goal; Open questions | Designer, producer |
| 2 | Re-cut the roadmap into playable slices, each ending in something you play. Put "play and tune the box game" first, or explicitly park tuning before saved test replays are recorded. | Phased roadmap | Designer, producer |
| 3 | Shrink Phase 0. Extract one `CricketCore` module (Core and CoreUObject only), keep `GullCricket` with folders, and add a tests module. Further splits happen only on a measured need. Do the extraction as pure moves proven by unchanged tests. | Layers and modules; §5B Module boundaries | Engineer, producer, designer |
| 4 | Fix the timing bug. AI swing and run decisions run inside the fixed step; human input is queued with its step index; there is a defined list of decision points (release, contact, each crease arrival, gather, fumble). | Core principles; §3 AI; §4 Tests | Engineer, AI programmer |
| 5 | Seed rules. One match seed; per-ball seeds derived from it; separate random streams for contact, fielding, throws and each AI. All of a delivery's random draws happen at release or contact, and the step function takes no random stream. | §2 Determinism rules; Principles | Engineer, AI programmer, physics |
| 6 | Build a record-and-replay harness first. Record 10 box matches as saved test replays ("goldens") before any refactor. Every later "box plays the same" check depends on it. | Phase 0 | Engineer, producer |
| 7 | Add a glossary of final names. Settle every duplicate struct and asset name, replace leftover `FMatchState`/`FDeliveryResult`, remove "follow-on", and use one replay-buffer spec. | New section after Settled overlaps; §5B; §5C | Engineer, physics, animator, producer |
| 8 | Saves hold only the log. Resume rebuilds from recorded outcomes and never re-simulates. Re-simulated replays need a matching tuning hash, or show "replay unavailable". Freeze enum values, use a versioned JSON format, and ship save and resume in the first slice, not Phase 7. | §5B SaveGame; §1 Risks | Engineer, producer |
| 9 | Add a definition of done per slice: tests, quick playtest, 200-match fuzz, goldens matching or deliberately re-baselined, a performance line, old saves load, and **you played it** (not only watched a clip). | Phased roadmap | Producer, designer |
| 10 | Add a stats harness with target bands from the first slice: run rate, boundaries per 100 balls, dismissal mix, chase win rate. Box bands are set by design decision. | Phase 1; §5C | AI programmer, designer |
| 11 | AI sees perception, not the sim. Replace the interface that hands brains the whole simulation with noisy readouts. Score shots and runs as expected runs minus the value of a wicket times the chance of getting out. Use one shared run-out estimator. | §3 AI; §4 Running | AI programmer |
| 12 | Use one fielder motion model for both prediction and movement, with a test that arrival matches prediction within ±2 steps. | §4 Who goes where; Steering | AI programmer |
| 13 | Physics corrections. Fix the swing direction formula. Make the tennis preset reproduce today's drag exactly. Use correct leather-on-turf bounce values. Solve bat and pad contact time exactly within a step, with no stepped bat collider. Add property tests (energy, mirror symmetry, prediction equals live). | §2 Ball state, Data, Contact model, Testing | Physics |
| 14 | Replays must equal live. Poses depend only on (snapshot, time), so remove the animation code's frame-to-frame state. The snapshot carries each player's action and event times. Add a test that live and replay poses match. | §4 `FSimSnapshot`; §5A Pose from sim time | Animator |
| 15 | One source for the bat: derive the sim's shot profile from the shot clip, or the reverse, with a data test. Rename `UCameraDirector` to `UCricketCameraDirector`. | §2 Contact model; §5A | Animator |
| 16 | Rules correctness. State the target edition (MCC 2026 Laws plus current ICC T20I conditions). After a catch, the new batter takes strike. Free-hit protection beats wide permissions. Add a table test for each. | Core principles; §1 Events and outcome | Producer |
| 17 | Rope facts follow the Laws. Use "grounded beyond boundary" and "touched rope" instead of "path crossed rope"; the ball stays live in the air (if full ground). | §2 Colliders, Events | Physics, producer |
| 18 | Add a game design section covering the per-ball, per-over and per-match loops, session length and identity pillars. Add a "juice and audio" owner. Make on-screen timing feedback and a "why" line required. Simple controls are the default (if box-first; useful either way). | New section; §3 Shot model; §5A/5B | Designer |
| 19 | Add a single risk register (id, risk, trigger, mitigation, status). | Overview | Producer |

### Should

| # | Edit | Where | From |
|---|---|---|---|
| 1 | Replace the self-hosted CI runner with a local `Scripts/check.sh` gate, plus an optional overnight script on power. Cut the x86 cross-build and visual regression. Keep the chunk-size determinism check. (The producer rated this "must"; the engineer rated it should or could.) | §5C CI | Producer, engineer |
| 2 | Add a "developer loop on a Mac" note: check whether Live Coding works, use runtime-reloadable tuning (console variables or JSON), and a fast core-only test filter. | §5C | Engineer |
| 3 | Make presets C++ functions in the core (`Box6()`, `T20()`). Data assets wrap them only where editor editing helps. Prefer CSV or JSON data over binary `.uasset` files. | §1 Presets; §5B Data | Engineer, producer |
| 4 | Event bus contract: three typed signals. Late listeners rebuild from the scorecard. | Layers; §5B | Engineer |
| 5 | Defer CommonUI and MVVM. Default to a small C++ view model and plain widgets. | §5B Menus, HUD | Engineer, designer, producer |
| 6 | Add a named plan to split the 1,009-line game mode (menus, input, ball flow), with one playtest per step. | §5B Changes | Engineer |
| 7 | Replay design: re-simulate for all slow motion and reviews, with bounce and contact as exact keyframes. Decide whether a 60 Hz ring for scrubbing is worth keeping. Promote "replay last ball" and a highlight reel. | Settled overlaps; §4; §5A | Engineer, animator, designer |
| 8 | Move to timed animation clips: clip layer, then C++ pose layer, then IK. Add an exporter from video fitting to clips. Add a motion licence log in `ASSETS.md`, and drop the real player's name from anything shipped. | §5A Proposed design | Animator |
| 9 | MetaHuman for the striker only, driven by an anim instance rather than per-bone posing on the game thread. Use low head detail under the helmet. Everyone else uses Rocketbox or low-detail bodies. | §5A Risks, Changes | Animator, producer |
| 10 | Performance: cap the frame rate at 60. Budget the GPU at about 10 ms cold and 13 ms warm. Use Unreal Insights and Xcode captures. Measure in packaged builds and record results in `docs/PERF.md`. | §5C Performance | Engineer, animator, producer |
| 11 | Input: three tiers (Simple default; Standard adds front/back foot and defend/leave; Pro later). Generate the input assets from a text table. | §3 Input | Designer, engineer |
| 12 | Difficulty: no hidden stat boosts and no rubber-banding. Group settings as AI thinking, AI execution and player assists. Separate batting and bowling sliders. Validate with playtester bots at several skill levels, then with you. | §3 Difficulty | AI programmer, designer |
| 13 | Cut delivery variations to 4 or 5 per bowler type. Remove multi-day declarations and follow-on, which contradict §1. Simplify the captain AI to a lookup table. | §3 Delivery, AI; §5C | Designer, AI programmer, engineer |
| 14 | Physics simplification: replace the free seam axis with seam angle, wobble and rough side; model swing as two speed curves blended by wear; use an impulse bounce with friction; attach a reference-number table; drop humidity. | §2 | Physics |
| 15 | Fielding: choose the "best play" intercept, add hysteresis so fielders don't swap roles, make catches skill-weighted but visibly hard, and use a throw error cone. | §4 | AI programmer |
| 16 | Modes: Nets/Practice as the tutorial (the designer rated this "must"), Last-Over Scenarios, Local 2-Player, and a Street Ladder instead of seasons. | §5B Menus, SaveGame | Designer |
| 17 | Camera: decide the default view (see decisions). Limit the first camera director to three shots. Keeper and fielders must never hide the pitch. Add a no-spoiler rule for live cuts. | §5A Cameras | Designer, animator |
| 18 | Rules detail (if full ground): add 2026 law facts, T20 field limits after the powerplay, and super over repeat-until-winner. State the reason for "No DLS". | §1 | Producer |
| 19 | Add on-field umpires with a signal library (if full ground). | What exists vs new; §5A | Animator |
| 20 | Process: a step template (goal, files, acceptance tests first, how to see it, rollback), roughly 400 hand-written lines per step, tags per slice, and a decision log. | Overview | Producer |

### Could

| # | Edit | From |
|---|---|---|
| 1 | Scope float determinism to "same build, same machine". Re-generate state hashes after Xcode or engine upgrades. | Engineer |
| 2 | Make online play an explicit non-goal; keep local two-player possible. | Engineer, designer |
| 3 | Asset Manager rules: register asset types, use soft references for MetaHuman and maps, add a cook check. | Engineer |
| 4 | Gully house-rule variants as named content presets. Target Nets challenges. | Designer |
| 5 | Stump collisions from cylinders; one surface struct for pitch, outfield and nets; delete the `SpinKick` shim after migration. | Physics |
| 6 | "AI partner may refuse once" run-call rule. Defer adaptive difficulty. Keep dice stumpings behind a flag. | AI programmer |
| 7 | Store an animation-content hash alongside the tuning hash. Specify a camera lens and the 180° rule. Name a cheap crowd approach. Add capsule shadows and lower animation update rates for distant fielders. | Animator |
| 8 | Size the overnight fuzz run by time, not match count. Drop the settings-save migration. Keep a "known debt" list (elbow jump, borrowed cover-drive poses). | Producer |

## Decisions only you can make

These choices shape everything else, and the panel cannot settle them for you. The first two matter most. Answer them before Claude edits the plan.

| # | Decision | Options | Panel leaning |
|---|---|---|---|
| 1 | What is GullCricket's main identity? | (a) Box/gully is the game; a full ground is a later, optional venue. (b) Box is one preset of a cricket game aimed at T20 on an oval, as the plan assumes. | Designer: strongly (a). Producer: (b), reached through playable slices. Others are written for (b) but work under either. |
| 2 | What comes first? | (a) Play and tune, then box batting feel. (b) Small foundation, then an oval slice. (c) Hybrid: tune, small foundation, box feel slice, then decide on the oval. | Hybrid (c) satisfies most of the panel. |
| 3 | Finish box tuning now, or park it? | Finish before the test replays are recorded, or record today's behaviour and accept re-baselining later. | The producer insists you choose explicitly; the designer says finish it. |
| 4 | Formats and officiating | T20 first, short formats (T10 or 6 overs), or ODI; umpire mistakes and DRS yes or no. | No ODI tuning; no DRS. Perfect umpire. |
| 5 | Multiplayer | Local two-player on one Mac; online. | Local two-player: worth it. Online: out of scope. |
| 6 | Third umpire and broadcast replays | In scope, or later/cut with only "replay last ball". | Designer and producer: later. If kept, the animator's fixes are mandatory. |
| 7 | Default camera | Behind the batter everywhere, or a broadcast bowler-end view on the full ground. | Follows decision 1. |
| 8 | Bowling no-balls | Keep the two-press foot-plant mechanic, or use one release press (with no-balls Pro-only or full-ground only). | Designer: one press for box. |
| 9 | Animation pipeline | Keep hand-coded poses, or move to timed clips from your own video fitting. | Animator: clips, if you want many new shots and actions. |
| 10 | Difficulty philosophy | Assists and timing windows only, or also player stats. | No hidden stat boosts and no rubber-banding (designer and AI programmer). |
| 11 | MetaHuman scope | Striker only, or a whole squad. | Striker only on the M4 Air. |
| 12 | Your weekly time | Roughly how many review and playtest sessions a week. | Needed to size the slices; your review time, not coding, sets the pace. |

Two quick factual checks would also help:

- Does Live Coding appear in Editor Preferences on your Mac with UE 5.9?
- How long do a full build and the test run take on the Air?

Both decide how painful the daily loop is, and whether `check.sh` can run before every approval.

## Conclusion

The panel's most useful finding is that the plan's best idea is not yet true in practice. A deterministic sim that makes replays, saved test replays and fair AI possible needs four things: decisions inside the fixed step, separate random streams, randomness drawn at release, and poses that depend only on the snapshot. The code polls the AI once per rendered frame, shares one random stream, and keeps animation state from frame to frame. Fixing those is cheap now and expensive later. That is why it belongs at the very front, whichever identity you choose.

The second finding is that the plan is mostly a "how to build it" document. It has very little on "what makes this game worth playing". The reviewers who disagree most, the designer and the producer, actually agree that the roadmap should be cut into things you can play, judged by you playing them. Once you decide whether box/gully cricket is the game or the starting point, the plan can lose about half its infrastructure, gain a game-design section, and reach something better to play within the first couple of slices rather than the fourth phase.
