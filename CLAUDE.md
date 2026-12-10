# CLAUDE.md: Cosmic Hotshots (arcade hovercar racing, Unreal Engine 5.7)

## Project summary
Arcade hovercar racing game for PC (Windows .exe), gamepad-first, keyboard supported.
- Modes: Single Race (vs AI and/or local split-screen 2-4), Adventure Mode (singleplayer hub + progression), online rooms LATER (not in first version).
- Grid: up to 8 vehicles per race. Each slot is a human or an AI.
- 8 playable characters, each with a different hovercar and different PASSIVE driving stats.
- Solo developer. Scope discipline matters more than features.
- The developer writes in Serbian/Montenegrin or English. Reply in the language the developer is currently using; write all code, comments and identifiers in English.

## Tech
- Unreal Engine: 5.7. Do not use Early Access or Preview builds. Do not use APIs/features that only exist in 5.8.
- Editor integration: community MCP plugins that support 5.7 (e.g. UnrealMCP, ClaudeUnreal). Epic's official MCP plugin is a 5.8 feature, not available here. Features marked Experimental must NOT be used in production code.
- C++ for core gameplay; Blueprints only for tuning, UI wiring, quick prototypes.
- Input: Enhanced Input, gamepad first (Xbox/PlayStation), fully remappable.
- UI: UMG with full gamepad focus navigation.
- VFX: Niagara. Audio: MetaSounds or FMOD (decide later).
- Online (future): Steam/EOS listen server. Not now.

## Vehicles are HOVERCARS (no wheels)
Custom arcade hover physics on ONE rigid body. Not Chaos Vehicle.
- Hover: 4 (or more) downward traces at the corners. Each applies a spring-damper force to keep ride height. Align body to ground normal smoothly.
- Thrust: forward force from throttle; reverse/brake force.
- Acceleration curve (developer decision: reach top speed more slowly): `UVehicleTuningData::AccelerationBySpeed` (share of Acceleration by speed / top speed) pulls hard up to ~80% of top speed and then reaches the top slowly: at full throttle 85% after ~3 s, 95% after ~7 s, 99% after ~11 s (it was 2.7 / 3.9 / 5.7 s). Corner exits, drifts and boosts therefore matter on straights. `ch.Vehicle.AccelCurve 0` switches back to the older exponent shape for comparing. Measured: about 1 s slower laps on the test track; the pace order of the AI difficulties against the flat-out autopilot is unchanged (loses to Hard, about matches Normal, beats Easy).
- Steering: yaw torque/rate from steering input, reduced at very high speed for stability.
- Grip/drift: lateral velocity damping. Low damping = slidey hover feel. Drifting reduces grip temporarily and builds boost charge.
- Drift controls (developer decision, replaces the earlier two-button drift): the drift is on the **brake trigger (L2 / S key)**. With the throttle held, a press drifts to the side the stick points (stick centred: the drift waits for the stick, no braking) for as long as L2 is held; letting go ends the drift at once. Pressing L2 again (with throttle) within 0.5 s of letting go brings back a **strong drift**: the same side, or the stick's side if it points the other way; bigger angle, faster slide, faster boost charge, a stronger start kick. Without throttle L2 only slows down: one press = gentle slowing down, two quick presses = full brake. LB/RB do not drift any more (their bindings were removed from `IMC_Driving`).
- Brake trigger drift feel (every driver): start kick that snaps the nose into the slide; in a drift the stick slides the whole car sideways (and turns the nose only a little); a boost started in a drift ends it and turns the slide into the nose's direction, with a short camera catch-up; the drift keeps its speed (no loss against driving straight). Values: `UDrivingInputConfig` "Brake Trigger Drift" (presses), `UVehicleTuningData` "Brake Trigger Drift" (feel), `UCameraTuningData` DriftExitSnap* (camera); console overrides `ch.Input.TriggerDrift.*` (negative = the asset), `ch.Input.TriggerDrift.Debug 1` prints what each L2 press did. Code: `Player/TriggerDriftInput.*`, `UHoverMovementComponent::SetTriggerDriftFeel` / `GetDriftModel`. Computer drivers drive the same drift (the AI reads its values from `GetDriftModel`; it drifts only corners it can drift WITHOUT counting on the stick slide, and it lets go of a drift that slides past its limit instead of steering against it. Counting on half the slide's outward push made Hard crash on Track_Corners (lap 1 up to 103 s instead of 63 s, 292 wall touches instead of 129, 13 overslides); without it Hard is as fast as with the classic drift there but drifts far less (14 s instead of 279 s in 3 laps). Driving the new drift well is still to do. Always check AI drift changes on Track_Corners: the test track has no corner tight enough for the AI to drift). Hard uses the strong drift in corners lasting 2 s or more (`UAIDifficultyData::bUseStrongDrift`). On the test track the AI drifts nowhere (no corner tight enough for its difficulties); `ch.AI.DriftMinCurvature 0.00006` forces drifts there for testing, `ch.AI.ClassicDrift 1` gives the AI the old drift for comparing.
- Boost: runs WHILE the boost button is held and drains the boost meter continuously (short forward kick when it starts, then higher top speed and acceleration) + FOV/VFX; fed by drifting, near misses and pickups. See "Energy Core: boost and active abilities" below.
- Air control: small pitch/roll correction in the air, extra gravity so it feels snappy, not floaty.
- Everything tunable in data assets, never hardcoded.

### Drift: filling the boost meter (developer decision, 2026-12-10; built, values Claude's)
The drift filled the meter too quickly. Now (`UVehicleTuningData` "Drift", applied in `FHoverSim`'s step):
- **Lower base rate:** `DriftChargeRate` 0.08 of the meter per second at full slip (was 0.15).
- **By speed:** times `DriftChargeLowSpeedScale` 0.4 at `DriftChargeLowSpeedKmh` 80 and below, times `DriftChargeHighSpeedScale` 1.25 at `DriftChargeHighSpeedKmh` 160 and above, a straight line between. So 0.10 a second at racing speed (a third less than before) and 0.032 at low speed.
- **The second turn:** a drift to the OTHER side started within `DriftSwitchWindow` (1 s) of the drift before it fills `DriftSwitchChargeScale` 1.5 times faster while it lasts (`FDriftBoostState::bDriftSwitched`). This is Claude's reading of "the second turn of the drift, to the other side on the stick"; it multiplies with the strong drift's 1.5. Not seen in a test (no scripted input drives it) and not played.
- One race (Track_Corners, Normal, 2 laps, 7 computer drivers): they boosted 22.6 s in all instead of 24.6 s with about the same drift time (68 / 70 s); with a first try (rate 0.10, high scale 1.3) it was 29.5 s, no less than before, because they drift at top speed. One race says little; the same log lines at 60 and 144 FPS.

### Drift: loss of control
Drift is a controlled sideways slide up to a certain slip angle. If the angle between where the nose of the vehicle points and its actual direction of travel exceeds a critical threshold, the vehicle briefly loses part of its steering control and keeps sliding on inertia. Control returns gradually as the vehicle stabilises. The critical angle and the recovery time are to be tuned by testing.

### Physics step (decided, set in `Config/DefaultEngine.ini` under `[/Script/Engine.PhysicsSettings]`)
- `bTickPhysicsAsync=True`, `AsyncFixedTimeStepSize=0.008333` (1/120 s): physics runs on a FIXED step so the driving feel is the same at 30, 60 and 144 FPS. Vehicle forces are applied in `UActorComponent::AsyncPhysicsTickComponent` through the physics-thread body handle. The engine still labels async physics "experimental"; the developer approved it as an explicit exception to the no-Experimental rule.
- `MaxPhysicsDeltaTime=0.05`: the engine clamps the frame time it hands to physics to this value. The engine default is 1/30 s, which means any frame longer than 33 ms (i.e. running at or below 30 FPS) makes the game run in slow motion. 0.05 s moves that limit down to 20 FPS, so a 30 FPS frame rate (split-screen, weak PC) still simulates in real time. Below 20 FPS the game slows down instead of taking huge physics catch-up bursts.
- Check any change to these values with `Scripts/run_hover_test.ps1` at 30, 60 and 144 FPS; the logged numbers must match.
- Impacts are part of the fixed step too: `UVehicleContactSubsystem` records each vehicle's contacts in every physics step (Chaos contact modification callback; it only reads the contacts, except that it switches off the car-car pairs of a ghost, see architecture rule 4), and the next step applies the arcade response in `FVehicleImpactSim`. Hit strength = the closing speed the solver actually removed (impulse / reduced mass). All walls and objects share one impact cooldown, so a seam between wall pieces never counts as two hits. Never add gameplay physics in game-thread hit events (`OnComponentHit`): they arrive once per frame and make the result depend on the frame rate. `UVehicleImpactComponent` only turns impacts into feedback (`OnImpact`).

## Boost and risky driving (proposed mechanic for the PC version)
The player fills the boost meter by pulling off risky manoeuvres:
- Passing close to a wall or obstacle at high speed gives a small amount of boost energy.
- A tight overtake gives a medium amount.
- Successfully taking a more dangerous shortcut gives a larger amount.

The player keeps the collected energy and spends it by pressing the boost button, so it can be used for an overtake, a corner exit or acceleration on a straight.

**First prototype: test ONLY passing close to a wall, with manual boost activation.** Charging works above a minimum speed, and hitting the wall interrupts charging. Verify that driving right next to a wall rewards precision and that scraping along the barrier gives no benefit. The speed threshold, the distance from the wall and the amount of energy are to be determined by testing.

Sulgwen's bonus for consecutive overtakes is a separate passive: it triggers automatically and raises max speed and acceleration, while the shared boost is activated manually by the player.

Tight overtakes and shortcuts need race events (overtake detection, track sections) and are not part of the first prototype.

**Tight overtake (built, developer decision):** every driver (human or computer) who overtakes another car side by side (at most `TightOvertakeMaxLateral`, 4 m apart sideways as they drew level) gets `TightOvertakeBoost` (0.12 of the meter, a medium amount). It is applied in the car's own physics step from the race events of the previous step (`UHoverMovementComponent::StepRaceRewards`), so it is the same at every frame rate; the race's confirm time and per-pair cooldown stop jitter from paying twice. `UCharacterDefinition::TightOvertakeBoostMultiplier` can give characters built around overtaking more; it is 1 for every character for now (developer decision: no bonus for Freya or Sulgwen yet). Log line: `TIGHT_OVERTAKE`. Shortcuts are still to come.

**Slipstream (built, developer decision: for everybody):** a car with another car ahead along the track within `SlipstreamMaxDistance` (25 m) and within `SlipstreamMaxLateral` (3 m) of its line, both above `SlipstreamMinSpeedKmh` (100 km/h), builds slipstream over `SlipstreamBuildTime` (1 s; fades over 0.8 s after leaving the wake). Full slipstream = +4 % top speed and +10 % acceleration through the modifier stack (source `Slipstream`), so with the acceleration curve the car behind can pull alongside on a straight. Same for human and computer drivers. The AI does not look for it on purpose: `UAIDifficultyData::SlipstreamSeek` exists but is 0 in every difficulty, because tucking in behind (tested at 0.5 / 0.9) made the computer drivers queue up and overtake far less (Hard: 9 overtakes instead of 60 in 3 laps); a pull-out-and-pass once the wake was built (tried in AI pass 4) did not help either (Hard on the test track: 8 overtakes instead of 58, winner 10 s slower), so using a wake well waits for a rework of overtaking and defending. `UCharacterDefinition::SlipstreamMultiplier` gives a character with a slipstream ability more; 1 for everybody now (no current character has that ability). Computed in the car's physics step from the previous step's race view (`UHoverMovementComponent::StepSlipstream`); gaps along the track, never straight-line. A car a lap ahead or behind does not count (progress along the race, not the lap). `ch.Vehicle.Slipstream 0` switches it off for comparing; the dev boost bar shows `SLIPSTREAM nn%`; log lines `SLIPSTREAM in/out`.

**Start boost (built, developer decision):** a throttle press that begins in the last `StartBoostWindow` (0.3 s) before GO and is held until GO gives an instant kick of `StartBoostImpulse` (900 cm/s) on the first race step; the boost meter is not touched. Pressing earlier (and holding through GO) or after GO gives nothing, no penalty. Decided in the car's physics step (`FStartBoostTiming`, `Vehicle/StartBoost.h`; `UHoverMovementComponent::StepStartBoost`), so it is the same at every frame rate. Computer drivers get it in `UAIDifficultyData::StartBoostChance` of races (Easy 0.2, Normal 0.5, Hard 0.8; drawn from the driver's seed). HUD shows "GO! PERFECT START!". Overrides `ch.Vehicle.StartBoost.Window` / `.Impulse`; test helper `ch.Test.StartThrottleBefore`; log line `START_BOOST`.

### Energy Core: boost and active abilities (developer decisions)
All characters use the same reservoir of boost fluid (the Energy Core, shown as the boost meter) for both the boost and the active ability. The reservoir is divided into segments (currently three equal segments).

- **Boost** gradually spends fluid while it is on: holding the boost button drains the meter continuously and releasing it stops the boost. When the meter runs empty the boost stops and stays off while the button is held; a new boost needs a new press (developer decision), also when the press came while the meter was too low. A boost does NOT cost a whole segment. Starting a boost has a small fixed cost so tapping cannot farm the starting kick.
- **Active ability** immediately spends an amount of fluid equal to one full segment. At least that amount must be available to activate it.

The player can spend the energy on acceleration or save one segment for the active ability.

Drift fills the reservoir slowly (the first value felt too fast once the meter was visible); fill and drain rates are tuned by playtesting and live in `UVehicleTuningData`. Until an active ability is implemented for a character, the ability button only spends the segment and shows a placeholder message.

### Energy Core: boost loss on impact
Hitting a wall or an object on the track takes away 10% to 20% of the reservoir's full capacity, depending on how hard the hit is. A weaker hit takes 10%, a stronger one up to 20%. The meter can drop no lower than zero.

The penalty is applied once per hit. While in contact with a wall or object there is no boost charging for a close pass. Because boost and the active ability share the same reservoir, a hit can leave the player without the full segment needed to activate the ability.

## Characters and passive abilities (race-state driven)
Game: Cosmic Hotshots. Precise steering with mild drifting. Passives adapt the car in real time and each should encourage a recognisable driving style. All numbers (bonuses, durations, thresholds) are PLACEHOLDERS to be tuned through playtesting. Everything must live in data assets.

### Agreed passives
| Character | Colour | Style | Passive |
|---|---|---|---|
| Spark | Blue | Comeback from behind | While in LAST place: much higher max speed and acceleration (developer decision: the last car needs a big push). Bonus ends when no longer last. |
| Sulgwen | Purple | Chain overtaking | First overtake gives a short bonus to max speed AND acceleration. Each further overtake before expiry strengthens both bonuses and refreshes duration. When time runs out the bonuses decay gradually to base values. |

Sulgwen tuning to determine by testing: bonus duration, increase per overtake, max total bonus, and when re-overtaking the SAME rival counts again (per-rival cooldown).

