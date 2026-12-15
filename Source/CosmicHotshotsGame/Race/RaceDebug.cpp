#include "Race/RaceDebug.h"

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> Laps(
		TEXT("ch.Race.Laps"), -1,
		TEXT("Laps per race. Negative = use the race tuning data asset. Change it before anyone completes a lap."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DebugStandings(
		TEXT("ch.Debug.Race"), 0,
		TEXT("1 = draw the race standings table (rank, lap, progress, gaps) on the dev HUD."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DebugTrack(
		TEXT("ch.Debug.TrackSpline"), 0,
		TEXT("1 = draw the track line, the checkpoints and each car's projection onto the line."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> DebugPassives(
		TEXT("ch.Debug.Passives"), 0,
		TEXT("1 = draw the own car's passive state and active modifiers (strength, time left) on the dev HUD."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> AIOpponents(
		TEXT("ch.Race.AIOpponents"), 0,
		TEXT("Computer drivers put on the free grid slots (0..7). Read when the race starts; stands in for the race setup menu."), ECVF_Cheat);

	TAutoConsoleVariable<int32> SplitScreenQuality(
		TEXT("ch.Render.SplitScreenQuality"), 1,
		TEXT("1 = apply the split-screen quality preset of the number of humans (Project Settings > Cosmic Hotshots > Rendering). 0 = leave the render settings alone. Read when the number of local players is set."), ECVF_Default);

	TAutoConsoleVariable<int32> KeyboardPlayerOne(
		TEXT("ch.Race.KeyboardPlayerOne"), 0,
		TEXT("Split-screen race without a setup from the menus: 1 = player 1 drives with the keyboard, so the first gamepad is player 2's (two players with one gamepad). 0 = gamepad N is player N."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AIDifficulty(
		TEXT("ch.Race.AIDifficulty"), -1,
		TEXT("Difficulty index of the computer drivers (Project Settings > Cosmic Hotshots > AI). Negative = the project default."), ECVF_Cheat);

	TAutoConsoleVariable<int32> LocalPlayers(
		TEXT("ch.Race.LocalPlayers"), 1,
		TEXT("Humans in a race without a setup from the menus (1..4, split-screen). Read when the race starts; stands in for the race setup menu."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> Malware(
		TEXT("ch.Race.Malware"), 0,
		TEXT("1 = every race is a Malware race, whatever the race setup says: one car carries the Malware, passes it by touching another car, and is classified last if it carries it over the line. Read when the race starts."), ECVF_Cheat);

	TAutoConsoleVariable<float> MalwareGiveTime(
		TEXT("ch.Race.Malware.GiveTime"), -1.f,
		TEXT("Seconds after GO before the Malware is handed out. Negative = the race tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> MalwareSpeedBonus(
		TEXT("ch.Race.Malware.SpeedBonus"), -1.f,
		TEXT("Top speed bonus of the car that carries the Malware (0.06 = +6 %). Negative = the race tuning data asset; 0 = no bonus."), ECVF_Cheat);

	TAutoConsoleVariable<int32> MalwareTo(
		TEXT("ch.Test.MalwareTo"), -1,
		TEXT("Test helper: the Malware goes to the car in this grid slot (0 = first) instead of a random leading or middle car. Negative = random."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> ItemBoxes(
		TEXT("ch.Race.ItemBoxes"), 1,
		TEXT("1 = item boxes are in the race, 0 = no boxes. Read when the race starts; stands in for the race setup option."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<float> Countdown(
		TEXT("ch.Race.Countdown"), -1.f,
		TEXT("Seconds of start countdown. Negative = use the race tuning data asset. 0 = the race starts at once."), ECVF_Cheat);

	TAutoConsoleVariable<int32> SkipMenus(
		TEXT("ch.Flow.SkipMenus"), 0,
		TEXT("1 = no character select: the race starts straight away, set up by the ch.Race.* console variables."), ECVF_Cheat);
}

namespace CosmicHotshots::RaceCVars
{
	TAutoConsoleVariable<int32> AutoSelectCharacter(
		TEXT("ch.Test.AutoSelectCharacter"), -1,
		TEXT("Test helper: on the character select, pick this roster index at once (no screen). Negative = off."), ECVF_Cheat);

	TAutoConsoleVariable<FString> AutoMenu(
		TEXT("ch.Test.AutoMenu"), TEXT(""),
		TEXT("Test helper: what the main menu map does by itself, without a screen. \"SingleRace\" = start a single race with the character of ch.Test.AutoSelectCharacter (setup: ch.Test.AutoSetup), \"RaceSetup\" = open the race setup screen, \"Adventure\" = new game or load (ch.Test.AdventureNew, ch.Test.AdventureSlot) and start the level ch.Test.AdventureLevel. Empty = nothing."), ECVF_Cheat);

	TAutoConsoleVariable<FString> AutoSetup(
		TEXT("ch.Test.AutoSetup"), TEXT(""),
		TEXT("Test helper: the Single Race setup ch.Test.AutoMenu uses, as \"rivals:laps:difficulty:items\" (e.g. \"3:2:2:0\"; laps 0 = track default). Empty = the default race."), ECVF_Cheat);

	TAutoConsoleVariable<FString> MenuKeys(
		TEXT("ch.Test.MenuKeys"), TEXT(""),
		TEXT("Test helper: keys pressed through Slate like a player would, in batches \"time@Key:Key\" separated by '/', e.g. \"1.5@Left:Down/4@Enter\" (seconds since the game started ticking; FKey names such as Gamepad_DPad_Left). Needs a window."), ECVF_Cheat);

	TAutoConsoleVariable<float> WallScreenshotTime(
		TEXT("ch.Test.WallScreenshotTime"), 0.f,
		TEXT("Test helper: take one screenshot at this wall-clock time in seconds since the game started ticking (also while paused). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<FString> SpawnZones(
		TEXT("ch.Test.SpawnZones"), TEXT(""),
		TEXT("Test helper: track zones spawned when the race is set up, as \"TurboHub@300:0/EnergyDock@520:-4\" (type @ metres along the track : metres to the right [: degrees turned right])."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DebugZones(
		TEXT("ch.Debug.Zones"), 0,
		TEXT("1 = draw every track zone's outline and name."), ECVF_Cheat);

	TAutoConsoleVariable<FString> ExecAt(
		TEXT("ch.Test.ExecAt"), TEXT(""),
		TEXT("Test helper: one console command run at a wall-clock time (s since the game started ticking), as \"6@ch.Adventure.UnlockAll 1\"."), ECVF_Cheat);

	TAutoConsoleVariable<float> FrameStats(
		TEXT("ch.Test.FrameStats"), 0.f,
		TEXT("Test helper: collect every frame time from this wall-clock time (s) on and log average, median, p95, p99, max and hitch count when the game quits. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<int32> RaceHudEnabled(
		TEXT("ch.Hud.Enabled"), 1,
		TEXT("Dev: 0 = the race HUD widget is not created at all (to measure what it costs). Read when the race starts."), ECVF_Cheat);

	TAutoConsoleVariable<float> WallQuitTime(
		TEXT("ch.Test.WallQuitTime"), 0.f,
		TEXT("Test helper: quit at this wall-clock time in seconds since the game started ticking (also while paused). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AdventureSlot(
		TEXT("ch.Test.AdventureSlot"), 0,
		TEXT("Test helper for ch.Test.AutoMenu Adventure: the save slot (0..2)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AdventureNew(
		TEXT("ch.Test.AdventureNew"), 0,
		TEXT("Test helper for ch.Test.AutoMenu Adventure: 1 = start a new game in the slot, 0 = load it."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AdventureLevel(
		TEXT("ch.Test.AdventureLevel"), 0,
		TEXT("Test helper for ch.Test.AutoMenu Adventure: index of the level to start (0 = first)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AdventureHub(
		TEXT("ch.Test.AdventureHub"), 0,
		TEXT("Test helper for ch.Test.AutoMenu Adventure: 1 = open the hub instead of starting the level's race."), ECVF_Cheat);

	TAutoConsoleVariable<int32> HubEnterLevel(
		TEXT("ch.Test.HubEnterLevel"), -1,
		TEXT("Test helper: in the hub, walk into the portal of this level once per run (as the Interact button does). Negative = off."), ECVF_Cheat);

	TAutoConsoleVariable<int32> HubVisitBoss(
		TEXT("ch.Test.HubVisitBoss"), -1,
		TEXT("Test helper: in the hub, stand before the boss portal of this section (from 0), looking at it, and press Interact there once. Negative = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> HubWalk(
		TEXT("ch.Test.HubWalk"), 0.f,
		TEXT("Test helper: in the hub the character walks by itself along yaw 0, this share of the stick forward (above 1 = with the run button). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> HubJumpEvery(
		TEXT("ch.Test.HubJumpEvery"), 0.f,
		TEXT("Test helper: with ch.Test.HubWalk, the hub character jumps every this many seconds. 0 = never."), ECVF_Cheat);

	TAutoConsoleVariable<float> HubWalkCameraYaw(
		TEXT("ch.Test.HubWalkCameraYaw"), 0.f,
		TEXT("Test helper: with ch.Test.HubWalk, the camera looks along this yaw in degrees (180 = at the character's front)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AutoReturnToHub(
		TEXT("ch.Test.AutoReturnToHub"), 0,
		TEXT("Test helper: 1 = after an Adventure race go straight back to the hub (as the results screen's buttons do)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> TestAICharacter(
		TEXT("ch.Test.AICharacter"), -1,
		TEXT("Test helper: roster index of the character every computer driver gets (to compare the characters with one and the same driver). Negative = the race's own choice."), ECVF_Cheat);

	TAutoConsoleVariable<int32> RandomGrid(
		TEXT("ch.Race.RandomGrid"), 1,
		TEXT("1 = a race set up in the menus hands the grid slots out at random by the race's seed (humans too); 0 = humans in front, in join order. Read when the race map loads."), ECVF_Cheat);

	TAutoConsoleVariable<int32> TestGridSeed(
		TEXT("ch.Test.GridSeed"), 0,
		TEXT("Test helper for races without a menu setup: not 0 = the computer drivers' grid slots are shuffled by this seed (the player's slot is ch.Test.PlayerGridSlot)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> AICharacterSeed(
		TEXT("ch.Race.AICharacterSeed"), -1,
		TEXT("Seed of the draw that gives the rivals of a Single Race their characters. Negative = a new draw every time."), ECVF_Cheat);
}
