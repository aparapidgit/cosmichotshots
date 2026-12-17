# Headless hover test (Cosmic Hotshots, UE 5.7).
#
# Runs the test track without a window at a fixed frame rate, lets the vehicle
# drop and settle, and prints the vehicle state lines from the log. Run it at
# 30, 60 and 144 FPS and compare: the numbers must match, because physics runs
# on a fixed step.
#
# Usage:  .\Scripts\run_hover_test.ps1 -Fps 60 [-Seconds 6] [-EngineDir "F:\UE 5.7\UE_5.7"]
#
# Drive test (fixed input sequence: accelerate, steer right, steer left, coast):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 1"
# Drift/boost test (scripted drift-left/right inputs, ability segment, hold-to-boost; needs a full segment at start):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 2,ch.Test.StartBoostCharge 0.4"
# Wall hit test (impact reaction and boost loss):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 3,ch.Test.StartBoostCharge 1"
# Head-on wall hit (the car stops on the spot: IMPACT ... stopped=1, then kmh=0 with the throttle held):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.25 -ExtraCmds "ch.Test.ScriptedInput 14,ch.Test.StartBoostCharge 1"
# Stick held into the wall (the nose is turned away at every touch, the car never slides along the wall: wall= never stays at 0):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 9.1 -LogInterval 0.25 -ExtraCmds "ch.Test.ScriptedInput 13,ch.Test.StartBoostCharge 1"
#   "ch.Vehicle.WallStop 0" = the bounce off the wall from before, to compare (mode 3 then slides along the wall with wall=0).
# Close pass test (gap to the right wall shrinks, charging rises, then a touch locks it out):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 8.1 -LogInterval 0.25 -ExtraCmds "ch.Test.ScriptedInput 4,ch.Test.StartBoostCharge 0"
# Brake trigger drift (the player's car drives with its drift feel; scripted modes feed the drift inputs directly):
#   Boost pulls the car out of a drift:  -Seconds 5.6 -LogInterval 0.1 -ExtraCmds "ch.Test.ScriptedInput 10,ch.Test.StartBoostCharge 1"
#   Stick slides the car in a drift:     -Seconds 5.6 -LogInterval 0.1 -ExtraCmds "ch.Test.ScriptedInput 11"   (compare with ch.Input.TriggerDrift.DriftSlide 0)
#   Drift, let go, strong drift:         -Seconds 5.0 -LogInterval 0.05 -ExtraCmds "ch.Test.ScriptedInput 12"  (compare with ch.Input.TriggerDrift.StrongYaw 1)
#   The trigger logic itself: UnrealEditor-Cmd <project> -ExecCmds="Automation RunTests CosmicHotshots.Input.TriggerDrift;Quit" -unattended -nullrhi
# Overtake test (straight past a dummy 30 m ahead, 5 m to the left: exactly one OVERTAKE line):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 3000,ch.Test.DummyLateralOffset -500"
#   Slipstream (one lap behind / ahead of one computer driver; SLIPSTREAM in/out lines; compare with ch.Vehicle.Slipstream 0):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 80 -LogInterval 10 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 1,ch.Race.AIDifficulty 1,ch.AI.RubberBanding 0,ch.Test.PlayerGridSlot 1"
#   Tight overtake (3 m to the left: one TIGHT_OVERTAKE line, boost 0.000 -> 0.120; at 5 m there is none):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 3000,ch.Test.DummyLateralOffset -300"
# Lap test (test autopilot drives one lap: checkpoints, LAP, FINISH, RACE_FINISHED):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 90 -LogInterval 5 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1"
# Race with test bots (player on autopilot + 7 bots, each with its own line and throttle; overtakes, contact, results):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 200 -LogInterval 30 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 2,ch.Test.Bots 7"
#   IMPACT lines are written once per frame, so their ORDER among the other lines differs between frame rates;
#   compare sorted logs. The lines themselves must match.
# Modifier stack on its own (max speed x1.2 at 2 s: 1 s fade in, 2 s hold, 1 s fade out; MODS lines):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 5,ch.Test.SpeedModifier 1.2"
# Spark passive (roster index 2) from the last grid slot against 3 bots (PASSIVE lines: on while last, off after an overtake):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 110 -LogInterval 10 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Test.Bots 3,ch.Test.PlayerCharacter 2,ch.Test.PlayerGridSlot 7"
# Sulgwen passive (roster index 3) from the last grid slot against 5 bots (chain level rises with overtakes, ends after 4 s):
#         .\Scripts\run_hover_test.ps1 -Fps 60 -Seconds 110 -LogInterval 10 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Test.Bots 5,ch.Test.PlayerCharacter 3,ch.Test.PlayerGridSlot 7"
#   Add "ch.Passives.Enabled 0" to switch every passive off.
# Roster indices: 0 TestLight, 1 TestHeavy, 2 Spark, 3 Sulgwen, 4 Freya, 5 Killjoke, 6 Glick, 7 Wilqis, 8 Slot7, 9 Slot8.
# Other passives ($L = "ch.Test.ScriptedInput 6,ch.Race.Laps 1"; use -Seconds 100 -LogInterval 10 -TimeoutSeconds 900):
#   Wilqis   (gap to the car ahead):      "$L,ch.Test.Bots 3,ch.Test.BotCharacter 0,ch.Test.PlayerGridSlot 7,ch.Test.PlayerCharacter 7"
#   Killjoke (leader pulls away, as bots): "$L,ch.Test.Bots 7,ch.Test.BotCharacter 5,ch.Test.PlayerCharacter 0"
#   Freya    (close overtakes, as bots):   "$L,ch.Test.Bots 7,ch.Test.BotCharacter 4,ch.Test.PlayerCharacter 0"   (MODS maxSpeed=0.93 on the overtaken car)
#   Slot8    (top 3 of 6, from pole):      "$L,ch.Test.Bots 5,ch.Test.BotCharacter 0,ch.Test.PlayerCharacter 9"
# Side hit into a dummy turned side on (-Seconds 5 -LogInterval 0.5); compare the IMPACT speedChange with "ch.Passives.Enabled 0":
#   Glick as the dummy:      "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 2500,ch.Test.DummyYawOffset 90,ch.Test.PlayerCharacter 0,ch.Test.DummyCharacter 6"
#   Slot8 2nd of 2 drivers:  "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 4000,ch.Test.DummyYawOffset 90,ch.Test.PlayerCharacter 9,ch.Test.DummyCharacter 0"
# Slot7 drift chain (one counted drift, then a wall hit resets it; -Seconds 45 -LogInterval 1):
#   "ch.Test.ScriptedInput 8,ch.Test.PlayerCharacter 8"
# Computer drivers (ARaceAIController; difficulty 0 Easy, 1 Normal, 2 Hard; ch.AI.RubberBanding 0 switches rubber banding off):
#   Hard on the corner track (the AI drifts there; check every AI drift change here): -Map "/Game/Maps/Track_Corners" -Seconds 230 -LogInterval 60 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 3,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 2,ch.AI.RubberBanding 0"
#   Full grid, 3 laps:   -Seconds 200 -LogInterval 20 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 3,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 1"
#   Compare difficulties: -Seconds 80 -LogInterval 10 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 1,ch.Race.AIDifficulty 2,ch.AI.RubberBanding 0"
#   Log lines of the computer drivers: AI_DRIVER (each driver's personality, drawn from its seed), AI_LAP (per driver and lap:
#   seconds of boost, drift and close pass, wall touches, mistakes, average and largest distance from its line).
#   "ch.Debug.AILog 0.25" adds AI_STEP lines (line, wall gap, steering, buttons every 0.25 s) for tuning.
#   "ch.AI.OvertakePatience 2" makes a driver queued behind a car pass it at the same speed (off in every difficulty); each such
#   pass writes one FORCE_PASS line (result passed / alongside / closer / same / fellBack, gaps in cm, boost, slipstream kept).
#   Its conditions: ch.AI.OvertakeMinCharge (0.2), ch.AI.OvertakePullOutGap (900), ch.AI.OvertakeGiveUpTime (1.5), ch.AI.OvertakeMinSlipstream (0);
#   "ch.AI.OvertakeMinCharge 0,ch.AI.OvertakePullOutGap 0,ch.AI.OvertakeGiveUpTime 0" is the pass without conditions, to compare.
#   Pace check (the flat-out autopilot must lose to Hard, about match Normal, beat Easy; rubber banding off = pace from driving alone):
#                        -Seconds 215 -LogInterval 60 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 3,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 2,ch.AI.RubberBanding 0"
#   One driver on its own (the autopilot starts last and never meets it; passives off): add "ch.Race.AIOpponents 1,ch.Test.PlayerGridSlot 7,ch.Passives.Enabled 0".
#   Difficulty values live in Scripts/update_ai_difficulty_assets.py (run it after changing them).
#   Races started through the menus mix the rival draw's seed into every driver: fix it with "ch.Race.AICharacterSeed N", or each run has other drivers.
# Track zones (ZONE_SETUP and ZONE lines; the zone types are /Game/Data/Zones/DA_Zone_<Type>, written by Scripts/create_zone_assets.py):
#   All types on the test track (type@metres along the track:metres to the right[:degrees turned right], separated by /):
#                        -Seconds 80 -LogInterval 10 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 1,ch.Race.AIDifficulty 1,ch.Test.SpawnZones TurboHub@100:0/EnergyDock@250:0/GravityAbyss@400:0/GravityAbyss@520:0/ArrowsPad@650:0:90/Magnetonium@900:8/DustVortex@1200:0/WarpGate@1500:0/MeteorCluster@1800:0/SpectralTower@2100:0"
#   Meteor hit on a parked car: -Seconds 60 -LogInterval 20 -ExtraCmds "ch.Test.StartBoostCharge 1,ch.Test.SpawnZones MeteorCluster@-8:0"   (one "HIT by meteor" line)
#   "ch.Debug.Zones 1" draws every zone. A race without zones is unchanged.
# Active abilities (ABILITY lines: fired / not fired with the reason / moved; computer drivers fire theirs by a simple rule):
#   One character as the player, button pressed every 6 s (roster index: 2 Spark, 3 Sulgwen, 4 Freya, 5 Killjoke, 6 Glick, 7 Wilqis):
#                        -Seconds 45 -LogInterval 60 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 3,ch.Race.AIDifficulty 0,ch.Test.PlayerGridSlot 7,ch.Test.PlayerCharacter 4,ch.Test.StartBoostCharge 1,ch.Test.UseAbilityEvery 6"
#   (fires while a whole segment is in the meter and the condition is met; "not fired ... kept" lines must show the meter unchanged)
# Item boxes (ITEM PICKUP / ROLL_DONE / USE / USE_BLOCKED / REPLACE / RESPAWN lines; scripted mode 9 presses use every 8 s;
#   "ch.Item.Force <id>" makes every box give one item: JetBoost, EnergyCell; items are written by Scripts/create_item_assets.py):
#   Jet Boost:   add "ch.Item.Force JetBoost" and -LogInterval 2: "EFFECT ... jet boost for 4.00 s", the car at about 205 km/h, charge unchanged
#   Energy Cell: add "ch.Item.Force EnergyCell,ch.Test.StartBoostCharge 1": the player's full meter gives USE_BLOCKED (item kept),
#                the computer drivers' "EFFECT ... meter 0.000 -> 0.333"
#   Shield:      add "ch.Item.Force Shield": SHIELD on / off (absorbed a hit | time ran out) lines, IMPACT lines with reaction=shielded
#     Walls and cars do not end it; a meteor, a zone or a rival's item does ("ch.Test.StartShieldTime N" = the player starts shielded, without the Ram bonus):
#       wall:   -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 3,ch.Test.StartBoostCharge 1,ch.Test.StartShieldTime 20"
#               (IMPACT reaction=shielded speedChange=0 boostLost=0.000 and no SHIELD off line; without the shield: wobble, boostLost=0.138)
#       meteor: -Seconds 30 -LogInterval 20 -ExtraCmds "ch.Test.StartBoostCharge 1,ch.Test.SpawnZones MeteorCluster@-8:0,ch.Test.StartShieldTime 60"
#               ("meteor N absorbed by the shield", then SHIELD off)
#   Laser Pulse: add "ch.Item.Force LaserPulse": LASER hit <car> / missed lines; a hit car gets "EFFECT ... control lost ... spin 2.0 turns"
#     One shot at a parked car ("ch.Test.StartItem <id>" = the humans start with the item, "ch.Test.UseItemAt N" = they use it at race time N):
#       -Seconds 6 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 6000,ch.Test.DummyLateralOffset 100,ch.Test.StartItem LaserPulse,ch.Test.UseItemAt 2"
#       (LASER hit at reach=4955; with ch.Test.DummyLateralOffset 300 the car is outside the 150 cm tolerance: missed)
#   Mine:        add "ch.Item.Force Mine": OBJECT Mine#N placed by <car> / hit <car> lines; the hit car gets "EFFECT ... control lost for 3.00 s ... thrust x0.20"
#   Wallmesh:    add "ch.Item.Force Wallmesh": OBJECT Wallmesh#N placed by / passed by <car> through a hole / hit <car> lines;
#                the hit car gets "EFFECT ... control lost for 2.00 s". A mine and a wall stay until the first car sets them off.
#   Buzznuka:    add "ch.Item.Force Buzznuka": PROJECTILE Buzznuka#N fired by <car> at <car> gap=, then hit <car> or why it ended
#                (hit the wall / stopped by a Wallmesh / set off a mine / ran out of time); it locks only on a car at least 6 m ahead,
#                else "fired by <car> at nothing (no car ahead)": it flies straight and the first bend takes it into the wall
#                ("ch.Item.Buzznuka.TurnRadius 30000" on Track_Corners: 5 of 23 hit the wall; with the asset's 5000 none did)
#   Malware race: add "ch.Race.Malware 1" to the standard race: MALWARE given to <car> t= place=, MALWARE passed <car> -> <car> t=,
#                the carrier at the line "FINISH <car> ... (carried the Malware: classified last)" and "RESULT place=8 ... malware=1".
#                "ch.Race.Malware.GiveTime 122,ch.Test.MalwareTo 2" hands it to the car in grid slot 2 late in the race (the winner of
#                the standard race): it crosses the line first and is still last, the next car gets place 1.
#                Computer drivers: the carrier goes for the nearest car ahead, the others keep clear of it; "ch.AI.MalwareAwareness 0"
#                switches that off for comparing. The carrier also boosts to catch that car and slows down for a car close behind;
#                a car with the carrier close behind boosts away. The carrier has +10 % top speed ("ch.Race.Malware.SpeedBonus 0" = none).
#                3 races, "ch.AI.TestSeed 0/1/2": 8, 11, 15 passes (7, 11, 10 without the speed bonus; 3 with drivers that do not react).
#   Dark Stratus / Timeless Speed: "ch.Item.Force DarkStratus" (PROJECTILE DarkStratus#N fired by <car> along the track / passed <car> / passed the leader)
#                and "ch.Item.Force TimelessSpeed" (EFFECT <car> slowed for ...; with it from every box a 2-lap race does not finish in 150 s).
#   Options > Debug (temporary; needs a window): from the main menu "ch.Test.MenuKeys 5@Down:Down:Enter/6.5@Down:Down:Down:Down:Enter/8@Right" opens it
#                and switches "Malware in every race" on; each change writes DEBUG_OPTION <console variable> = "<value>". The switches are console
#                variables the next race reads (ch.Race.Malware, ch.Test.SpawnZones, ch.Item.Force, ...), so headless tests pass those directly.
#   Computer drivers go around mines and aim for a hole in a wall; "ch.AI.TrapAwareness 0" switches that off for comparing
#   (2 laps, 8 cars, one race each: mines 10 hits on computer drivers instead of 18; walls 24 passes through a hole instead of 7,
#   but 20 hits instead of 18, most of them within about a second of the wall being left).
#   Items, like abilities, work only once the car has crossed the start line.
#   -Seconds 135 -LogInterval 20 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 9,ch.Race.Laps 2,ch.Race.AIOpponents 7,ch.Test.PlayerGridSlot 7"
#   "ch.Race.ItemBoxes 0" removes the boxes. Loot table check: -ExecOnly "ch.Item.PrintLoot 8"
#   ("ch.Item.PrintLoot <place> [cars] [1 = shielded]": the last car never gets a Mine, a car with a shield never a Shield)
# Race flow (countdown, race end timer, character select -> race -> results):
#   Countdown:        -Countdown 3 -Seconds 8 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.AIOpponents 3"   (nobody moves before t=3)
#   Stuck computer driver put back (racer id 1 thrown off the track at 20 s: AI_STRAND, then AI_RESPAWN reason=offTrack about 2 s later):
#                     -Seconds 80 -LogInterval 10 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 2,ch.Test.StrandAIAt 20"
#   Human driver put back (the player's car; the lines must match at 30, 60 and 144 FPS):
#     thrown off the track at 20 s: PLAYER_STRAND, then PLAYER_RESPAWN reason=offTrack 3 s later
#                     -Seconds 75 -LogInterval 30 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 3,ch.Race.AIDifficulty 1,ch.Test.StrandPlayerAt 20"
#     reset button held from 20 s (for ch.Test.HoldResetFor, 1.5 s): PLAYER_RESPAWN reason=button at 21 s; "ch.Test.HoldResetFor 0.5" gives none
#                     the same with "ch.Test.HoldResetAt 20" instead of ch.Test.StrandPlayerAt
#   Ghost after a put-back (GHOST on / off lines 2 s apart follow every PLAYER_RESPAWN and AI_RESPAWN). A ghost drives through a parked car:
#                     -Seconds 7.1 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 5,ch.Test.SpawnDummyAhead 3000,ch.Test.StartGhostTime 6"
#     no IMPACT line (without the ghost: a spin-out at 2.642 s); with "ch.Test.StartGhostTime 2.75" the time runs out inside the parked
#     car and the ghost lasts until they are apart (GHOST off t=2.908), still without an IMPACT line.
#   Start boost (START_BOOST lines: player perfect at 0.2, early at 0.6, late at -1; computer drivers by chance):
#                     -Countdown 3 -Seconds 6 -LogInterval 0.5 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 2,ch.Test.StartThrottleBefore 0.2"
#   Whole flow:     -SkipMenus 0 -Countdown 3 -Seconds 100 -LogInterval 30 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Test.AutoSelectCharacter 4"
#                     (FLOW lines; the picked character races 7 computer drivers; RESULT lines for all 8)
#   From the main menu: -Map "/Game/Maps/MainMenu" -SkipMenus 0 -Countdown 3 -Seconds 100 -LogInterval 30 -TimeoutSeconds 500 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Test.AutoMenu SingleRace,ch.Test.AutoSelectCharacter 4"
#                     (FLOW main menu lines, then the race on the track's map; -Seconds counts from the start of the race map)
#   Single Race setup (3 rivals, 2 laps, Hard, no item boxes; "rivals:laps:difficulty:items", fixed draw of the rivals' characters):
#                     -Map "/Game/Maps/MainMenu" -SkipMenus 0 -Countdown 3 -Seconds 170 -LogInterval 30 -TimeoutSeconds 520 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Test.AutoMenu SingleRace,ch.Test.AutoSelectCharacter 4,ch.Test.AutoSetup 3:2:2:0,ch.Race.AICharacterSeed 7"
#                     (FLOW single race line with the setup; 4 RESULT lines with laps=2; no ITEM lines)
#   Adventure (own save slots through ch.Adventure.SaveSlot; delete Saved/SaveGames/<name>_*.sav afterwards):
#     Level by menu:  -Map "/Game/Maps/MainMenu" -SkipMenus 0 -Countdown 3 -Seconds 100 -LogInterval 30 -TimeoutSeconds 400 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Test.AutoMenu Adventure,ch.Adventure.SaveSlot TestAdv,ch.Race.Laps 1,ch.Test.AdventureNew 1,ch.Test.AdventureLevel 0"
#                     (ADVENTURE lines: start, WON / not won, unlocked level, opened section; ch.Test.AdventureForcePlace 2 = a lost race; ch.Adventure.UnlockAll 1)
#     Hub loop:       same, plus "ch.Test.AdventureHub 1,ch.Test.HubEnterLevel 0,ch.Test.AutoReturnToHub 1,ch.Test.WallQuitTime 90"
#                     (HUB built / HUB entered lines before and after the race; the hub has no vehicle, so it quits on ch.Test.WallQuitTime)
#   RACE_SETUP prints the tuning's default lap count; RACE_START (first physics step) prints the laps the race really has.
#   Menus and pause need a window, so they are not run by this script: start UnrealEditor.exe <project> <map> -game -windowed with
#   -ExecCmds "...,ch.Test.MenuKeys 5@P/6@Down/6.5@Enter,ch.Test.WallScreenshotTime 9,ch.Test.WallQuitTime 11" (UTestDriverSubsystem:
#   keys through Slate, wall-clock screenshot and quit that also work while paused). Add "ch.Settings.Slot TestSettings" (or
#   "ch.Settings.Persist 0") so a test never touches the player's own saved Options. Headless runs never load or save settings.
#   By default the script passes "ch.Race.Countdown 0" and "ch.Flow.SkipMenus 1": tests start at once, without the character select.
# Race lines (LogCosmicRace) carry the race time of the physics step and must match at every frame rate too.
# Local multiplayer (split-screen; "ch.Race.LocalPlayers N" = N humans, 1..4, in a race without a setup from the menus):
#   Frame-rate check:  -Seconds 25 -LogInterval 5 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 1,ch.Race.AIOpponents 2,ch.Race.AIDifficulty 1,ch.Race.LocalPlayers 2"
#                      (FLOW local players lines; the humans are the first cars on the grid, each on autopilot; sorted logs must match at 30, 60, 144)
#   Race map loaded again with the players already there: add "ch.Test.ExecAt 1@open /Game/Maps/TestTrack" (same grid again, no extra car)
#   Back to the menu:  add "ch.Test.ExecAt 3@open /Game/Maps/MainMenu"   (FLOW local players: 2 -> 1, one "map started" line)
#   The split screen itself needs a window: UnrealEditor.exe <project> /Game/Maps/TestTrack -game -windowed -ExecCmds="...,ch.Race.LocalPlayers 4,ch.Test.WallScreenshotTime 14,ch.Test.WallQuitTime 18"
#   "ch.Race.KeyboardPlayerOne 1": player 1 drives with the keyboard and gamepad 1 is player 2 (two players with one gamepad).
#   Through the menus: ch.Test.AutoSetup takes two more parts, "rivals:laps:difficulty:items:players:keyboardP1", e.g. 3:1:1:1:2:1
#                      (FLOW single race players=2 keyboardP1=1; the second human gets a free character from the draw)
#   Join screen (needs a window; "Key#N" in ch.Test.MenuKeys = pressed on gamepad N+1): -Map /Game/Maps/MainMenu with
#                      "ch.Test.AutoMenu RaceSetup,ch.Test.MenuKeys 3@Up:Up:Right/4.5@Gamepad_FaceButton_Bottom#1/5.5@Down:Down:Down:Down:Down:Down:Enter/7@Enter/8.5@Enter"
#                      (FLOW race setup: player 2 joined on gamepad 2, then the race with 2 humans; without the join press Next does nothing)
#   Character select in turn (same run as the join screen, each player on their own device; player 1 = keyboard keys, player 2 = "#1" keys):
#                      ".../7@Down:Enter/8.5@Enter/9.5@Gamepad_DPad_Down#1:Gamepad_FaceButton_Bottom#1/10.5@Gamepad_DPad_Down#1:Gamepad_FaceButton_Bottom#1/12@Enter"
#                      (player 1 picks; the Enter at 8.5 is not player 2's and does nothing; the press at 9.5 lands on the taken character and does nothing; then "player 2 picked")
#   Pause by player 2 (window, on the track map; "#1" keys are reported as a second gamepad that belongs to player 2):
#                      "ch.Race.LocalPlayers 2,ch.Race.Countdown 3,ch.Test.MenuKeys 9@Gamepad_Special_Right#1/10@Enter/12@Gamepad_FaceButton_Bottom#1"
#                      (FLOW pause: by player 2; the Enter is player 1's and does nothing; player 2's accept button resumes)
#   The HUD switches to its compact layout by itself in narrow viewports (3 and 4 players); results mark humans (P1)..(P4).
#   Split-screen render quality (Project Settings > Cosmic Hotshots > Rendering > Quality By Player Count; FLOW quality lines):
#     Frame times (window, 1080p): UnrealEditor.exe <project> /Game/Maps/TestTrack -game -windowed -ResX=1920 -ResY=1080 -ExecCmds="ch.Flow.SkipMenus 1,
#                      ch.Test.ScriptedInput 6,ch.Race.Laps 3,ch.Race.AIOpponents 6,ch.Race.LocalPlayers 2,r.VSync 0,t.MaxFPS 0,ch.Test.FrameStats 8,ch.Test.WallQuitTime 20"
#                      (TEST frames=... avgMs=...; add "ch.Render.SplitScreenQuality 0" to measure without the preset)
# Remappable bindings (Options > Controls; binding names come from Scripts/create_remap_assets.py, "ch.Input.Print 1" lists them):
#   Console: "ch.Input.Remap <player> <binding> <key>", "ch.Input.Reset <player>", "ch.Input.Print <player>".
#   Remap pause for player 2 only (window, 2 players, own settings slot; delete Saved/SaveGames/TestRemap_*.sav afterwards):
#     "ch.Settings.Slot TestRemap,ch.Race.LocalPlayers 2,ch.Test.ExecAt 5@ch.Input.Remap 2 System.Pause.Gamepad_Special_Right Gamepad_Special_Left,
#      ch.Test.MenuKeys 8@Gamepad_Special_Right#1/9@Gamepad_Special_Left#1/10@Gamepad_FaceButton_Bottom#1/11@Gamepad_Special_Right/12@Enter"
#     (the old button does nothing for player 2, the new one pauses "by player 2", player 1 still pauses with the old one;
#      run again without the ExecAt: "SETTINGS bindings ready for player 2: 1 changed" and the new button still pauses)
#   Controls screen (window, -Map /Game/Maps/MainMenu, "ch.Flow.SkipMenus 0,ch.Settings.Slot TestRemap2"; main menu > Options > Controls > Gamepad):
#     "ch.Test.MenuKeys 3@Down:Down:Enter/4@Down:Down:Enter/5@Enter/6@Enter/7@W/7.5@Gamepad_FaceButton_Top/8.5@Down:Enter/9.5@Escape"
#     (the W is the wrong device and is ignored; "SETTINGS binding of player 1: Driving.Throttle... -> Gamepad_FaceButton_Top"; Escape cancels the second row)
#   Conflict (same screen): ".../6@Enter/7@Gamepad_FaceButton_Top/8.5@Enter"  = Throttle onto the Look Back button, then Swap
#     ("SETTINGS binding conflict: ..." then two "SETTINGS binding of player 1" lines; Down:Enter in the dialog = Cancel, no binding line)
#   Reset: "Reset gamepad / keyboard to defaults" is the button under the rows (13 x Down from the first gamepad row), "Reset all to defaults"
#     is on the Controls screen; both ask first (Down:Enter = Reset).  Log: "SETTINGS gamepad bindings of player 1 reset ... (N were changed)".
# Graphics options (Options > Graphics; Unreal's GameUserSettings, per machine). The engine saves them by itself, so EVERY windowed test
#   that touches them (and any windowed test, if the player's saved window size matters) runs with its own file on the command line:
#     -GameUserSettingsINI="<project>/Saved/Config/TestGameUserSettings.ini"      (delete the file afterwards)
#   Console: "ch.Graphics.Set <quality 0..3> <resolution scale 50..100>", "ch.Graphics.Auto", "ch.Graphics.Print" (GRAPHICS lines with the live values).
#   With 2 players the preset's resolution is a factor of the player's: "r.ScreenPercentage 60 (75% of the player's 80)", and leaving
#   split-screen logs "put back (r.ScreenPercentage is 80 again)".
#   Graphics screen (window, -Map /Game/Maps/MainMenu, own -GameUserSettingsINI; main menu > Options > Graphics):
#     "ch.Test.MenuKeys 3@Down:Down:Enter/4@Down:Down:Down:Enter/5@Left/6@Down:Left:Left/7@Down:Down:Right/8@Down:Right:Right/9@Down:Enter"
#     (one GRAPHICS applied line per change: quality 2, resolution 95 then 90, vsync 1, frame limit 30 then 60, then the benchmark)
#   Resolution scale 0 = "Auto" (the engine picks by window size: about 73 % at 1080p). Frame times per quality level, 1 player, 1080p:
#     ... -ResX=1920 -ResY=1080 -GameUserSettingsINI=... -ExecCmds="...,r.VSync 0,t.MaxFPS 0,ch.Test.ExecAt 4@ch.Graphics.Set <0..3> 0,ch.Test.FrameStats 8,ch.Test.WallQuitTime 18"
# Computer drivers and track zones (second AI pass; how early a driver notices a zone and how far it moves for one are per difficulty,
#   Scripts/update_ai_difficulty_assets.py). "ch.AI.ZoneAwareness 0" = drivers ignore zones, to compare. AI_STEP lines end with zone=avoid/seek/boost/-.
#   -Seconds 150 -LogInterval 60 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 2,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 1,ch.Race.AICharacterSeed 7,
#      ch.Test.SpawnZones GravityAbyss@400:6/DustVortex@1200:-8/Magnetonium@900:10/EnergyDock@250:-7/TurboHub@1500:7/SpectralTower@2100:-6"
#   Count the ZONE lines of RaceVehicle_1..7 per type with and without awareness (fewer GravityAbyss and DustVortex, more EnergyDock) and the
#   touches= of the AI_LAP lines (must not rise). A vortex in the middle ("DustVortex@1200:0") cannot be passed: zone=boost steps.
#   Two runs at the SAME -Fps write the same log file: run them one after the other, or at different frame rates.
# Computer drivers and active abilities (second AI pass): a driver fires in a good moment (the ability says when), or anyway once its
#   patience (per difficulty) has run out. ABILITY ... fired lines of computer drivers end with "(ai: good moment)" or "(ai: out of patience)".
#   "ch.AI.AbilityRules 0" = the first pass (fire a little after it becomes possible), to compare the share of good moments:
#   -Seconds 200 -LogInterval 60 -TimeoutSeconds 900 -ExtraCmds "ch.Test.ScriptedInput 6,ch.Race.Laps 3,ch.Race.AIOpponents 7,ch.Race.AIDifficulty 1,ch.Race.AICharacterSeed 7,ch.AI.AbilityRules 1"
# The Unreal editor must be closed.