### Proposed passives (to be validated by playtesting)
| Character | Colour | Style | Passive |
|---|---|---|---|
| Freya | Red | Aggressive overtaking | After a CLOSE overtake, the overtaken car briefly loses a little speed. |
| Killjoke | Green | Chasing the runaway leader | When the leader is far ahead of 2nd place, Killjoke gets a speed bonus until the gap shrinks. |
| Glick | Yellow | Fighting for space | In side contact, pushes rivals away more easily and loses less speed. |
| Wilqis | White | Catching the next rival | Gets a mild speed bonus when the gap to the nearest car AHEAD is large enough. |

### Decided rules for threshold passives
- **Killjoke:** the leader (1st place) gets NO bonus from this passive. When Killjoke is 2nd or lower, the bonus depends on the gap between the leader and 2nd place, with hysteresis. (Behaviour for 2nd place is a default and can be tuned.)
- **Wilqis:** when in 1st place there is no car ahead, so NO bonus. Otherwise the bonus depends on the gap to the nearest car directly ahead.
- **Spark:** bonus only while in last place.

### Slots 7 and 8: Veyro and Rokka (developer decision; built, values to tune)
They replace the first ideas for the two slots (drift chain and defending the lead; `USlot7Passive` / `USlot8Passive` and their assets still exist, no character uses them). The character assets keep their names `DA_Character_Slot7` / `DA_Character_Slot8` (no renames); display name, colour and passive are Veyro's and Rokka's. They inherited the stat levels of the slots (Veyro's were then set by the developer, see the stat table; Rokka's not decided by the developer; Rokka has Ram 4 and a passive on contact, the kind of doubling to watch).
| Slot | Character | Colour | Passive |
|---|---|---|---|
| 7 | Veyro | Black | Boxed in: while he has a car close on his left AND on his right (up to 8 m along the track, 9 m to the side), or a car close ahead AND behind in his lane (up to 18 m, 3.5 m to the side), acceleration x1.6 and top speed x1.1. On after 0.2 s, off 1 s after the cars are gone. `UVeyroPassive`, `DA_Passive_Veyro`. |
| 8 | Rokka | Pink | A car that touches her (any car-car contact of the fixed step, `FRaceStepView::ContactPairs`) has top speed x0.85 and acceleration x0.8 for 2 s; the same rival not again for 3 s. `URokkaPassive`, `DA_Passive_Rokka`. |

One race each with seven of them (test track, Normal, 2 laps): Veyro's bonus came on 39 times, 92 s in all for the seven cars; the Rokkas slowed 1 to 7 rivals each. Their active abilities came later (see "Active abilities"). A ghost touching Rokka is not slowed (a ghost's pairs are skipped before they are recorded). Their modifiers are named `Passive.Slot7` / `Passive.Slot8` after the character assets, because the HUD's name glow looks for that name; Rokka's own name does not glow (her passive puts nothing on her own car, as Freya's). Test helper: `ch.Test.AICharacter 8` is Veyro, `9` Rokka. Veyro's bonus also comes on in the grid at the start (cars ahead and behind).

### Passives made stronger (developer decision: every passive must be clearly felt, the ones for the back the most)
Class defaults, which the assets follow: Spark +12 % top speed and +40 % acceleration while last (was +6 % top speed only); Sulgwen +3.5 % top speed and +7.5 % acceleration per chain level (3 / 5 % at first; 4 / 10 % put her at an average place of 2.3 instead of 4.7, so the developer chose halfway); Freya's victim x0.88 top speed for 2 s (0.93, 1.5 s); Killjoke +9 % (5 %); Glick side push x1.7 and side speed loss x0.3 (1.4 / 0.5); Wilqis +7 % (4 %). The measurements of the characters and of the items above were made BEFORE this and before the zones and the denser boxes were on the maps; they are not comparable any more.

### Driving stats per character (developer decision; built, step sizes tuned by measurement)
Besides its passive and its active ability, every character gets mild, constant driving characteristics, so the drivers differ in how they drive. Four stats, shown to the player as bars in character select:

| Stat | What the player feels | Multiplier(s) it sets (`FVehicleStatModifiers`) |
|---|---|---|
| Ram | Stronger or weaker in a direct fight: how hard the car pushes a rival and how well it holds against a push | `RamPower` and `Stability`, together |
| Speed | Top speed | `MaxSpeed` |
| Acceleration | How quickly the car gets to its top speed | `Acceleration` |
| Handling | How easily the car takes a corner | `Steering`, for ordinary steering only: a drift turns the same for every car (developer decision) |

Rules:
- **Mild.** The stats give variety, not a tier list: a good driver must be able to win with any character. Each stat has 5 levels, level 3 = the base car (multiplier 1.0). First values allow levels 2 to 4 only; 1 and 5 stay free for later.
- **Same budget for everybody.** The four levels of a character add up to 12 (an average of 3), so a strength is always paid for with a weakness.
- **One step per level (`UVehicleTuningData` "Character Stats", tuned by the measurement below):** Speed 0.6 %, Acceleration 6 %, Handling 6 %, Ram 10 % (both `RamPower` and `Stability`). Speed has the smallest step because it decides races the most: the first values (1.5 / 4 / 4 %) spread the characters by 2.6 to 2.9 % of a lap, almost all of it from Speed.
- `Mass` and `Grip` stay at 1 for every character for now: mass also changes the hover physics, and grip changes the drift feel that is already tuned. (Open point: whether Handling should later move `Grip` a little too.)
- The stats are constant through a race and the same for a human and a computer driver of that character (computer drivers already drive with their character's stats). Passives, items, zones and abilities multiply on top through the modifier stack.
- A stat fits the character's passive and style, but must not double it into something oppressive (watch Glick: his passive already helps in side contact, and he has the highest Ram).

Levels (approved by the developer; Spark is the base car because Adventure Mode is driven with Spark). Veyro's were changed by the developer on 2026-12-10 (the weakest Ram, more acceleration, handling and speed; it was 2 / 3 / 4 / 3): he is the first character with a level 1, and the measurements below are from before:

| Character | Style | Speed | Acceleration | Handling | Ram |
|---|---|---|---|---|---|
| Spark | Comeback from behind | 3 | 3 | 3 | 3 |
| Sulgwen | Chain overtaking | 3 | 4 | 3 | 2 |
| Freya | Aggressive overtaking | 4 | 3 | 2 | 3 |
| Killjoke | Chasing the runaway leader | 4 | 2 | 3 | 3 |
| Glick | Fighting for space | 2 | 3 | 3 | 4 |
| Wilqis | Catching the next rival | 3 | 3 | 4 | 2 |
| Veyro (Slot7) | Boxed in | 3 | 4 | 4 | 1 |
| Rokka (Slot8) | Slows the car she touches | 3 | 2 | 3 | 4 |

Built:
- `UCharacterDefinition::StatLevels` (`FCharacterStatLevels`, 1 to 5) holds the levels; `GetStatModifiers(Tuning)` turns them into multipliers with the tuning's step sizes, times the older `StatModifiers` (the two test characters use those; 1 for the real characters). Never hard-code a level or a step.
- **Handling does not reach the drift** (developer decision): the steering stat multiplies the car's turn rate, and a drift's own turn is a multiple of that rate, so `UHoverMovementComponent::GetDriftModel` takes it out again. Before that, more Handling made the drift tighter and harder to hold in a gentle corner: the character with Handling 4 drifted 4.6 s a lap, the one with Handling 2 6.9 s.
- The levels are written into the character assets by `Scripts/create_phase2_assets.py` (`STAT_LEVELS`; it refuses a character whose levels do not add up to 12). Ask before running it (it writes assets).
- `ch.Stats.Enabled 0`: every character drives the base car (read when a car gets its character). Test helper `ch.Test.AICharacter N`: every computer driver gets roster character N; `AI_DRIVER` log lines name the driver's character.
- Character select shows the four levels as text bars under the passive's description (placeholder look).

Measured (Hard, passives off, each character alone with the same computer driver, 2 laps, 3 seeds; time against Spark):

| Character | Test track | Track_Corners |
|---|---|---|
| Sulgwen | -0.2 % | +0.1 % |
| Freya | -0.7 % | -0.3 % |
| Killjoke | -0.4 % | -0.4 % |
| Glick | +0.5 % | +1.2 % |
| Wilqis | 0.0 % | -0.1 % |
| Slot7 | +0.5 % | +1.3 % |
| Slot8 | +0.2 % | +0.9 % |
| Fastest to slowest | 1.3 % | 1.7 % |

Glick and Slot7 are the slowest alone because of Speed 2; what they are paid in (Ram, Handling) does not show in a lap time. The same driver with the same character differs by up to 4.7 s between seeds on Track_Corners, more than the characters differ. Handling is neutral for a computer driver (it does not use the turn rate it has); what it is worth in a human's hands is not measured. Ram, from a straight hit into a parked Spark: Glick (Ram 4) loses 9 % less speed and Spark 10 % more; Wilqis (Ram 2) the other way round; the same whether the character hits or is hit. Full grid, 10 races with and 10 without the stats: no character's average place among the 7 computer drivers moved by more than 0.5, and the winners were the same drivers (the driver and the grid slot decide far more than the stats). Normal and Easy were not measured.

### Testing switches
- Global console variable / dev setting that disables ALL passives, to test base driving feel and AI baseline.
- Per-character toggle (`bPassiveEnabled` on the passive definition, or a `NullPassive` class) so any passive can be switched off without code changes.

### Active abilities (PC version)
Each character activates their ability manually. A successful activation immediately spends an amount of boost fluid equal to one full segment of the Energy Core reservoir. The same reservoir feeds the regular boost, which spends fluid gradually (see "Energy Core: boost and active abilities"). If there is not enough energy, or the activation condition is not met, the ability does not activate and no energy is spent.

**New design (developer decision, 2026-12-10): the abilities must be striking to look at and strong enough that players use them instead of the plain boost.** It replaces the first design of the six and gives Veyro and Rokka theirs. **The mechanics of all eight are built, and each has a PLACEHOLDER look made of blocks (`UAbilityLookComponent`, see below); the real effects are still to come.**

| Character | Active ability | Effect |
|---|---|---|
| Spark | Teleport | With glitch ghosting he teleports to just behind the next rival ahead (up to `Range` 150 m) and gets a free boost (`FreeBoostTime` 2 s, a boost of its own like the Jet Boost item) to pass him. |
| Freya | Ghost clones | Four ghost clones come out of her to the left and right in a line, then two go ahead and two behind; for 5 to 6 s they ram nearby rivals at a speed above her own and explode on impact; a hit rival has no control for 2 s and spins two or three turns on the spot. |
| Killjoke | Green lightning | Green lightning strikes EVERY rival ahead of him (no range limit): 2 s without control, three turns on the spot. He cannot use it while he leads. |
| Glick | Shock pulse | A pulse of concentric rings goes out from him: every car within 25 m is thrown away from him, spins two turns and has no control for 2.5 s (developer, 2026-12-10: it only seemed to slow them; was 1.5 s without a spin). A car AHEAD of him is thrown to the side only, never forward (developer decision). |
| Wilqis | Position swap | With glitch effects and a flash / blur he swaps places with one rival ahead (the nearest within short range). Both keep their own speed and are aligned with the track. |
| Sulgwen | Leader's thread | A purple thread (her colour) runs from HER along the track and ties to the leader: it pulls him back sharply (about 15 m, by hard braking over half a second, no teleport, he keeps control) with blur, and pushes her forward. The thread must be seen to start at her. Blocked while she leads. The pull and the push follow the track around a bend, and the moved car is a ghost meanwhile so nobody runs into it (developer decisions; that BOTH cars are ghosts, and for 1 s, is Claude's reading). |
| Veyro | Glowing trail | For 6 s he leaves a glowing trail; a car that crosses it loses control (1.2 s, one turn). Sliding in a drift makes the trail wider. Each piece lives 3 s, is gone once a car ran over it, and does not hurt Veyro; a trail is gone after three cars. A short free boost when it starts. |
| Rokka | Ram boost | A free boost and a glowing car: her ram hit takes a rival's control (2 s, two turns). Lasts 7 s or three cars hit. A computer Rokka drives INTO cars while it runs (developer decision). |

Values chosen by Claude, not by the developer, to tune (all in the ability assets, `Scripts/create_ability_assets.py`): a rival struck by Killjoke, rammed by Rokka, hit by a clone or caught by the trail keeps 60 % of its speed, has 20 % of its thrust while it spins and is easy to push (as an item hit); Rokka's, the clones' and the trail's victims are also thrown aside. Glick's throw is `PushAcceleration` 7000 cm/s^2 for `PushTime` 0.5 s (was 5000 / 0.4), and a thrown car keeps 80 % of its speed, has 20 % of its thrust while it spins and is easy to push (seven Glicks, test track: same log lines at 30, 60 and 144 FPS, all finished; they fired only 3 times in that race, 11 in the earlier one, not looked into). Sulgwen's thread pulls the leader with 4000 cm/s^2 for 0.5 s and pushes her with 3000 cm/s^2 for 0.5 s, plus her old short burst. Rokka's car is x1.5 Ram while it runs and the same rival is not hit again for 2.5 s. Veyro's trail: a piece every 4 m, 2 m radius (4 m in a drift); a car caught by a piece is not caught by a trail again for `RehitDelay` 4 s (without it a spinning car slid from piece to piece: 42 of 75 hits in one race). Freya's clones ride 9 m ahead / behind and 3.5 m to the side, go for a rival within 20 m of them, close in at 25 m/s on top of the rival's speed; a rival is hit by one clone per use. A running shield absorbs any of these, Sulgwen's pull included.

How they are built: an ability that lasts gets `UActiveAbilityBase::StepActive` every physics step of its car while it runs and may end itself early (Rokka after three rivals, Freya when the clones are gone). Freya's clones are plain data in track coordinates in her own step. Veyro's trail pieces are track objects (`ETrackObjectType::Trail`, asked for through `UItemSystemComponent::QueueTrackObject`, placed in the item system's next step): gone after their time, never set off by their owner, flown over by projectiles, and computer drivers go around them as around mines. The classes of the first six keep their first names (`UFreyaSurgeAbility`, `USulgwenSurgeAbility`, `UKilljokeDisruptionAbility`, `UGlickMagnetAbility`) so the assets keep their class. Log lines: `ABILITY ... fired / ended early`, `ABILITY ram hit`, `ABILITY clone hit`, `OBJECT Trail#<id> of <car> hit <car>`, `EFFECT ... pushed at / jet boost ended`.

Checked: one race per ability with seven computer drivers of that character (test track, Normal, 2 laps) gives the same race and vehicle log lines at 30, 60 and 144 FPS, for all seven changed abilities (Wilqis is unchanged). In those races: Killjoke fired 5 times, Glick 11, Spark 3, Sulgwen 2, Rokka 7, Veyro 9, Freya 6; no put-backs. Veyro's trail caught 42 cars in 9 uses (about 5 a use; every car finished), Freya's clones hit 9 rivals in 6 uses. A race with the default mixed grid is the same at the three frame rates too. Without item boxes the trail still works. One race each on Track_Corners (seven Veyros / Glicks / Killjokes / Freyas, 60 FPS): every car finished, one put-back in the four races; the Veyro race is rough (180 wall touches, 63 trail hits), Killjoke's 104 wall touches, Glick's 67, Freya's 55 (22 clone hits). A computer Rokka hit one rival in 7 uses at first: drivers steer around cars, and they braked against the free boost.

**After the developer's review (2026-12-10, built):**
- **Rokka's computer driver rams.** While the ability runs, the ability names the nearest rival ahead or alongside (up to `AIChaseRange` 30 m, not one she just hit) and the driver drives into it, as the Malware carrier does (`UActiveAbilityBase::GetAIChaseTarget` -> `FHoverSimState::AbilityChaseRacerId` -> `FRaceAIDriverInput::RamTargetRacerId`; `ch.AI.RamChase 0` switches it off). 6 hits in 10 uses on the test track, 5 in 9 on Track_Corners (seven Rokkas). A Rokka in the lead has nobody ahead to hit. The end after three rivals still never happened in a test.
- **Computer drivers use a free boost** (Jet Boost item, Spark's and Rokka's): the driver aimed for its ordinary top speed and braked against it (`FRaceAIDriverInput::bJetBoosting`). This changes every race with a Jet Boost in it; the whole-race tables above are from before.
- **Glick:** a car ahead of him is thrown sideways only, to its own side of him, or the other way when the wall there is nearer than `SideMinRoom` (7 m). Cars level with him or behind are thrown away from him as before. The `EFFECT ... pushed` log line shows the share along the track and to the side.
- **Sulgwen:** pull and push are along the track where the car IS in each step (`FAbilityRemoteEffect::bAlongTrack`), and the leader and Sulgwen pass through other cars for `GhostTime` 1 s (`FAbilityRemoteEffect::GhostTime`; a shield that absorbs the pull also means no ghost). Track_Corners, seven Sulgwens: 14 moves, no wall touch by a moved car within 1.5 s.
- Same race and vehicle log lines at 30, 60 and 144 FPS for seven Rokkas, seven Glicks, seven Sulgwens and the default mixed grid (test track, Normal, 2 laps); one race each on Track_Corners at 60 FPS: all finished, wall touches 119 (Rokka, 2 put-backs), 75 (Glick, 67 before), 68 (Sulgwen).
- **Placeholder looks for two abilities (the developer played and saw nothing happen):** `UAbilityLookComponent` (`Ability/AbilityLookComponent.*`, on every car, game thread, display only) shows what the ability reports after its physics step (`UActiveAbilityBase::FillLook` -> `UVehicleAbilityComponent::GetLookState`): Freya's clones as copies of her car's mesh at the clones' places, Glick's pulse as three rings of blocks in his colour that run out to the pulse's range in about 0.7 s. Each seen in one window screenshot. A new look = fill `FAbilityLook` in the ability and draw it in that component. Glick's throw itself was measured: a rival goes about 10 m sideways within 1.5 s (two throws); he can only fire with a car within 25 m, which without the rings looked like nothing happening. **Then the other six (developer: "go on to the other abilities"), all in the same component and all in the colour of the car that used the ability:** Killjoke: a flickering bolt (a zigzag of three blocks, 15 m high) on every car he struck, 0.6 s; Sulgwen: a line of 32 blocks along the track from her to the leader, 1 s; Rokka: a shell around her car that blinks while the ability runs; Spark and Wilqis: afterimages of the car that flicker for 0.45 s where a car left and around the car itself; Veyro's trail keeps its flat discs. Seen in one window screenshot each: bolts, thread, Wilqis's afterimages, Rokka's car (whether the shell blinks cannot be told from a still). Spark's was not seen (he did not fire in the test; same code as Wilqis's). None of it is the real effect (no blur, flash, glow material or Niagara); the frame cost was not measured.
- **Veyro gets a free boost** when the trail starts (`FreeBoostTime` 2 s, the length is Claude's; developer decision: slowing the cars behind him is no use if he cannot catch the car in front).
- **Veyro's trail softened (developer decision; it replaces the trail values given above):** the trail runs 6 s (was 10), a piece lives 3 s (6), a caught car has no control for 1.2 s and spins one turn (2 s, two turns), and one trail catches at most `MaxHits` 3 cars: then every piece of it is gone and the ability ends (`FTrackObject::TrailId` / `TrailMaxHits`, counted in the item system's step; log `OBJECT trail of <car> caught 3 cars: gone`). Seven Veyros, Normal, 2 laps: test track 16 cars caught in 7 uses (42 in 9 before), Track_Corners 37 in 19 uses with 99 wall touches (63 in 12 uses and 180 before), all finished, no put-backs; same log lines at 30, 60 and 144 FPS.

Not checked: the frame cost of the trail (about 11 placeholder actors a second per Veyro), Spark's 150 m jump across the finish line (the tracker adds the jump to the car's progress and passes every gate on the way, by reading the code; not run), Rokka ending after three rivals, how far Glick throws and how far the leader falls back in metres, any whole race with the eight characters mixed, Hard and Easy, Track_Corners, and all of it in a window.

Range, duration and strength of the effects are to be tuned by playtesting.

Button rules (developer decisions, built):
- A press fires the ability only when it is off cooldown, the meter holds one whole segment and the ability's condition is met. Only then is the segment spent; a press that fires nothing costs nothing.
- After it fired, the ability runs for its `ActiveTime` and can be used again 2 s (`Cooldown`, data) after it ended. A double press never spends two segments in a row.
- HUD: the ability's line shows READY, ACTIVE (bright, pulsing), the cooldown (grey, coming back to the character's colour as it runs out), "needs 1 segment" or "not now". While a character's active ability runs, or its passive is giving the car something, the character's NAME in the standings glows in the character's colour (later: the portrait).
- Computer drivers use their ability in a good moment (built in the second AI pass): every ability says when a segment buys something (a rival in reach, a straight for the burst, more cars held back than helped); a driver takes such a moment quickly and fires anyway once its patience (`UAIDifficultyData::AbilityPatience`) has run out. `ch.AI.AbilityRules 0` restores the first rule (fire 1 to 4 s after it becomes possible).
- Code: `UActiveAbilityDefinition` / `UActiveAbilityBase` per ability (`Ability/ActiveAbility.*`), `UVehicleAbilityComponent` on the car (cost, cooldown, button, effects from other cars), assets `/Game/Data/Abilities/DA_Ability_<Character>` written by `Scripts/create_ability_assets.py`.

Notes for implementation:
- Only the abilities in this table are designed; do not invent others.
- Most abilities need race state that only exists from Phase 2: live ranking and the current leader (Sulgwen, Killjoke), the nearest rival ahead measured along the track spline (Spark, Wilqis), the track direction at a position (Wilqis), and effects applied to OTHER vehicles through the shared modifier stack (Freya, Killjoke, Glick, Sulgwen).
- Until a character's ability is implemented, the ability button only spends the segment and shows a placeholder message. Once it is implemented, a failed activation (condition not met) must NOT spend energy.

### Passive system architecture
- `UCharacterDefinition` (PrimaryDataAsset): name, portrait, hovercar mesh, colour, passive definition reference, optional small base-stat modifiers. Base tuning stays in `UVehicleTuningData`.
- `UPassiveBase` (UObject or component, one per vehicle) with subclasses per passive: `USparkPassive`, `USulgwenPassive`, `UFreyaPassive`, `UKilljokePassive`, `UGlickPassive`, `UWilqisPassive`. Tunables come from a per-passive data asset.
- **Modifier/status-effect stack on the vehicle (shared system):** `UVehicleModifierComponent` holds modifiers with: source id, stat (MaxSpeed, Acceleration, ...), additive/multiplicative value, duration, fade-in and fade-out curves. Used by passives, item power-ups and later ENERGY CORE abilities. Needed for Sulgwen's gradual decay and for Freya affecting ANOTHER vehicle.
- **Race event source:** `ARaceManager` / GameState exposes events and queries that passives subscribe to: `OnOvertake(Overtaker, Overtaken, ClosenessMetric)`, current rank per vehicle, `GetGapToCarAhead(Vehicle)`, `GetLeaderToSecondGap()`, `OnSideContact(A, B, Info)`.
- Gaps are measured along the track spline (distance or time gap), never by straight-line distance.
- **Overtake detection:** a rank swap between two vehicles confirmed with hysteresis/debounce (must hold for a short time) so that jitter and collisions do not create fake overtakes. Track per-rival cooldown. A "close" overtake uses a lateral-distance and gap threshold.
- **Threshold passives (Killjoke, Wilqis, Spark):** use hysteresis (activation threshold higher than deactivation threshold) to avoid flickering on/off. Define explicitly what happens when the character is itself the leader, 2nd, or last (e.g. no bonus).
- **Glick** plugs into the impact system: multiplies outgoing lateral impulse and reduces his own speed loss on side contact only.
- Passives work identically for human and AI drivers.
- **Debug HUD (dev only):** show active passive state, active modifiers with remaining time, and measured gaps, so tuning is observable. Expose all tunables in data assets and console variables for live tweaking.
- Beware stacking: passives are mostly catch-up mechanics. Keep AI rubber banding mild and make sure passives + item boxes + rubber banding do not over-compensate. Add a way to disable rubber banding for testing.

## Collisions between vehicles (impact system)
- On vehicle-vehicle contact compute impulse from relative velocity along the contact normal.
- Scale outgoing impulse by attacker RamPower and incoming impulse by defender Stability, and account for Mass (heavier gets knocked back less).
- Stronger hit = short stun/wobble or spin-out, always short and readable (never frustrating).
- Impact feedback: hit-stop of a few frames, camera shake, controller rumble, sparks/shockwave VFX, impact sound scaled by force.
- Wall collisions: bounce with partial speed loss, scrape sparks.

## Speed and game feel (high priority)
- Speed lines (Niagara or post-process material), intensity scales with speed and boost.
- Dynamic FOV increase with speed is ADDED on top of the player's chosen base FOV (see Camera section), plus camera pull-back/lag, light camera shake, optional motion blur.
- Wind/engine audio scaling with speed, boost whoosh, controller haptics.
- Hover visuals: thruster glow, ground dust/particles, banking/tilt in turns.

## Camera (third person, player-adjustable FOV)
Default and only gameplay camera for the first versions is a **third-person chase camera** behind the hovercar (`ARaceCameraRig` or a camera component set owned by `ARaceVehicle`, driven by the local player's camera manager). Each local player has their own camera and their own camera settings.

### Behaviour
- Spring-arm style follow: camera sits behind and above the car, with positional lag and smooth rotation lag so speed and turns feel dynamic but never nauseating.
- Look direction blends between the car's facing and its velocity direction, so during drifts the camera shows where the car is actually going (look-ahead into the turn).
- Reacts to game feel: pulls back slightly and widens FOV under boost, light shake on impacts (scaled by impact force), small roll/bank in turns (subtle and optional).
- No clipping into walls or geometry (probe/collision test with smooth recovery). Camera must never end up inside the track hill or a wall.
- Look-back button (hold) shows behind the car. Optional camera reset button.
- Works identically for 1 to 4 local players (split-screen viewports) and is replay/spectator friendly later.

### FOV option (Options menu)
- Player choice between a **narrower/closer view** and a **wider view**, as a slider with named end points and at least 3 snap presets: **Close**, **Normal**, **Wide**. Placeholder values (tune by testing): Close about 80, Normal about 95, Wide about 110 degrees horizontal FOV, with a hard clamp (e.g. 70-120).
- The FOV option sets the BASE FOV. The camera distance/height is tied to it by a small curve (Close = camera nearer and lower, Wide = farther and higher), so the choice changes both FOV and framing in a sensible way. Keep the distance link as a separate data curve so it can be tuned or decoupled.
- Speed-based FOV (speed lines, boost) is an additive offset on top of the base FOV, with a maximum total clamp so Wide + boost never exceeds a sane limit. The speed effect strength should scale so Close and Wide both still feel fast.
- Live preview: while the player drags the slider in Options, the menu shows the new FOV immediately (3D preview of the car/track or the current race if opened from pause).
- Setting is stored per player profile / per local player (default for local player 1 saved in `UGameUserSettings` or a custom `USaveGame`; additional local players may use the default or their own saved value). Persist between sessions.
- In split-screen the viewport aspect ratio differs. Make sure the chosen horizontal FOV is applied sensibly per viewport (axis constraint or aspect-ratio correction) so split-screen does not look badly cropped or stretched. Ultrawide must also look correct.
- All values live in a data asset (`UCameraTuningData`): FOV presets, FOV min/max, distance/height curves, lag values, speed FOV offset, boost FOV offset, shake settings.

### Options menu (gamepad navigable)
- Camera: FOV slider (Close / Normal / Wide), optional "camera shake" intensity (Off/Low/Normal), optional "speed lines" intensity.
- All options must be reachable and changeable with the gamepad only, with a clear focus highlight.

## Race HUD
Clean, readable at speed, gamepad-era layout. Built in UMG, data-driven (icons come from `UCharacterDefinition`, item icons from `UItemDefinition`). In split-screen every viewport gets its own HUD for its local player, in a compact layout.

### Standings (character icons with place)
- A live standings list shows **each racer as a character icon with their place number (1st, 2nd, 3rd ... 8th)**. Order updates live; swaps animate smoothly (slide) so overtakes are noticeable.
- Local human players are highlighted (frame/colour, optional player number badge in local multiplayer).
- Optional per-entry marker showing that a racer currently holds an item (generic "has item" icon, not which item). Default: on. Setting in data so it can be turned off or changed to show the real item.
- Also show the local player's own big place number (e.g. "3rd") and lap counter (e.g. "Lap 2/3") near a screen corner.

### Mechanics indicators (local player)
- **Held power-up slot:** icon of the item the player keeps. Shuffle/roulette animation on pickup (a box no longer replaces an unused item, so there is no swap). Empty slot is visibly empty. Pressing use fires the item and clears the slot.
- **Active effect indicators:** small icons with remaining-time rings for active modifiers/status effects (e.g. boost, speed buff/debuff, hit/stun), fed by the modifier stack.
- **Character passive indicator:** shows when the player's passive is currently active and how strong it is (examples: Spark's comeback bonus on/off, Sulgwen's chain level and timer, Killjoke/Wilqis bonus active, Glick contact bonus, Freya close-overtake trigger).
- **Energy Core meter** (the boost reservoir, shown in segments). It is one meter for boost and the active ability; there is no separate ENERGY CORE bar.
- All indicators read from existing systems (modifier stack, race events, item slot) through view-model data; the HUD never contains gameplay logic.
- HUD scale and visibility of optional elements go in Options (see next subsection).

### HUD element visibility in Options (independent of the hide button)
- Each mechanics indicator can be **shown or hidden individually in Options**, separately from the show/hide button. Toggles (all default ON): held power-up slot, active effect icons (boost/buffs/debuffs/stuns with timer rings), character passive indicator, Energy Core meter (boost reservoir). Also toggles for standings list, place/lap counter, and the per-entry "racer holds an item" marker.
- **Visibility rule:** an element is drawn only if `bHudVisible` (button toggle) is true AND that element's Options toggle is ON. The button never changes the Options toggles, and the Options toggles never change the button state. Hiding an element in Options hides it even when the HUD is shown with the button.
- Settings are **per local player** and saved with the player's settings/profile (same storage as the FOV option). Changes apply immediately, with live preview if Options is opened from the pause menu.
- Hiding an indicator only hides its display. The underlying mechanic (item slot, effects, passive, meters) keeps working normally. Exception to avoid confusion: if the item slot is hidden, the item pickup/use audio cue still plays.
- Implement as a data-driven list of HUD elements (`EHudElement` enum + settings struct), so adding a new indicator later means adding one enum value and one Options toggle entry.

### Show / hide HUD (button toggle)
- The player can **show or hide the HUD with a button press** at any time during a race (default binding: a spare gamepad button, e.g. D-pad Up or a stick click, plus a keyboard key; remappable in Options via Enhanced Input).
- Toggle is **per local player**: in split-screen each player hides/shows only their own HUD.
- Hiding removes all HUD elements (standings, place/lap, item slot, effect and passive indicators, meters). Gameplay is unaffected, and critical feedback that is part of the game feel (speed lines, camera effects, audio cues for item pickup/use) keeps working.
- Optional "minimal" state (data setting, off by default): hides everything except the held item slot. If implemented, the button cycles Full -> Hidden (-> Minimal).
- State is remembered between races and saved with the player's settings. The HUD is automatically shown again in menus, results and when the race ends.
- Implementation: a `bHudVisible` flag in the local player's settings/profile, driven by an Input Action; the HUD widget only listens to this flag and animates fade in/out (no gameplay logic).

## Options > Controls (view and remap buttons)
- The Options menu has a **Controls** screen where the player can **see every mapped button** for every action, for both gamepad and keyboard, and **change (remap) them**.
- Actions listed (grouped): driving (accelerate, brake/reverse, steer, drift, boost), items (use item, aim forward/back), camera (look back, camera reset), HUD (show/hide HUD), on-foot controls for Adventure hub (move, run, camera, interact), and system (pause, menu navigation/confirm/back).
- Each row shows the action name and its current binding as a **button glyph**. Glyphs match the active device (Xbox, PlayStation, generic gamepad, keyboard/mouse) and update when the player switches device.
- Remapping: select an action, press "Rebind", press the new button/key. Cancel with a dedicated key. Detect **conflicts** (same input used by another action in the same context) and let the player swap or cancel. Menu navigation and the pause button cannot be left unbound (always keep a way to open pause and navigate menus).
- **Reset to defaults** per device and per whole screen. Show which bindings differ from default.
- Gamepad-first: the Controls screen itself must be fully operable with a gamepad.
- Bindings are **per local player** (local multiplayer players can have different layouts) and saved in the player profile / settings, same storage as FOV and HUD options.
- Also available in this screen (optional, small): stick/trigger deadzone and steering sensitivity, vibration (rumble) intensity or on/off, and invert look for the on-foot camera.
- Implementation: Enhanced Input with player-mappable key settings (check the exact API available in UE 5.7 before coding), a data-driven list of mappable actions (name, category, display text, default keys), and a UMG row widget that reads the current mapping. Adding a new action later = one data entry, no UI rewrite.
- Default layout is shown on a simple read-only "controls overview" the player can open from Options or the pause menu.

## Item boxes and power-ups (Crash Team Racing style)
Item boxes are floating boxes placed on the track. The REAL power-ups do not exist yet: build the whole system with EMPTY placeholder items that are filled in later through data assets only.

### Item boxes (`AItemBox`)
- Placed in **rows across the track width, in turn a row of three and a row of two** (developer decision: more boxes; 10 rows a lap on both tracks, placed by `Scripts/place_track_content.py`; it was 6 clusters of 3), never in the first seconds after the start line. Avoid placing them right at a jump/landing or in a tight corner exit.
- A box floats (hover height), slowly rotates and bobs, and has a clear glow/colour so it reads from far away. Placeholder look: simple cube.
- Driving through a box collects it: the box breaks (VFX + sound + short "pop" feedback) and **respawns after 1.5 s** (developer decision, was 5 s; `URaceTuningData::ItemBoxRespawnTime`). Boxes respawn for everybody independently of who took them.
- **A car that holds an unused item KEEPS it** (developer decision, 2026-12-10; it replaces the earlier rule that a new item from a box replaces the held one). The box still breaks for that car (developer decision); it only gives nothing. `EItemEventType::Replace`, `FItemSlot::ReplaceCount` and the HUD's swap animation are unused now. Computer drivers still line up for boxes while they hold an item (not changed). An item that cannot be used right now (Energy Core with a full meter, Dark Stratus while leading) therefore holds the slot until it can. Every measurement of items and of who gets the boxes in this file is from before this rule.
- AI vehicles collect and use items exactly like players.
- Box clusters are placed in the level via an `AItemBoxCluster` actor (spline-aware or simple 3-box row) so the track designer can drop them quickly. The test track generator already spawns placeholder boxes with the tag `ItemBox`; replace those with `AItemBox`/cluster actors once the class exists.

### Holding and using items
- Single item slot per vehicle. Using the item empties the slot; a box gives nothing to a car that still holds an item. Use button fires the item (optionally forward/backward aiming with stick direction, like CTR). Show the held item in the HUD slot with a short roulette/shuffle animation on pickup.
- Item logic is built on the shared modifier/status-effect system and the race events (see passives), so items and passives never conflict silently.

### Loot table (data-driven, position-aware)
- `UItemDefinition` (DataAsset): id, display name, icon, rarity weight, `UItemEffect` class (empty for now), min/max rank allowed.
- `UItemLootTable` (DataAsset): weighted entries per rank band (e.g. 1st, 2nd-3rd, 4th-6th, 7th-8th). Trailing players get stronger/more helpful items, leaders get weaker ones (comeback pressure). Keep this mild because the passives already help trailing cars; make the bias adjustable.
- (Replaced: the table now holds the developer's seven box items, see "Power-ups".) **At first the table contained ONE placeholder item `Empty`** (no effect, shows a placeholder icon and a log/debug message "Used Empty item"). This lets the full loop work: collect box -> roulette -> HUD slot -> use -> slot clears.
- Adding a real power-up later must need only: a new `UItemDefinition` asset, a new `UItemEffect` subclass, and an entry in the loot table. No changes to boxes, HUD or vehicle code.

### Debug
- Dev setting to force a specific item from the box, and to disable the position bias.
- Console command to give the local player any item.

## Power-ups (developer design; built, values to tune)
The developer's own items (eight at first, then Dark Stratus and Timeless Speed) replace the `Empty` placeholder in the loot table (`DA_Item_Empty` still exists, unused). Assets `/Game/Data/Items/DA_Item_<Id>` and `DA_ItemLootTable_Default` are written by `Scripts/create_item_assets.py` (ask before running it: it writes assets). Nothing of this was seen by the developer in a window yet; the looks are placeholders.

| Item (id) | What it does |
|---|---|
| Jet Boost (`JetBoost`) | A boost of its own for 4 s; the meter is not touched. As strong as the normal boost, the two do not add up. |
| Energy Core (`EnergyCell`) | Fills one segment of the meter. Cannot be used when there is no room for a whole segment. In code it is "Energy Cell" because the meter itself is the Energy Core. |
| Shield (`Shield`) | Up to 20 s without loss of control from hits, and +30 % Ram while it lasts. A meteor, a zone or a rival's item ends it (that hit is absorbed); walls and cars do NOT end it. A box never gives it to a car that already has one running. |
| Laser Pulse (`LaserPulse`) | A beam straight ahead, 60 m, 1.5 m tolerance to each side, with aim lines ahead of the car while the item is held. |
| Mine (`Mine`) | Dropped 5 m behind: a red shallow cylinder that stays until the first car drives over it. A box never gives it to the car in last place. |
| Wallmesh (`Wallmesh`) | A hologram wall across the whole track, dropped 8 m behind, with 3 random openings that move. The first car that goes through the wall and not through an opening loses control for 2 s; the wall is gone after that car. |
| Buzznuka (`Buzznuka`) | A homing projectile. It locks only on the nearest car at least 6 m AHEAD along the track (up to 400 m), never on one alongside or behind; it follows the track and steers to the target, and the wall, a Wallmesh, a mine or another car in its way stops it. The chased car has a red X on its back that shrinks as the projectile closes in, and its driver red bands along the screen edges. Fired with no car ahead it flies straight, swaying a little, for at most 3 s (the first bend takes it into the wall). Never from a box for the leader. |
| Dark Stratus (`DarkStratus`) | A comeback item (developer decision): a ball that flies fast (120 m/s) along the middle of the track from the car that fired it up to the leader. Every car it passes loses control for 4 s (developer decision, was 1 s; two turns, keeps 85 % of its speed, half its thrust meanwhile). Nothing on the track stops it. Cannot be used with no car ahead; never from a box for the leader. |
| Timeless Speed (`TimelessSpeed`) | A comeback item (developer decision): every car AHEAD of the user in the race is slowed for 4.5 s (top speed x0.3, acceleration x0.5, 40 % of its speed kept at once; developer decision: the car must nearly stop, it was x0.7 / x0.7 / 80 % and slid on fast; measured 168 -> about 50 km/h; every measurement of this item below is from before) and has no control meanwhile (no spin); the cars behind are spared. To show that the item has hold of them (developer decision), the slowed cars sway left and right across the track by themselves (`SwayAcceleration` 2500 cm/s^2, one swing every `SwayPeriod` 1.5 s, never towards a wall nearer than 3 m; measured about 2.5 to 3 m to each side; applied in the car's physics step, `FAbilityRemoteEffect::SwayTime`). A shield absorbs it. |
| Malware | Not an item from a box: a race type of its own, see below. |

Rules (developer decisions):
- **Item hit** (mine, laser, Buzznuka; `FItemHit`): the car spins around its own axis on the track (2 turns) and is thrown to the side, away from whoever hit it (developer decision: the driver who shot a car ahead ran into it; `SlideSpeed` 1600 cm/s, was 400; the other way when the wall on that side is nearer than `SlideMinRoom` 7 m; measured about 3 to 4 m sideways within a second, 19 Buzznuka hits). While it spins it is easy to push aside and pushes back weakly (`ContactWeight` 0.4 on its Stability and RamPower, modifier source `Item.Hit`; also after a Wallmesh and a Dark Stratus), so a car that still runs into it loses 60 % less speed. It keeps 60 % of its speed and has no control for 3 s; while it spins it has only 20 % of its thrust (`ThrustShare`), so it does not win the speed back before the spin is over (the developer found the recovery too quick without it). A Wallmesh: the same for 2 s. No rolling over the roof.
- **Loot** (weights per band, places 1 / 2-3 / 4-6 / 7-8): Jet Boost 1/2/3/4, Buzznuka 0/1/3/4, Laser Pulse 0/2/3/3, Energy Core 2/2/2/2, Mine 3/3/2/1, Shield 4/3/2/1, Wallmesh 4/3/1/0, Dark Stratus 0/0/1/4, Timeless Speed 0/0/1/3 (developer decision: rarer again, and both only for a car at least 250 m behind the leader along the track, `UItemDefinition::MinGapToLeader`, so not in the pack after the start; `ch.Item.PrintLoot` takes the metres behind the leader as a 4th value; one race, test track, Normal, 2 laps: 4 of 59 pickups, the first at 99 s; same log lines at 30, 60 and 144 FPS). Cars at the back get what is fired ahead or speeds them up, the leaders get defence. `UItemDefinition::CanBeGiven` holds the extra rules (`bNotForLastPlace`, `bNotWhileShielded`, min/max rank). `ch.Item.PrintLoot <place> [cars] [1 = shielded]` prints what a box would give.
- Everything is decided in the fixed physics step. `UItemSystemComponent` (on the race game state) steps the items, the objects left on the track (`FTrackObject`: mines and walls) and the projectiles (`FItemProjectile`) in track coordinates; an effect on ANOTHER car is queued (`FItemUseContext::QueueHitOn`) and applied in that car's own step (`UVehicleAbilityComponent::StepAbility`), where a shield absorbs it. Never from overlap events.
- A new item = one `UItemDefinition` subclass with its values, one `UItemEffect` subclass (`Item/ItemEffects.*`), one entry in `create_item_assets.py`. Placeholder looks: `ATrackObjectActor` (mine, wall, bolt), `ARaceVehicle` (shield plates, aim lines, chase X).
- **Computer drivers** use every item by its own rule (`UItemEffect::IsWorthUsing`; after `URaceTuningData::AIItemUsePatience` they use it anyway), go around mines and aim for an opening of a Wallmesh (`ARaceAIController::UpdateTrapSpots`; `ch.AI.TrapAwareness 0` switches it off). One race each, Normal: mine hits on computer drivers 18 -> 10, passes through an opening 7 -> 24, but wall hits 18 -> 20; the late hits were not tracked down.
- Log lines: `ITEM`, `EFFECT ... control lost for`, `SHIELD`, `OBJECT <Item>#<id> placed by / hit / passed by ... through a hole / set off by a projectile`, `PROJECTILE <Item>#<id> fired by <car> at <car|nothing> ... / hit <car> / hit the wall / stopped by a Wallmesh / set off a mine / ran out of time`. `ch.Item.Force <id>` makes every box give one item. Test notes: `Scripts/run_hover_test.ps1`.
- Checked: forced races of every item and a race with the real loot table give the same race and vehicle log lines at 30, 60 and 144 FPS (the game-thread line `GS_OVERTAKE` is left out: its `rankNow` is read a frame later at 30 FPS; that was so before the items). A targeted Buzznuka hits nearly every time (19 of 19, median flight 0.36 s).
- Not checked: any of the looks in a window; a Wallmesh or mine stopping a projectile; a shield absorbing a projectile or a laser; Easy and Hard with traps; play with a gamepad.

- **Whole races with and without the items** (`Scripts/run_ai_bench.ps1`, labels `items` and `noitems` = `ch.Race.ItemBoxes 0`; 8 cars, 3 laps, 3 seeds, averages; logs `Saved/Logs/AIBench_items_*` / `AIBench_noitems_*`). The times are of the seven computer drivers: the eighth car is the scripted test player, which never uses an item and is last in most races either way.

| | Winner without / with | Last computer driver without / with | First to last without / with | Overtakes | Wall touches |
|---|---|---|---|---|---|
| Test track, Normal | 180.9 / 183.4 s | 186.7 / 189.4 s | 5.7 / 6.0 s | 45 / 55 | 12 / 10 |
| Test track, Hard | 177.6 / 177.8 s | 184.2 / 185.8 s | 6.6 / 8.0 s | 44 / 40 | 29 / 32 |
| Track_Corners, Normal | 163.6 / 163.0 s | 169.2 / 172.6 s | 5.6 / 9.6 s | 62 / 68 | 39 / 65 |
| Track_Corners, Hard | 160.6 / 160.4 s | 165.7 / 170.1 s | 5.1 / 9.7 s | 43 / 65 | 60 / 86 |

  Every car finished all 24 races. Per race, averaged per setting: 22 to 38 item uses and 7 to 12 losses of control from items (about 1 to 1.5 per car in 3 laps; a shield absorbed 1 to 2 a race; none without items). The winner hardly changes (only Normal on the test track is 2.5 s slower, in all three seeds). The last computer driver comes in 1.6 to 4.4 s later and the field is spread wider, on Track_Corners nearly twice as wide: the items do not pull the back of the field up, they stretch it (the loot weights are the developer's; not tuned). Overtakes: more on Track_Corners Hard in all three seeds (45 / 69 / 82 against 47 / 44 / 39), elsewhere inside the spread (Track_Corners Normal 46 to 91 without any change). Wall touches: higher on Track_Corners Normal in all three seeds; on Hard the higher average is one race with 151. Why (a spinning car sliding into the wall is a guess) was not checked. Hard stays ahead of Normal. Two put-backs in one Track_Corners Normal race: two cars stood at 2015 m at the same moment for 6 s; the cause was not looked for. Easy and a race with a human were not measured; trap hits in these races were not counted.

- **Dark Stratus and Timeless Speed** (added after the measurement above; code: `FItemProjectile::bSweep` for the ball, `FAbilityRemoteEffect::SlowTime` for the slow-down; log lines `PROJECTILE DarkStratus#<id> fired by <car> along the track / passed <car> / passed the leader`, `EFFECT <car> slowed for`). Forced races of each give the same log lines at 30, 60 and 144 FPS. A box gave a car in places 7-8 one of the two in about 3 of 10 pickups (weights 0/0/1/4 and 0/0/1/3 then). The same 12 races again with them in the loot table (label `items2`; each of the two is used 1 to 2 times a race): the back of the field did NOT come closer. First to last computer driver, before / with them: test track Normal 6.0 / 9.0 s, Hard 8.0 / 9.0 s, Track_Corners Normal 9.6 / 9.4 s, Hard 9.7 / 7.8 s; the winner on Track_Corners is 2 to 4 s slower (everybody is slowed), wall touches about the same. Three seeds; nothing here says the two items help the last cars, and nothing says they hurt. With Timeless Speed from every box (28 uses in a race) a lap takes 80 s instead of 61 s. **Weights doubled (developer decision: more often for the back; 0/0/2/8 and 0/0/2/6, about 45 % of the boxes of places 7-8), label `items3`:** still no closer; first to last 7.7 / 10.0 / 8.3 / 6.8 s in the same order, and the two items were picked up hardly more often (44 of 451 pickups instead of 36 of 442). **The reason is who gets the boxes, not the weights:** per race the winner picks up 9.1 boxes, second place 6.2, places 3 to 6 about 3 to 5, place 7 2.2 and place 8 1.8 (place 8 is mostly the scripted test player). The cars in front break the boxes and the ones behind find them gone (a box comes back after 5 s for everybody), so the loot table's help for the back hardly reaches it; that also explains why the items stretch the field. **Box respawn 5 s -> 1.5 s (developer decision; `URaceTuningData::ItemBoxRespawnTime`), label `items4`:** place 7 now picks up 4.3 boxes a race (2.2 before), place 8 2.8, the winner 9.8; the two comeback items are used 92 times in the 12 races (40 before) and all items 555 times. In the 10 s after using it a driver gains on average 1.3 places with Timeless Speed (gains in 66 % of uses), 0.25 with Dark Stratus (30 %), 0.36 with Jet Boost, 0.32 with Buzznuka: so Timeless Speed does lift its user, Dark Stratus about as much as a Jet Boost. The field as a whole is NOT closer, it is wider and the race rougher: first to last computer driver 11.7 / 9.4 / 10.7 / 13.3 s (test track Normal / Hard, Track_Corners Normal / Hard), the winner 2 to 6 s slower than without the two items, wall touches on Track_Corners 109 and 128 (65 and 86), 667 losses of control in 12 races. **Timeless Speed spares the cars behind its user (developer decision; `bSpareCarsBehind`), label `items5`:** first to last computer driver 7.9 / 7.1 / 9.0 / 10.1 s, narrower than `items4` in all four settings and about where it was before the two items (6.0 / 8.0 / 9.6 / 9.7 s); 484 losses of control in the 12 races instead of 667; more overtakes (70 / 52 / 76 / 74 a race against 55 / 40 / 68 / 65 before the two items); the winner is still 2 to 6 s slower than before the two items. Its user gains 1.0 place in 10 s (55 % of uses), Dark Stratus 0.5 (40 %). Same log lines at 30, 60 and 144 FPS. So the two items lift whoever uses them and stir the order, but do not make the field tighter than without them. **Dark Stratus 4 s and the sway of Timeless Speed, label `items6`:** the user of a Dark Stratus now gains 0.8 places in 10 s (47 % of uses; 0.5 before), of a Timeless Speed 1.1 (59 %). More overtakes again (85 / 56 / 86 / 88 a race). First to last computer driver 10.0 / 10.9 / 9.8 / 9.2 s: wider on the test track than with the 1 s Stratus (7.9 / 7.1 s), about the same on Track_Corners; the winner is 3 to 8 s slower than before the two items (186.4 / 180.8 / 171.3 / 165.3 s). Same log lines at 30, 60 and 144 FPS. Not tried: boxes every car can take whoever took them before. Computer drivers use both as soon as they have them (no rule for a good moment). Not seen in a window: the ball (a dark violet block for now) and how 4.5 s without control feels to a player.

### Malware race (developer decision: a race type of its own, not part of the standard race)
- Race setup has "Race type": Standard / Malware (`FRaceSessionConfig::RaceType`, `ERaceType`). Adventure levels are standard races. `ch.Race.Malware 1` makes every race a Malware race (Options > Debug).
- The race hands the Malware out `MalwareGiveTime` (10 s) after GO to a random car among the leading and middle places (places 1 to `MalwareMaxRankShare` 75 % of the cars: 1 to 6 of 8). It does not come from a box, so every Malware race has exactly one.
- It passes to the car the carrier touches (any car-car contact of the fixed step, recorded by `UVehicleContactSubsystem::TakeVehiclePairs`), then not again for `MalwarePassCooldown` (1 s). A ghost (car just put back) neither gives nor takes it; a shield does not stop it (not specified by the developer).
- Whoever carries it over the finish line is classified last and takes no place away from the others; a car still carrying it when the race ends is last as well (that path was not run). Decided in `FRaceTrackerSim` (`StepMalware`, `bMalwareLoss`), so standings, the finish place, the HUD and the results agree.
- The carrier has +10 % top speed and +10 % acceleration (`MalwareCarrierSpeedBonus`, `MalwareCarrierAccelerationBonus`; modifier source `Malware`; developer decision, so a carrier left behind can catch somebody). Human and computer drivers alike. `ch.Race.Malware.SpeedBonus` overrides it.
- Shown: a yellow triangle with an exclamation mark above the carrier (placeholder bars, turning), `[!]` in the standings, a HUD line for the carrier, "MALWARE" at the finish and in the results. All values in `URaceTuningData` "Malware".
- **Computer drivers (developer decision: aggressive):** the carrier goes for the nearest car up to `MalwareChaseRange` (30 m) ahead and drives into it instead of around it, boosts to catch it, and slows down (`MalwareBrakeSpeedDrop` 18 km/h below that car, never under `MalwareBrakeMinSpeed` 72 km/h) for a car up to `MalwareBrakeRange` (15 m) behind that is nearer than any car ahead. The others keep `MalwareClearance` (5 m) to the side of the carrier and boost away when it is within `MalwareFleeRange` (25 m) behind them. `UAIDifficultyData` "Malware", the same in every difficulty; `ch.AI.MalwareAwareness 0` switches it off.
- Measured (8 cars, 2 laps, Normal, seeds 0 / 1 / 2): 8, 11 and 15 passes a race, no put-backs; with drivers that do not react 3 (one race); without the speed bonus 7, 11, 10. A carrier alone at the back still holds it for about a minute (55 to 75 s). A first version let the waiting carrier stop on the track (6 put-backs in one race) and braked 54 km/h below the car behind (two back markers fell 400 m behind the field). The scripted test "player" does not chase, so its holds are in these numbers. Same log lines at 30, 60 and 144 FPS; a standard race is unchanged to the line.
- Open: Spark loses his last-place bonus for the last seconds once a finished carrier is ranked last (the last car still driving is then second to last). Hard, Easy, Track_Corners and play in a window were not checked.
- Log lines `MALWARE race`, `MALWARE given to`, `MALWARE passed A -> B`, `FINISH ... (carried the Malware: classified last)`, `RESULT ... malware=1`. Test helpers `ch.Race.Malware.GiveTime`, `ch.Test.MalwareTo <grid slot>`; `ch.Test.AutoSetup` takes a 7th part (1 = Malware).

### Options > Debug (temporary, developer decision)
A screen in Options (not in shipping builds) with switches for testing; each is a console variable the next race reads, lasts until the game is closed and is not saved: Malware in every race (`ch.Race.Malware`), AI reacts to the Malware, test zones on the track (one of each of the nine types, `ch.Test.SpawnZones`; placed by metres of the test track), zone outlines, item from every box (`ch.Item.Force`), AI sees mines and Wallmesh, passives, character stats, AI rubber banding. Code `UDebugOptionsWidget` (`UI/MenuScreens.*`, one table row per switch). Remove it, or move it behind a dev flag, before release.

## Track zones (developer design; built, values to tune)
Zones are hazards and helpers a track designer places on the road. A zone is an `ATrackZone` actor on the map that points at a zone TYPE (`UTrackZoneDefinition`, assets `/Game/Data/Zones/DA_Zone_<Type>`, values written by `Scripts/create_zone_assets.py`). **On both tracks (developer decision), placed by `Scripts/place_track_content.py`** (it removes every item box row and zone on the map and places new ones along the race line; ask before running it, it overwrites the maps; `Scripts/generate_test_track.py` and `create_track_corners.py` would undo it): Turbo Hubs as boost pads (4 on the test track, 2 on Track_Corners; none within 300 m before a tight corner: one 70 m before the hairpin gave 5.3 wall touches per pass), two Magnetoniums 15 m apart at the right wall (254 / 268 m and 236 / 250 m), one Dust Vortex in the middle of a straight (2720 m and 1610 m). Stronger values (developer: the zones were hardly felt): Magnetonium radius 30 m, pull 7000 cm/s^2 at its centre falling to 0 at the edge, sideways only (with 9000 and a share along the track cars were held at the wall: 335 put-backs in 6 races on Track_Corners); Dust Vortex pull 3500, eye 6 m, turning bars as its look; the Magnetonium's look (placeholder, `ATrackZone`): a dark disc as wide as its reach, a 9 m block where the magnet stands and rows of arrowheads on the road that point at the magnet and slide towards it (seen in a window standing still, two test magnets; the placed ones and the motion at speed were not looked at); Turbo Hub acceleration x3, top speed x1.3 for 3 s. Measured (`zones2`, 8 cars, 3 laps, 3 seeds, averages, seven computer drivers; winner / last / wall touches / overtakes): test track Normal 184.8 / 191.5 s / 77 / 78, Hard 178.3 / 187.9 s / 52 / 86; Track_Corners Normal 166.6 / 180.2 s / 205 / 98, Hard 165.9 / 173.9 s / 136 / 95; every car finished, 3 put-backs in 12 races. Against `items6` (winner 186.4 / 180.8 / 171.3 / 165.3 s): Hard's winner is unchanged on Track_Corners, Normal's is about 5 s faster there, so **Normal is only 0.7 s behind Hard on Track_Corners now** (one Normal seed, 163.7 s, beat every Hard seed); open, the developer wants Normal clearly below Hard. Track_Corners Normal is also rougher (205 wall touches against 115, the hairpin 243 against 107 in three races). Which of zones, boxes and passives does either was not separated. Average place over the 12 races, `items6` -> `zones2`: Sulgwen 4.7 -> 2.3, Spark 2.9 -> 5.0, Wilqis 3.1 -> 2.8, the others within 0.7: Sulgwen's stronger chain may be too much (same driver and grid slot in both). Spark's bonus was on only about 28 times in the 12 races (the scripted test player is usually last), so how strong it is in a race is not measured (the developer played it and finds it fine, as the stat levels of Veyro and Rokka).

**After that (2026-12-10): the stronger Timeless Speed, and Normal softened (developer decisions).** With the Timeless Speed that nearly stops a car, the winner's time is no measure of a difficulty any more: Track_Corners Hard 181.1 / 180.3 / 168.7 s in three seeds (13 to 28 cars slowed a race), Normal 169.6 / 165.4 / 186.3 s; a leader that is hit several times loses 10 to 15 s. Compare difficulties WITHOUT items (`ch.Race.ItemBoxes 0`; zones and passives stay): Track_Corners Hard 156.7 s (155.6 to 157.6), Normal 164.9 s (163.0 to 165.9), so Normal was 8 s behind Hard in its driving all along and the 0.7 s above came from the items hitting Hard's leaders. Normal softened anyway as the developer asked: `TopSpeedFactor` 0.99 (1.0), `CornerAcceleration` 3100 (3800): winner 166.1 s (165.8 to 166.4), last 170.9 s, 49 wall touches a race instead of 74; `CornerAcceleration` 3100 alone gave 164.2 s (160.8 to 167.8), inside the spread. Measured with the console overrides, three seeds, Track_Corners only; not run again from the asset, not on the test track. Sulgwen's average place in six races with items after the change: 3.7 (Wilqis 2.0).

**Whole races with everything of 2026-12-10 together (label `all1`: softer Normal, Sulgwen halfway, Timeless Speed that nearly stops, comeback items rarer and only 250 m behind the leader, item hit thrown aside; 8 cars, 3 laps, 3 seeds, averages, seven computer drivers):**

| | Winner | Last | First to last | Wall touches | Overtakes |
|---|---|---|---|---|---|
| Test track, Normal | 181.0 s | 189.7 s | 8.7 s | 24 | 61 |
| Test track, Hard | 174.4 s | 183.4 s | 9.0 s | 42 | 62 |
| Track_Corners, Normal | 168.1 s | 175.9 s | 7.8 s | 80 | 62 |
| Track_Corners, Hard | 161.7 s | 174.0 s | 12.3 s | 117 | 87 |

Every car finished, 4 put-backs in 12 races. Normal is 6.6 s behind Hard on the test track and 6.4 s on Track_Corners. Wall touches are far below `zones2` (77 / 52 / 205 / 136), on Track_Corners Normal back under the level before the zones; which change did it was not separated (softer Normal, fewer comeback items and the throw aside all came in between). Timeless Speed was used 10 times and Dark Stratus 24 times in the 12 races (92 together in `items4`); the winner was slowed in 4 of the 12 races, and those are the slow ones (183.5, 175.4, 169.7 s; one winner slowed once still won in 156.4 s), so a leader caught by it still loses about 10 s, it just happens far less often. Average place of the seven computer drivers: 3.6 to 4.7, no character stands out (Sulgwen 3.6, Wilqis 4.3, Spark 3.6). 399 losses of control from items and zones in the 12 races. Three seeds; one race says little. A computer driver steering away is pulled 2 to 3 m off its line by the magnets (measured at pull 6000, radius 22 m; not measured again at the final values). Same race and vehicle log lines at 30, 60 and 144 FPS (test track with the default grid at the first values; Track_Corners with seven Rokkas at the final ones). Not seen in a window: any of it. Tests spawn them with `ch.Test.SpawnZones`.

| Zone | What it does |
|---|---|
| Meteor Cluster | Area about 10 x 10 m, or from wall to wall. Meteors hit the floor at announced spots (a growing red marker). A hit car reacts as to a strong hit (short loss of control and speed) and loses 1 Energy Core segment. There is no damage system. |
| Spectral Tower | A car driving through sets off a wave: every OTHER car gets a short burst of acceleration. The car that set it off gets nothing. |
| Magnetonium | A magnetic rock pulls cars towards it, sideways only; the driver has to correct. On the tracks it stands AT THE WALL, so it pulls into the wall. |
| Energy Dock | Driving through refills one segment (once per car, then a cooldown). |
| Dust Vortex | Slows the car and pulls it to the centre; in the eye (6 m radius) the car loses control for 3 s, spins two turns and loses 30 % of its speed. The normal boost powers through it (a boosting car is not slowed); there is no special button and no extra cost. |
| Turbo Hub | Strong acceleration for a few seconds and a slightly higher top speed. |
| Gravity Abyss | Takes ALL the boost in the meter. A car with an empty meter is briefly slowed and unsettled instead. |
| Warp Gate | The car comes out about 10 m further along the track, speed kept, aligned with the track. |
| Arrows Pad | Pushes the car the way the arrows (the actor's forward direction) point. |

Rules:
- A zone's effect is decided in each car's own fixed physics step (`UVehicleZoneComponent`), from the zone table the race builds once (`FTrackZoneTable`). Never from overlap events. Humans and computer drivers are treated alike.
- Effects go through the systems that exist: modifier stack, Energy Core, control loss. Anything that depends on other cars or on time (tower wave, meteors) reads the race state after the previous step.
- A new zone type = one enum value, one case in `UVehicleZoneComponent::StepZones`, one asset. Every number lives in the definition asset.
- Computer drivers know the zones (built in the second AI pass): a driver goes around harmful zones when it can get there in time with room to the wall, lines up for helpful ones near its line, moves away from a pull it cannot avoid and boosts through a dust vortex. How early it notices a zone and how far it moves are per difficulty (`UAIDifficultyData::ZoneLookAheadTime`, `ZoneMaxSidestep`); `ch.AI.ZoneAwareness 0` switches it off.

## Terrain: fast and slow ground (developer design, 2026-12-10; built on the new track Track_Terrain, values to tune)
A hovercar rides on the air it pushes down. Firm ground holds that air and the car drives well; liquid or loose ground soaks the air up and takes the car's lift and push: the car sinks a little towards the ground and is slowed, with an effect of the surface.
- **Normal ground (full speed):** asphalt, compact earth, metal, the see-through space track, ice (because it is flat).
- **Slowing ground:** mud (visible splashing), water (bigger splashing and waves at the car's sides), grass (the grass is seen blown where the car passes), snow (the car leaves tracks).
- It is for a player who strays off the main track: the main track is the fast ground.
- **Where (developer decision):** a NEW test track is made for it (the two tracks we have stay as they are): the road has widenings of slow ground beside it, wider in some places and narrower in others, in place of the walls; in some places there are still walls.
- **Answered by the developer (2026-12-10):** the values below as first values; a running boost takes the slowing away completely; ice drives like the road, no sliding; the other track elements (rise, jump, bridge, tunnel, cliff) come later in a plan of their own.

**Built (plan approved by the developer):**

| Surface | Top speed | Acceleration | Sinks | Measured at 170 km/h top speed |
|---|---|---|---|---|
| Grass | x0.75 | x0.85 | 10 cm | 127.5 km/h |
| Snow | x0.70 | x0.80 | 15 cm | 119.0 km/h |
| Mud | x0.60 | x0.70 | 20 cm | 102.0 km/h |
| Water | x0.50 | x0.60 | 25 cm | 85.0 km/h |

- **Surfaces are data:** `UTrackSurfaceDefinition` (`Race/TrackSurfaceDefinition.h`), assets `/Game/Data/Surfaces/DA_Surface_<Grass|Snow|Mud|Water>` and the ground's placeholder materials `/Game/VFX/Surfaces/MI_Surface_<Name>`, written by `Scripts/create_surface_assets.py`. `BoostCancelShare` 1 = a boosting car (normal boost or a free boost) is not slowed. The road is the fast ground and has no definition.
- **The track knows where the slow ground is:** `ATrackSplineActor::Strips` (`FTrackStripSpan`: from / to along the spline, side, width, taper, surface) is baked into the track table per point and side (`FTrackSplineTable::SetStrips`, `GetStripWidth`, `GetEdgeHalfWidth`, `GetSurfaceAt`). **`GetHalfWidth()` is the ROAD's half width** (since the track elements: the road's default width, `GetHalfWidthAt(Distance)` at a place); the wall stands at `GetEdgeHalfWidth` (road + strip on that side). A track without strips answers exactly as before and the car's surface step does nothing there (both older tracks give the same log lines as before, to the line).
- **The car** (`UHoverMovementComponent::StepSurface`, in its fixed physics step, from the race view of the previous step): on a strip its top speed and acceleration are multiplied through the modifier stack (source `Surface`) and its ride height is lowered by the surface's sink depth; both come on and go off over `UVehicleTuningData::SurfaceBlendTime` (0.3 s). The car comes down to the lower top speed in about 2 s (`OverspeedDrag`). Same for human and computer drivers. `ch.Vehicle.Terrain 0` switches it off; log lines `SURFACE in / out <car> t= <surface> kmh=`; the dev boost bar shows `GROUND <surface> nn%`.
- **Off the track** is past the wall at the strip's outer edge plus the margin (`FTrackRecovery`), so a car on slow ground is never put back for being there.
- **Track_Terrain** (`Scripts/create_track_terrain.py`; map `/Game/Maps/Track_Terrain`, `DA_Track_Terrain`; 24 m road, 2373 m, a computer driver's lap about 54 s, flat): grass 16 m on both sides of the start straight, on the right going on around the inside of the first corner (a short cut that costs speed); mud 6 m on the left; water 12 m on the right; snow 10 m on the left; walls at the road elsewhere. A strip widens and narrows over about 7 times its width (the wall closes in at about 8 degrees; at 17 to 20 degrees a car on the strip hit it hard at the strip's end). It is listed in `Config/DefaultGame.ini` (Tracks), so track select offers it (developer decision; the menu itself was not opened to check). `generate_test_track.py` got `BUILD_WALLS` (default as before).
- **Placeholder look** (`UVehicleSurfaceLookComponent`, on every car, game thread, display only; it does not tick on a track without strips): the car visibly rides lower; blocks in a darker shade of the ground are thrown up behind it (amount, height and size per surface: grass little, mud more, water most); snow gets flat dark marks that stay 4 s. Seen in one window screenshot per surface (the marks in the snow and the blocks on grass are faint). The real effects (splashes, waves, grass blown flat) are still to come; the frame cost was not measured.
- **Computer drivers** keep to the road: their line and their wall limits use the road's half width, so they treat the road edge as the wall. They do not look for a short cut over slow ground. Pushed onto a strip they come back by themselves (seven Glicks: two cars on a strip, back on the road after 1 to 2 s; a race with the scripted player driving on the strips: five visits by computer drivers, all finished, no put-backs). No rule of their own was needed.
- **Checked:** speeds on each surface as in the table (one car alone, autopilot on the strip, passives off, 60 FPS); a boost on water takes the car from 85 to about 200 km/h in 2 s; no touch of the floor at 25 cm of sink; the same race and vehicle log lines at 30, 60 and 144 FPS for a car driving on grass and water with a boost, and for the default grid of 8 (which never touched slow ground); 8 cars, Normal, 2 laps: all finished in 108 to 113 s, no put-backs, 12 wall touches. Test helpers: `ch.Test.AutopilotLateral <cm>` (the scripted autopilot drives beside the track line, on the slow ground where there is some), `ch.Test.AutopilotBoostAt / AutopilotBoostFor`.
- **Known limits (not fixed):** items and abilities still take the road edge for the wall on a strip: a Wallmesh covers only the road, a projectile or the laser "hits the wall" at the road edge, a throw aside (item hit, Glick) counts its room to the road edge, a mine is placed on the road only (trail pieces were not looked at). Item boxes and zones are on the road only (no zones on this track). A car on a strip is therefore out of reach of a Buzznuka or a laser and can drive around a Wallmesh; and with a boost the grass inside the first corner costs nothing (that the short cut costs speed without a boost is the intent, the lap was not timed). Hard, one race (8 cars, 2 laps): all finished in 105.5 to 111.7 s, no put-backs, no car on slow ground, 9 wall touches. Mud and snow speeds and the races with cars on strips were run at 60 FPS only. Not checked: Easy, split-screen, play with a gamepad (no human has driven it), a whole-race bench on this track.

## The twelve level tracks (developer design, 2026-12-10; NOT built)
The Adventure levels need **12 tracks, each harder than the one before**.

Track elements (the kit the tracks are made of): a wide open area; a wide open area with a huge rock in the middle or at a third of its width; a rise; a downhill; a sharp corner; a narrow track; a bridge or a sudden narrowing; a straight; several corners in a row; a tunnel; tracks crossing over / under each other; a jump over a chasm; a cliff on one side; a water crossing; platforms a car can fall off; a wavy road; a concave road (rounded like the inside of a pipe); and combinations of these.

Order of difficulty:
- **First tracks:** wide, gentle corners, a little slow ground here and there.
- **Then:** still wide and gentle, more slow ground, plus the odd more dangerous element.
- **Then:** gentle tracks with an occasional harder corner and a cliff.
- **Later:** chasms, narrowings and jumps come in.
- **Last tracks:** frequent sharp corners and several dangerous elements.
- Elements the developer did not place in this order (a wavy road, for example) are put where they fit, by Claude's judgement.

Approved by the developer (2026-12-10), as proposed by Claude: (1) order of work: terrain and the rule for a fall on ONE new test track that has every element of the kit (it is also the terrain test track); then computer drivers and the race tracker on that track until they drive it cleanly; then the twelve tracks from one builder script that assembles a track from the kit, easiest first, tied to the 12 Adventure levels. (2) A lap of about 45 to 60 s, as the two tracks we have. (3) A jump over a chasm: a ramp with a Turbo Hub before it on the earlier tracks, only the ramp on the last ones. (4) Each track has its own theme from the start, shown by the colour of the ground (the theme decides which slow ground the track has). (5) A car that falls is put back on the track quickly (about 1 s instead of the 3 s off-track rule), with no penalty but the lost time. (6) The abilities' looks come before the plan for the tracks. This is not approval to build: the written plan is still owed.

**Track elements: modular kit (plan approved by the developer with these decisions, 2026-12-11).** A track is described as a list of pieces (length, shape, road width, what is on each side: wall, slow ground, open edge); one builder script makes the map from the list and the race reads the same description. A new element = one new kind of piece; a new track = one new list. Real models later get one set of parts per kind of piece, with the same joints. Everything is built on a new test map `Track_Elements`; the three tracks we have are not touched. Steps, with the developer's look after each: (1) road width and kind of edge along the track; (2) the rule for a fall; (3) the elements without height (wide open area, open area with a huge rock, narrow road, bridge or sudden narrowing, cliff on one side, platform a car can fall off, water crossing); (4) the elements with height (rise, downhill, wavy road, concave road, tunnel, jump over a chasm); (5) tracks crossing over and under; (6) computer drivers on all of them. Developer decisions:
- **Jump over a chasm:** a ramp with a Turbo Hub; a smaller chasm, where possible, a ramp alone. (This replaces "hub on the earlier tracks, only the ramp on the last ones".)
- **Fall:** the car is put back far enough before the chasm to take a run-up; a car that fell SIDEWAYS off a cliff is put back level with where it fell, on the road. About 1 s, no penalty but the lost time (approved earlier).
- **Water is never deep:** a hovercar drives on the surface of water and is only slowed, by the terrain rules. There can be puddles that reach to the middle of the road, so the player goes around them on the road or straight through. (So no car ever falls into water, and slow ground can also lie ON the road, which the strips beside the road cannot hold yet.)
- **A thrown car may fall:** Glick's pulse and the like may throw a car off the track.
- **Order:** the elements without height first.

**Step 1, built (road width and kind of edge along the track; not committed, not driven by a human):**
- `ATrackSplineActor::Widths` (`FTrackWidthSpan`: from / to, half width, taper) and `OpenEdges` (`FTrackOpenEdgeSpan`: from / to, side) are baked into the track table per point: `FTrackSplineTable::GetHalfWidthAt(Distance)`, `GetNarrowestHalfWidth(Distance, Length)`, `IsEdgeOpen(Distance, bRightSide)`. `GetHalfWidth()` stays the track's ONE default width; a track without width data answers exactly as before (all five comparison runs on the three older tracks, one of them driving on the slow ground, give the same log lines as before, to the line).
- Everything that asked for the road's width now asks for it at a place: mine, Wallmesh (as wide as the road where it is dropped), projectiles and the laser, the throws aside, Freya's clones, the sway of Timeless Speed, wall-to-wall zones, the off-track rule and the put-back lanes (the lanes use the width where the CAR is, not at the spot 5 m behind where it is put back: to fix with step 2, whose run-up puts the car much further back). Computer drivers take the road as wide as its narrowest place within `WidthLookAheadTime` (1.5 s, `RaceAIController.cpp`) ahead, so they are in the middle before a narrowing.
- An open edge only has no wall for now: nothing in the race reads `IsEdgeOpen` yet (the builder script does). A car that drives off it falls and is put back by the old off-track rule (2 to 3 s) until step 2. Computer drivers treat the open edge as a wall they keep `WallMargin` from; nobody drove off it in a test.
- **Track_Elements** (`Scripts/create_track_elements.py`; `/Game/Maps/Track_Elements`, `DA_Track_Elements`; the layout of Track_Terrain; NOT in track select): a bridge 12 m wide at 390 to 560 m, an open area 48 m wide at 1100 to 1400 m, no wall on the left at 1790 to 2130 m, grass 8 m on the left at 650 to 900 m. The script builds the road itself (`generate_test_track.py` got `BUILD_ROAD`, default as before).
- Checked: 8 cars, 2 laps, Normal: all finished in 110.7 to 117.4 s, no put-backs, 16 wall touches; Hard: 103.8 to 117.8 s, no put-backs, 28 wall touches; same race and vehicle log lines at 30, 60 and 144 FPS (Normal). The race reads the widths: the test autopilot asked to drive 20 m right of the line is held about 3 m from the line on the bridge and drives at 20 m in the open area, with no put-back there and both laps counted (it touches the wall 3 times a lap where the road narrows, the autopilot hugging the edge). Seen in one window screenshot each: the open area and the open edge; the bridge's screenshot does not show clearly how narrow it is. Not checked: a car driving off the open edge, items and abilities on the narrow and the wide part (a Wallmesh on the bridge, a projectile in the open area), Easy, any play. No item box row is on the bridge (a row is 14 m wide, the bridge 12 m: the box placing does not know the width yet).

Of this only the terrain exists (Track_Terrain, see above); the other tracks are flat-walled roads from generator scripts. It still needs a rule for a car that falls (off a platform or into a chasm; never into water, which only slows), tracks that cross over each other in the race tracker, and computer drivers that can drive open areas, jumps and unwalled edges. Write a plan and wait for approval before building.

## Energy Core and active abilities (the abilities are Phase 3)
- The Energy Core is the shared reservoir of boost fluid: ONE meter for both boost and the active ability, not a separate resource or a second bar. Its rules are in "Energy Core: boost and active abilities" and "Energy Core: boost loss on impact". The reservoir, its segments, hold-to-boost and the ability button (which spends one segment) already exist from Phase 1.
- What is left for Phase 3 is the ABILITIES themselves. Designed so far: see "Active abilities (PC version)". Keep an `IActiveAbility` interface so abilities can be added per character without refactoring; do not invent abilities that are not listed.

## Menus and game flow
All menus are UMG (Common UI plugin recommended for gamepad focus/navigation), fully usable with a gamepad, with clear focus highlight. Phase 1 menus are functional and grey; polish later.

### Main menu (start of the game)
1. **Single Race**
2. **Adventure Mode**
3. **Options**
4. **Exit Game** (confirmation dialog, then quit)

Options is also reachable from the pause menu (camera/FOV, controls view and remapping, HUD element toggles, audio, graphics). See the Camera section for the FOV option.

### Single Race (setup flow with options)
Flow: Race setup -> Character select -> Track select -> Race -> Results.
- **Players:** vs Computer AI (1 human) or local multiplayer with 2-4 humans (split-screen). Remaining grid slots are filled by AI.
- **Character select:** each human picks a character (8 characters, preview, stat bars/passive description read from `UCharacterDefinition`). Characters are unique per race by default (a character picked by one racer is not available to another).
- **Number of rivals / grid size:** **8 players maximum in total** (humans + AI), confirmed by the developer. With 1 human the player can choose 0-7 rivals, with 2 humans 0-6, with 3 humans 0-5, with 4 humans 0-4. The limit lives in one constant/data setting `MaxGridSize = 8` used by menu, race setup, grid spawning (8 `PlayerStart` slots) and AI. AI characters are random or chosen from the remaining characters (unique per race, so 8 characters always fit 8 slots).
- **Track select:** list is driven by `UTrackDefinition` data assets (name, preview image, map, lap count default). Only the test track exists for now.
- **Extra options (confirmed):** lap count, AI difficulty (data-driven parameter sets), item boxes on/off.
- Then Race, then Results (positions, times), with Restart / Change setup / Main menu.
- The setup is stored in one struct (`FRaceSessionConfig`) held by a GameInstance subsystem (`UGameFlowSubsystem`), so Single Race and Adventure Mode start races the same way.

### Adventure Mode
Singleplayer only.
1. **Start:** the Adventure menu offers **Start new** and **Load** (3 save slots; starting new in an occupied slot asks for confirmation). NO character selection. The player character is fixed: **Spark (blue)**, and Adventure Mode is Spark's story/adventure. Spark's hovercar and Spark's passive are used in every Adventure race. A new adventure begins with an **intro cinematic placeholder** (skippable, played only the first time), implemented so a real video can be dropped in later.
2. **Hub map (developer decision: 3 open-space sections, each closed by a gate):** Spark walks/runs on foot (third-person on-foot controller: move, run, camera, interact; gamepad first). Placeholder on-foot body (blue capsule or simple mesh) is fine until the real Spark model exists. The player character is a data reference (`UAdventureCampaignDefinition::PlayerCharacter` = Spark's `UCharacterDefinition`), not hard-coded, so another character's story could be added later.
3. **Sections and portals:** the hub has **3 sections with 4 portals each (12 levels)**; both counts are data-driven (`UAdventureCampaignDefinition::Sections`). Each portal is one race level. Portal actor: `AAdventurePortal` (overlap + interact prompt). Difficulty rises through the campaign (3 to 7 rivals, Easy to Hard).
   - **Progression:** only the first portal is open at the start. Inside a section the portals open one after the other: level N+1 opens only after the player **wins level N (finishes 1st place)**. Locked portals are visually locked and show a hint when approached. Finishing 2nd or lower does not unlock the next level; the player can retry.
   - **Gates:** the gate to the next section opens when **all 4 levels of the current section are won**. Entering a new section for the first time plays that section's own **cinematic placeholder** (skippable).
   - Progress is saved (`USaveGame`, 3 slots) and restored on load.
4. **Entering a portal:** plays a **placeholder cinematic** (a "Cinematic placeholder: Level N" screen, skippable) designed for a real video to be inserted later (Media Framework: media player + media source/texture, referenced per level in data; falls back to the placeholder if no video is assigned). Then the race loads using that level's configuration.
5. **After the race:** results screen. If the player won: unlock next portal (short unlock feedback in the hub) and return to the hub. If not: Retry / Return to hub.
- Rivals in Adventure races are chosen per level in data (specific characters or random from the other seven, never Spark).
- Per-level data: `UAdventureLevelDefinition` (portal id, display name, track, lap count, number of rivals, AI difficulty, optional fixed rivals, intro video asset reference). The order of sections and levels is their order in the campaign asset, and the unlock requirement is always "win the level before". Adding or reordering levels must need only data asset changes. Progress is saved by portal id.
- State and rules live in `UAdventureSubsystem` (GameInstance subsystem): save slots, what is won and open, starting a level's race, and the unlock on `OnRaceFinished`.
- Debug: `ch.Adventure.UnlockAll 1` opens every portal and gate; `ch.Adventure.Reset` forgets the active game's progress.

### Architecture notes
- Separate maps: `MainMenu`, `AdventureHub`, and one map per track. Use a GameInstance subsystem for session config, save data and level flow; do not put this state in actors that die on level change.
- Menus never hard-code characters/tracks/levels; they read data assets.
- Race results are reported through a single `OnRaceFinished(ResultData)` event consumed by Single Race (results screen) and Adventure Mode (unlock logic).

## Rendering rules (UE 5.7)
- Lumen Lite is a 5.8 feature, so NOT available. Use Lumen with reduced quality settings, or simple/baked lighting where possible. Provide scalability presets.
- MegaLights: check its status in 5.7 (it may still be beta/experimental). Do not rely on it for core visuals until verified in a test scene.
- Split-screen (2-4 players): cheapest rendering path. Reduce or disable GI, lower resolution scale, lighter post-process, fewer particles. Separate scalability presets per player count.
- Speed lines and motion effects must be cheap (Niagara or a simple post-process material); budget per viewport.
- No Experimental features for core gameplay or tracks. Tracks use spline meshes/modular kits and Landscape or static geometry.
- Profile (stat unit, Unreal Insights) after every visual feature. Target 60 FPS on mid-range PC, in 1-player and in split-screen.
- **No volumetric clouds on a track.** The `VolumetricCloud` actor that TestTrack had cost about 6.8 ms a frame on the developer's GTX 970 at every quality level, and once per viewport in split-screen (2 players 19.9 ms with it, 9.4 ms without); it was removed from the map (2026-12-08).
- Measured on the GTX 970 after that (1080p window, Auto resolution, 8 cars, frame time over 20 s of a race; how to run it is in the comments of `Scripts/run_hover_test.ps1`, `ch.Test.FrameStats`): one player on TestTrack / Track_Corners: Epic 25.1 / 24.9 ms, High 14.8 / 14.5 ms, Medium 10.8 / 10.5 ms, Low 5.9 / 5.6 ms; split-screen at High with its presets: 2 players 9.4 / 9.1 ms, 4 players 12.3 / 12.1 ms. So High (the first-run quality) holds 60 FPS, Epic does not (about 40 FPS: Lumen at Epic and TSR, 8.5 ms at Epic and 4.7 ms at High; TAA would be about 0.5 ms with a softer picture, not used for one player). Two Epic runs on TestTrack once gave 114 ms a frame and three later ones did not; the cause was not found.

## Architecture rules
1. `ARaceVehicle` does not know if a human or an AI drives it. Control comes through a small input struct (throttle, brake, steer, drift, boost, use item). PlayerController and AIController write into it.
2. Replication-ready: use GameMode / GameState / PlayerState properly; race state (laps, checkpoints, positions) lives in GameState/PlayerState. Do NOT implement networking now.
3. Race logic: spline checkpoints, lap counting, live ranking, results.
4. AI recovery (built): a computer driver with no progress along the track for `RecoveryNoProgressTime` (6 s, backing off did not free it), or off the track / upside down for `RecoveryOffTrackTime` (2 s), is put back on the track `RecoveryBackDistance` (5 m) behind the last place where it was making progress (never further on), in a lane without another car (else it waits), aligned with the track at `RecoverySpeedKmh` (40). Values in `UAIDifficultyData` "Recovery"; code `Race/TrackRecovery.*` (`FTrackRecovery`, shared with human drivers), the move happens in the car's physics step (`IVehicleStepInputSource::TakeRespawn`). Log `AI_RESPAWN`, `respawns=` in `AI_LAP`; test helper `ch.Test.StrandAIAt`. **Ghost after a put-back (built, developer decision):** a car put back on the track (computer or human driver) passes through other cars for `RespawnGhostTime` (2 s, `URaceTuningData` "Recovery"), and longer while it still overlaps one, so nobody rams it while it is slow; walls and the ground stop it as always, and zones, items and other drivers' abilities still reach it. It blinks meanwhile and earns no tight-overtake boost. `UVehicleContactSubsystem` switches the car-car contact pairs of a ghost off in the solver (`FContactPairModifier::Disable`), in the fixed step. Log `GHOST on/off`; test helper `ch.Test.StartGhostTime`. Warp Gate, Spark's teleport and Wilqis's swap do not make a ghost. **Human drivers (built, developer decisions):** holding the reset button (`IA_Reset`: D-pad Down / Backspace, remappable) for `PlayerResetHoldTime` (1 s) puts the car back by the same rule, one put-back per press and then `PlayerResetCooldown` (3 s) without one; off the track or upside down for `PlayerOffTrackTime` (3 s) it is put back by itself; standing still never puts a human back by itself. Same spot and speed as for a computer driver, the boost meter is not touched; not before the start or after the finish. Values in `URaceTuningData` "Player recovery"; decided in the car's physics step (`UHoverMovementComponent::StepPlayerRecovery`, input `FVehicleInputState::bReset`), so it is the same at every frame rate. HUD line `RESET [####----]` while held, then `BACK ON TRACK`. Log `PLAYER_RESPAWN`; test helpers `ch.Test.StrandPlayerAt`, `ch.Test.HoldResetAt` / `HoldResetFor`. Tried by the developer with a real gamepad (2026-12-08): the Reset row in Options > Controls and the reset with its ghost in split-screen work.
5. AI: follows a track spline racing line with lateral offsets, rubber banding, simple avoidance; difficulty is data-driven. A car standing on the track (a human who does not start) is driven around: behind a car in its way a driver never slows below `TailgateMinSpeed` (40 km/h, `RaceAIDriverSim.cpp`); slowed to the standing car's speed of 0 it could not steer around it and two drivers stood behind it for 7 to 9 s, now every driver is past within 5 s (player standing in grid slot 0 or 1). Uses the same vehicle physics and character stats as players. Passing a car that is not slower after queueing behind it (`UAIDifficultyData::OvertakePatience`, override `ch.AI.OvertakePatience`) exists but is 0 in every difficulty: at 2 s the drivers overtook less in all four checks (3 laps, 8 cars, no rubber banding; test track Normal 23 instead of 38, Hard 39 instead of 60; Track_Corners Normal 19 instead of 29, Hard 34 instead of 46), the winner was no faster and Hard on Track_Corners was 1.2 s slower with more wall touches (94 instead of 76). `queue=` in `AI_LAP` is the time a driver spent close behind a car in its lane; a forced pass lowers it even when the pass fails. The overtake count alone is a weak measure too: most of the overtakes that went missing were the same pairs swapping places again and again (pairs with 3 or more swaps: Hard on the test track 46 to 25, on Track_Corners 38 to 17; the other overtakes 14 to 14 and 8 to 17). Each forced pass writes one `FORCE_PASS` log line with its outcome. Measured after the first 10 s of the four races: 11 of 153 forced passes got past (7 %). The driver has nothing to pass with: the meter is at about 0.1 when it pulls out (a whole segment in 4 of 153), it boosts in 3 of 153, and it loses the wake in 131 of 153 (it moves 4.2 m aside, the wake reaches 3 m); a pass that fails costs ground (Hard on Track_Corners: gap 11.7 m to 18.7 m). Built on that (all in `UAIDifficultyData` "Racing", overrides `ch.AI.Overtake*`): the pass starts only with `OvertakeMinCharge` (0.2) in the meter and where a boost can run (not braking for a corner, no tight corner just ahead), only from `OvertakePullOutGap` (9 m) behind the car, the driver boosts once it is out of the car's lane (boosting behind it only hit the tailgate limit and paid the boost's starting cost again and again), and it gives the pass up after `OvertakeGiveUpTime` (1.5 s) when it came no closer. With these, at patience 2 s, 10 of 23 forced passes before the first finisher got past in the four races and 7 were still ahead 10 s later (without any condition: 10 and 8 of 107; without the 9 m rule: 5 and 4 of 28). That is under one such pass per driver and race, so the races as a whole show nothing either way: the winner's time moved by -0.9 to +0.8 s, last place on Track_Corners Hard came in at 176.6 s instead of 172.5 s with 92 wall touches instead of 76, and the overtake count swings between variants by more than the passes can explain (Hard on the test track 31, baseline 60). Repeated over 5 seeds (`ch.AI.TestSeed`, 40 races): 34 of 109 forced passes got past (31 %) and 26 held; the race itself did not change (winner's time on average +0.5 / +0.1 / -0.3 / +0.4 s for test track Normal / Hard and Track_Corners Normal / Hard, each inside the spread between seeds). `OvertakePatience` stays 0 until the developer decides. Easy was not measured. **Measure AI changes over several seeds** with `Scripts/run_ai_bench.ps1` (`-Label`, `-ExtraCmds`, `-Seeds`; seed 0 is the race every other test runs): one race says little. Between seeds, with nothing changed, Hard on Track_Corners has the winner at 164.8 to 169.8 s, 21 to 75 overtakes and 69 to 147 wall touches. `OvertakeMinSlipstream` (the wake as a reason to pass) exists and is 0: untested.
6. Performance target: 60 FPS on mid-range PC. Avoid heavy Tick work; support reduced rendering in split-screen.

### AI drift rework (plan approved by the developer; steps 1 and 2 done, step 3 changed by the developer's drift model below)
Only Hard drifts (`bUseDrift`; Normal and Easy do not). Measured on Track_Corners, Hard, 3 laps, average of 3 seeds (drift and boost are the seven computer drivers together):

| Variant | Winner | Last | Drift | Boost | Wall touches | Overslides |
|---|---|---|---|---|---|---|
| Today | 167.0 s | 172.6 s | 23 s | 25 s | 103 | 6 |
| No drift (`ch.AI.DriftMinCurvature 1`) | 167.2 s | 171.4 s | 0 s | 16 s | 83 | 0 |
| Looser entry (`ch.AI.DriftTightness 1`) | 165.5 s | 178.3 s | 64 s | 40 s | 97 | 8 |
| Classic drift (`ch.AI.ClassicDrift 1`) | 166.7 s | 173.9 s | 282 s | 59 s | 134 | 1 |

So the drift is worth next to nothing to the drivers today (about 1 s of drift per driver and lap; without it the winner is 0.2 s slower, inside the spread between seeds). With the looser entry the winner is 1.5 s faster on every seed, but the last car comes in 6 s later with one put-back: one threshold for every corner is too strict for some corners and drivers and too loose for others.

Plan:
1. **A log line per corner** (`AI_CORNER`): for every corner a driver takes, whether it drifted, which condition stopped it (corner too gentle, too short, not tight enough to drift, entry too fast), entry speed, smallest wall gap, whether it overslid. Log only, the driving does not change.
2. **Measure over 5 seeds** with today's and the looser threshold: in which corners the looser one helps and in which it wrecks the car.
3. **Decide per corner instead of by one threshold**, from step 2: drift gentler corners too where there is room on the exit, never where the measurement shows crashes. The exact rule is proposed once the data is in.
4. **Check** on Track_Corners and the test track, Normal and Hard, 5 seeds (`Scripts/run_ai_bench.ps1`).

Done when, on Track_Corners Hard: at least twice the drift of today, the winner no slower on average, the last car no slower than today's 172.6 s, wall touches and overslides inside today's range. Otherwise the driving stays as it is and what was tried is noted here.

**Steps 1 and 2, done.** `AI_CORNER` (computer drivers) and `PLAYER_CORNER` (a human's car) write one log line per corner driven: time in the corner, speeds in / lowest / out, seconds of drift, strong drift, boost and braking, drifts started, boosts started in a drift, the stick in the drift, wall gaps (smallest, while drifting, when a drift ended), touches, overslides; for computer drivers also which condition kept them from drifting. Code `Race/CornerLog.*` (shared), `ARaceAIController::UpdateCornerLog`, `UHoverMovementComponent::StepPlayerCornerLog`. Played from the editor, the lines are in `Saved/Logs/CosmicHotshotsGame.log`.

What the corners showed (Track_Corners, Hard, 5 seeds, about 145 passes per corner; metres along the track):

| Corner | Radius | No drift | Today | Looser entry (`ch.AI.DriftTightness 1`) |
|---|---|---|---|---|
| 640 m, left | 79 m | 2.85 s, out at 157 km/h | not drifted | drifted in 72 %, out at 155 km/h, 12 times the wall touches |
| 870 m, right hairpin | 35 m | 3.43 s, 1.7 touches | drifted in 97 %: 3.93 s, 2.7 touches | 5.18 s, 2.1 touches |
| 1170 m, right | 58 m | 1.50 s, out at 150 km/h | not drifted | drifted in 68 %: 1.41 s, out at 156 km/h |
| 2330 m, right | 69 m | 1.71 s, out at 154 km/h | not drifted | drifted in 88 %: out at 158 km/h, a few more touches |

The other five corners hardly differ. So today's drift is a loss: the one corner Hard really drifts, the hairpin, is half a second slower and a wall touch worse with the drift than without (it brakes from 162 to 105 km/h and drifts on top, pressing the drift up to 4 times in one pass). The looser entry gains about 4 km/h out of the short tight corners, and loses the race in the corner at 640 m, whose drift leaves the car badly placed for the hairpin right after it. Without any drift the last car is in at 171.3 s (today about 173 s) with 83 wall touches (today about 100).

**The developer's drift model (how a human drives both tracks on a gamepad; step 3 is built on this, developer decisions):**
1. A human never brakes on the two tracks we have. A corner is entered in a drift at speed, the stick pushed the way the corner goes. On some corners there is no reason to brake at all; the computer driver should not brake for a corner it drifts (or brake far less).
2. In the drift the human steers with the stick to keep the drift going as long as possible (the stick slide): the computer driver steers by its gaps to the walls.
3. Close to a wall the human lets go of the drift and drives on normally. Sometimes the wall is hit anyway.
4. Sometimes the human uses the boost to pull the car out of the corner. The computer driver does NOT always do that: it judges whether it needs the boost to get out, or to pass somebody, and otherwise keeps it.

**The developer's reference (Track_Corners alone, 3 laps, `PLAYER_CORNER`; lines kept in `Saved/Logs/PlayerCorners_developer_2026-12-05.log`):** without drift 167.4 s (laps 56.6 / 55.2 / 55.1), with drift 160.2 s (56.3 / 50.9 / 52.4): 41 s of drift, no braking at all, 1.4 s of boost, hardly any strong drift, 2 wall touches. All nine corners drifted. The hairpin (35 m) in 2.60 s at 164 km/h in, never below 163, 174 out (the computer drivers braked to 105 km/h and took 3.93 s). The stick in the drift follows the corner: 0.5 to 0.75 INTO the corner at 35 m radius, about centred at 58 to 69 m, 0.6 to 0.98 AGAINST it from 79 m up (the drift alone turns the car about as a 55 m corner needs; the stick widens or tightens the path). The developer hardly ever came near a wall while drifting.

**Step 3, built (developer approved, also that Hard gets this fast):** Hard drives the developer's model. `UAIDifficultyData` "Drift and boost": `bDriftWithoutBraking` (a corner it can drift is not braked for; in such a corner without a drift it brakes as before), `DriftMinCornerTime` 0.5 s (short corners too), `DriftTightnessMargin` 1.0 (may now go below 1), `DriftMaxSlipAngle` 22, `DriftWallRelease` 250 cm (lets go of a drift near a wall), `bUseStrongDrift` off. Overrides `ch.AI.DriftNoBrake`, `.DriftMinCornerTime`, `.DriftTightness`, `.DriftMaxSlip`, `.DriftWallRelease`, `.StrongDrift`. Measured over 5 seeds, Hard:

| | Before | Now |
|---|---|---|
| Track_Corners winner | 167.1 s (163.0 to 169.9) | 161.2 s (159.4 to 162.8) |
| Track_Corners last car | 173.0 s | 170.0 s |
| Track_Corners wall touches | about 97 | 54 (37 to 69) |
| Track_Corners drift, 7 drivers | 23 s | 141 s |
| Hairpin, time through | 3.93 s, 2.7 touches | 2.67 s, 0.5 touches |
| Test track winner / last | 176.0 / 187.3 s | 175.5 / 187.1 s (5 s of drift) |

Normal and Easy are unchanged (they do not drift). `DriftTightnessMargin` 0.85 makes the winner about 3 s faster still (157.8 s over 3 seeds), faster than the developer: kept in reserve for a harder setting. **After the developer played it (developer decisions):** Hard a shade harder, `DriftTightnessMargin` 0.95 (Track_Corners winner 159.4 s, the developer 160.2 s); Normal drifts like Hard (winner 168.2 s instead of 170.2 s, last car 174.1 s instead of 179.6 s; its careful corners and rarer boost keep it about 8 s behind a drifting human, tuning those is a separate job). The test track and Easy are unchanged.

**The corner at 2330 m** (69 m radius, right after a quick left-right) had about 1.1 wall touches per pass. The cause is not braking: after the S-bend the car cuts across to the inside, and the start of a drift turns the nose further in, so it clips the INSIDE wall. `DriftInsideRoom` (a drift starts only with this much room to the inside edge of the track, and is let go with less than half of it; override `ch.AI.DriftInsideRoom`) at 400 cm brings it to about 0.6 per pass and the whole race from 73 to about 56 touches; the rest comes from the line through the S-bend, not from the drift. A margin on which corners are left unbraked was tried (1.1 to 1.35) and changed nothing; it was removed. **Tried after that, none of it helped at 2330 m (Hard, 3 seeds, 87 passes each; today 0.54 touches per pass):** the step log (`ch.Debug.AILog 0.05`) shows the car crossing the track from 4 to 5 m left of the middle out of the S-bend to 8 to 10 m right at the corner (about 11 m/s sideways; the inside wall is at about 10.5 m) and ending about 2 m further inside than its line; passes whose line ends more than 7 m from the middle touch in 46 %, those under 6 m in 13 %. (1) Passes without a drift there touch more, not less (Hard 0.77 against 0.49, Normal 0.66 against 0.14), so leaving the drift out does not help. (2) `UAIDifficultyData::WallApproachTime` (extra room to the wall the car moves towards, as seconds of its sideways speed; override `ch.AI.WallApproachTime`): 0.1 / 0.2 / 0.3 / 0.5 / 0.8 s gave 0.51 / 0.75 / 0.38 / 0.67 / 0.71 touches per pass, so moving the line away from the wall does not move the car; it is 0 in every difficulty. The whole race had fewer touches with it in all five runs (36 to 56 against about 62, mostly at the hairpin) with the winner no slower (158.7 to 160.9 s against 160.4 s): not checked over more seeds. (3) Not drifting the two short S-bend corners (`ch.AI.DriftMinCornerTime 1.0`): 0.67. The cause is still not found.

**Boost by judgement (point 4 of the model; built, tried in the Hard asset, switched OFF again by the developer after playing: it felt slower):** `AI_BOOST` writes one log line per boost (reason straight / pass / exit / defend / zone, time, speeds, meter used, whether a car ahead was passed). What it showed for Hard: about 24 boosts per driver and race on Track_Corners, half of them shorter than 0.3 s, nearly all of those "pass" boosts (about 90 a race, 0.4 s, 6 % get past the car). They are cut by the next corner, not by the car ahead, and they cost the meter in proportion to their time (the starting price is small), so they are short rather than wasted. No boost ever starts from a drift. New in `UAIDifficultyData` "Racing" (all 0 = off; overrides `ch.AI.Boost*`): `BoostReserve` (a boost on a clear straight only spends the meter above it), `BoostStartHeadroomKmh` (speed left to gain before braking), `BoostPassRange` (a car ahead that is not in the driver's lane), `BoostExitSpeedShare` (slow out of a drift), `BoostDefendRange` (a car closing in from behind). With reserve 0.33, headroom 20 km/h, pass range 25 m, exit share 0.93, defend range 15 m (3 seeds): about 19 exit and 12 defend boosts a race on Track_Corners and a third fewer straight boosts, so the drivers do spend the boost the way the model says; the race itself does not change (Track_Corners winner 160.2 s against 160.0 s, test track 177.0 s against 176.1 s, wall touches inside the spread). A pass boost now waits until the driver is out of the lane of the car it passes. From the assets over 5 seeds (Hard with `DriftInsideRoom` 400 and the boost judgement, Normal with `DriftInsideRoom` 400): Track_Corners Hard winner 160.0 s, last 169.5 s, 56 wall touches (73 before); Track_Corners Normal winner 168.6 s, last 173.0 s, 30 touches (47 before); test track Normal unchanged (186.2 s). **On the test track Hard is slower with the boost judgement: winner 177.9 s (175.7 to 180.2) against 176.1 s (174.2 to 178.3)**; on its long straights a boost on the straight is the best use of the meter and the reserve holds a third of it back. Seed by seed the winner was slower with it in 4 of 5 races (by 1.5 to 3.2 s); with it off again, 3 of the 5 are back to within 0.2 s of before (one race has an incident). All five values are 0 in every difficulty now; the code and the overrides stay for a later try (a smaller reserve, or only the exit boost).

**Forced overtaking again (`ch.AI.OvertakePatience 2`), now that the drivers have more in the meter:** 16 of 42 forced passes got past (38 %, 11 held) without the boost judgement, 19 of 39 (49 %, 12 held) with it; before the new drift it was 31 % and 24 %. Still about one such pass per driver and race, and the race does not change, so `OvertakePatience` stays 0.

**Normal made harder (developer decision after playing: Normal felt too easy when drifting; it must stay clearly below Hard, and Hard is not touched):** `DA_AIDifficulty_Normal` now has `TopSpeedFactor` 1.0 (was 0.99), `CornerAcceleration` 3800 (2400; Hard 4500), `CornerSteeringShare` 1.0 (0.9), `PlannedBraking` 2300 (2000; Hard 2600), `BoostMaxCurvature` 0.00012 (0.00006), `MistakeChance` 0.03 (0.05). From the asset over 5 seeds: Track_Corners winner 165.3 s (163.8 to 166.9; before 167.6 s over 3 seeds), last 170.7 s (173.1 s), 33 wall touches (31); test track winner 183.9 s (185.9 s), last 187.4 s (189.2 s). Hard stays about 5 s ahead on Track_Corners (about 160 s) and 8 s on the test track. What each part gave on Track_Corners (3 seeds): the corner limits about 2 s, the rest together under 1 s; more boost in bends alone nothing (167.4 s); Hard's wall hugging (`WallHugClearance` 60, share 0.8) on top nothing either (165.1 s) with twice the wall touches (66), so it was left out. Corner by corner Normal is now within about 0.4 s a lap of Hard; the rest of the gap is on the straights (Hard boosts 104 s a race, Normal 64 s) and its cause is not found. Not tried: `SteeringSpeed` (6 against 8) and the apex line. Overrides added for measuring: `ch.AI.TopSpeedFactor`, `.CornerAcceleration`, `.CornerSteeringShare`, `.PlannedBraking`, `.ApexOffset`, `.ApexFullCurvature`, `.BoostMaxCurvature`, `.BoostMinCharge`, `.MistakeChance`, `.WallHugClearance`, `.WallHugShare` (negative = the asset). The developer played the new Normal and Easy (2026-12-08) and found both fine; Easy is still not measured for the newer features.

Still not part of it: drift for Easy. (The stick slide IS part of it now; the earlier attempt used it only to decide which corners to drift, without steering by the walls or letting go near one, and Hard crashed: 292 wall touches instead of 129.)

## Code conventions
- Unreal coding standard (A/U/F/E prefixes, PascalCase, `b` for bools).
- Small single-purpose classes; `UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=...)` for tuning.
- No magic numbers. Short comment block on each new system.
- No deprecated APIs. If unsure about an API for this UE version, check engine source/docs instead of guessing.

## Workflow rules (important)
- Plan first, then implement. Any task larger than one class starts with a written plan and waits for approval.
- Small steps: one feature, build, test, commit.
- After code changes, always run the build and fix compile errors before reporting done.
- Never delete or overwrite assets (.uasset, .umap) without asking. No mass renames/moves.
- Do not modify engine files. Tell the developer before touching Config/ or the .uproject.
- Do not commit unless asked; suggest a commit message when a step is done.
- If a request is ambiguous, ask one short question.

## Phases
- **Phase 1 (now):** grey-box hover prototype on a simple test track. Order: hover + thrust + steering -> drift + boost -> third-person camera (adjustable base FOV + speed FOV), speed lines -> vehicle-vehicle impact -> stats system with 2 test characters.
- **Phase 2:** 8 characters as data assets (8 passives defined, values to tune), modifier stack + race events + all 8 passives with debug HUD, character select menu, item boxes (CTR style clusters) with EMPTY placeholder item + loot table + HUD slot, AI for 7 opponents, laps/positions/results.
- **Phase 2b:** main menu (Single Race setup flow, Options, Exit), Adventure Mode with placeholder intro and portal cinematics, small hub map with on-foot character, portal unlock progression and save/load. Placeholders only (grey hub, placeholder videos).
- **Phase 3:** active abilities (the Energy Core reservoir they are paid from already exists), split-screen polish, final art, audio.
- **Later:** online rooms.

## Out of scope for now
Online multiplayer, final models/textures, audio polish, active abilities, real cinematics/videos, final hub art. (Adventure progression is placeholder-level only.)

## Art pipeline (reference only)
2D concept -> ComfyUI image-to-3D -> Blender cleanup (split parts, retopo, UV) -> PBR textures -> UE import with LODs and collision mesh. AI-generated models are raw material, not final assets.