param(
    [int]$Fps = 60,
    [float]$Seconds = 6,
    [string]$EngineDir = "F:\UE 5.7\UE_5.7",
    [string]$Map = "/Game/Maps/TestTrack",
    [float]$LogInterval = 0.25,
    [string]$ExtraCmds = "",
    # Console COMMANDS (not variables) to run once the game is up, e.g. "ch.Item.PrintLoot 8". Run after the console variables.
    [string]$ExecOnly = "",
    # Wall-clock limit for the whole run; a full-lap test needs more than the default.
    [int]$TimeoutSeconds = 240,
    # Seconds of start countdown. Tests start at once unless they ask for it.
    [float]$Countdown = 0,
    # 1 = no character select: the race is set up by the ch.Race.* console variables.
    [int]$SkipMenus = 1
)

$project = Join-Path (Split-Path $PSScriptRoot -Parent) "CosmicHotshotsGame.uproject"
$logDir = Join-Path (Split-Path $PSScriptRoot -Parent) "Saved\Logs"
New-Item -ItemType Directory -Force $logDir | Out-Null
$log = Join-Path $logDir "HoverTest_$Fps.log"
if (Test-Path $log) { Remove-Item $log }

# p.MaxPhysicsDeltaTime: the engine default (1/30 s) would slow the game down at exactly 30 FPS.
$cmds = "ch.Debug.VehicleLog $LogInterval,ch.Test.AutoQuitTime $Seconds,p.MaxPhysicsDeltaTime 0.05"
# -ExecCmds run after the map has loaded but before the first frame: console variables set here are not
# there yet when the player's car spawns, but they are in the first tick of the race, where the game
# mode sets up the grid (AI, test bots, test dummy) and the race tracker fixes the start.
$cmds = "$cmds,ch.Race.Countdown $Countdown,ch.Flow.SkipMenus $SkipMenus"
if ($ExtraCmds) { $cmds = "$cmds,$ExtraCmds" }
if ($ExecOnly) { $cmds = "$cmds,$ExecOnly" }

$exe = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$arguments = @(
    "`"$project`"", $Map, "-game", "-nullrhi", "-unattended", "-nosplash", "-nosound",
    "-benchmark", "-fps=$Fps", "-ExecCmds=`"$cmds`"", "-abslog=`"$log`""
)

$process = Start-Process -FilePath $exe -ArgumentList $arguments -PassThru -WindowStyle Hidden
if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
    $process.Kill()
    Write-Output "TIMEOUT: process killed"
}
else {
    Write-Output "Exit code: $($process.ExitCode)"
}

if (Test-Path $log) {
    Select-String -Path $log -Pattern "LogCosmicVehicle|LogCosmicRace|Assertion failed|Ensure condition failed|Fatal error" |
        ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[\s*\d+\]', '' }
}
else {
    Write-Output "No log written: $log"
}
