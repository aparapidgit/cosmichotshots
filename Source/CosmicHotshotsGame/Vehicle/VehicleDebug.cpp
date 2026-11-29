#include "Vehicle/VehicleDebug.h"

namespace CosmicHotshots::VehicleCVars
{
	static constexpr float UseAssetValue = -1.f;

	TAutoConsoleVariable<float> RideHeight(
		TEXT("ch.Vehicle.RideHeight"), UseAssetValue,
		TEXT("Override hover ride height in cm. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoverFrequency(
		TEXT("ch.Vehicle.HoverFrequency"), UseAssetValue,
		TEXT("Override hover spring frequency in Hz. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> HoverDamping(
		TEXT("ch.Vehicle.HoverDamping"), UseAssetValue,
		TEXT("Override hover damping ratio. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> Gravity(
		TEXT("ch.Vehicle.Gravity"), UseAssetValue,
		TEXT("Override vehicle gravity in cm/s^2. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> MaxSpeedKmh(
		TEXT("ch.Vehicle.MaxSpeed"), UseAssetValue,
		TEXT("Override top speed in km/h. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> Acceleration(
		TEXT("ch.Vehicle.Acceleration"), UseAssetValue,
		TEXT("Override forward acceleration in cm/s^2. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> MaxYawRate(
		TEXT("ch.Vehicle.MaxYawRate"), UseAssetValue,
		TEXT("Override turn rate in degrees per second. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> YawResponse(
		TEXT("ch.Vehicle.YawResponse"), UseAssetValue,
		TEXT("Override steering response in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> LateralGrip(
		TEXT("ch.Vehicle.LateralGrip"), UseAssetValue,
		TEXT("Override sideways grip in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> DriftCriticalAngle(
		TEXT("ch.Vehicle.DriftCriticalAngle"), UseAssetValue,
		TEXT("Override the critical drift slip angle in degrees. Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<float> DriftGrip(
		TEXT("ch.Vehicle.DriftGrip"), UseAssetValue,
		TEXT("Override sideways grip while drifting in 1/s. Negative = use the tuning data asset."), ECVF_Cheat);

	// EXPERIMENT (ch.Input.TriggerDrift): drift feel of human cars while the one-trigger drift is on.
	TAutoConsoleVariable<float> ExpDriftGrip(
		TEXT("ch.Input.TriggerDrift.DriftGrip"), 4.0f,
		TEXT("EXPERIMENT: sideways grip while drifting (1/s) for human cars. Together with DriftYaw it sets the angle: a faster drift turn with enough grip holds a big angle; too little grip and the slide grows past the critical angle (loss of control)."));

	TAutoConsoleVariable<float> ExpDriftYawMultiplier(
		TEXT("ch.Input.TriggerDrift.DriftYaw"), 1.5f,
		TEXT("EXPERIMENT: turn rate multiplier while drifting for human cars. Higher = the nose swings further."));

	TAutoConsoleVariable<float> ExpDriftMinTurn(
		TEXT("ch.Input.TriggerDrift.DriftMinTurn"), 0.35f,
		TEXT("EXPERIMENT: share of the full drift turn with the stick fully against the drift (0..1). Lower = the stick controls the slide more."));

	TAutoConsoleVariable<float> ExpDriftStartKick(
		TEXT("ch.Input.TriggerDrift.DriftKick"), 50.f,
		TEXT("EXPERIMENT: turn rate (degrees per second) added at once when a drift starts, so the nose snaps into the slide."));

	TAutoConsoleVariable<float> ExpBoostExitAlign(
		TEXT("ch.Input.TriggerDrift.BoostExitAlign"), 0.85f,
		TEXT("EXPERIMENT: starting a boost while drifting ends the drift and turns this share (0..1) of the sideways slide into the nose's direction."));

	TAutoConsoleVariable<float> ExpDriftStickSlide(
		TEXT("ch.Input.TriggerDrift.DriftSlide"), 2200.f,
		TEXT("EXPERIMENT: sideways push (cm/s2 at full stick) while drifting: the stick picks the drift's side once, at its start, then its direction slides the car that way. 0 = off."));

	TAutoConsoleVariable<float> ExpDriftStrongYaw(
		TEXT("ch.Input.TriggerDrift.StrongYaw"), 1.4f,
		TEXT("EXPERIMENT: strong drift (let go of L2 in a drift and press again quickly): its turn rate is the drift's times this. Higher = bigger angle."));

	TAutoConsoleVariable<float> ExpDriftStrongSlide(
		TEXT("ch.Input.TriggerDrift.StrongSlide"), 1.5f,
		TEXT("EXPERIMENT: strong drift: its sideways slide is the drift's times this."));

	TAutoConsoleVariable<float> ExpDriftStrongCharge(
		TEXT("ch.Input.TriggerDrift.StrongCharge"), 1.5f,
		TEXT("EXPERIMENT: strong drift: it fills the boost meter this many times faster than a normal drift."));

	TAutoConsoleVariable<float> ExpDriftKeepSpeed(
		TEXT("ch.Input.TriggerDrift.DriftKeepSpeed"), 1.f,
		TEXT("EXPERIMENT: share (0..1) of the speed a drift loses to its sideways grip that is given back along the direction of travel. 1 = a drift costs no speed, 0 = it slows the car."));

	TAutoConsoleVariable<float> ExpCameraSnapTime(
		TEXT("ch.Input.TriggerDrift.CameraSnapTime"), 0.6f,
		TEXT("EXPERIMENT: seconds the camera follows faster after a boost pulled the car out of a drift."));

	TAutoConsoleVariable<float> ExpCameraSnapLag(
		TEXT("ch.Input.TriggerDrift.CameraSnapLag"), 2.5f,
		TEXT("EXPERIMENT: how many times faster the camera catches up at the start of that snap; it eases back to normal over CameraSnapTime."));

	TAutoConsoleVariable<float> DriftMinTurn(
		TEXT("ch.Vehicle.DriftMinTurn"), UseAssetValue,
		TEXT("Override the share of the full turn a drifting car makes with the steering fully against the drift (0..1). Negative = use the tuning data asset."), ECVF_Cheat);

	TAutoConsoleVariable<int32> InfiniteBoost(
		TEXT("ch.Vehicle.InfiniteBoost"), 0,
		TEXT("1 = the boost meter is always full."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DebugDraw(
		TEXT("ch.Debug.Vehicle"), 0,
		TEXT("1 = draw hover traces and print vehicle state on screen."), ECVF_Cheat);

	TAutoConsoleVariable<float> LogInterval(
		TEXT("ch.Debug.VehicleLog"), 0.f,
		TEXT("Seconds of simulation time between vehicle state lines in the log. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> AutoQuitTime(
		TEXT("ch.Test.AutoQuitTime"), 0.f,
		TEXT("Test helper: quit after this many seconds of simulation time. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> SpawnDummyAhead(
		TEXT("ch.Test.SpawnDummyAhead"), 0.f,
		TEXT("Test helper: spawn a stationary dummy car this far ahead of the player in cm. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> DummyLateralOffset(
		TEXT("ch.Test.DummyLateralOffset"), 0.f,
		TEXT("Test helper: sideways offset of the dummy car in cm (positive = to the right)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> PlayerCharacter(
		TEXT("ch.Test.PlayerCharacter"), -1,
		TEXT("Test helper: roster index of the character given to the player's car at start. Negative = leave as is."), ECVF_Cheat);

	TAutoConsoleVariable<int32> DummyCharacter(
		TEXT("ch.Test.DummyCharacter"), -1,
		TEXT("Test helper: roster index of the character given to the dummy car. Negative = project default."), ECVF_Cheat);

	TAutoConsoleVariable<int32> TestBots(
		TEXT("ch.Test.Bots"), 0,
		TEXT("Test helper: number of test bots (0..7) on the free grid slots, driving the test autopilot. Read in the first tick of the race (set it with -ExecCmds or in the console before the level starts)."), ECVF_Cheat);

	TAutoConsoleVariable<float> DummyYawOffset(
		TEXT("ch.Test.DummyYawOffset"), 0.f,
		TEXT("Test helper: the dummy car is turned by this many degrees (90 = side on to the player)."), ECVF_Cheat);

	TAutoConsoleVariable<int32> BotCharacter(
		TEXT("ch.Test.BotCharacter"), -1,
		TEXT("Test helper: roster index of the character every test bot gets. Negative = one after the other through the roster."), ECVF_Cheat);

	TAutoConsoleVariable<int32> PlayerGridSlot(
		TEXT("ch.Test.PlayerGridSlot"), -1,
		TEXT("Test helper: grid slot (0 = pole) the first player starts from. Negative = normal order. Read in the first tick of the race (-ExecCmds, or the console before the level starts)."), ECVF_Cheat);

	TAutoConsoleVariable<float> TestSpeedModifier(
		TEXT("ch.Test.SpeedModifier"), 0.f,
		TEXT("Test helper: max-speed multiplier added to the player's modifier stack at 2 s (1 s fade in, 2 s hold, 1 s fade out). 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<float> StartBoostCharge(
		TEXT("ch.Test.StartBoostCharge"), -1.f,
		TEXT("Test helper: boost meter value (0..1) given to the player's car at start. Negative = leave as is."), ECVF_Cheat);

	TAutoConsoleVariable<float> ScreenshotTime(
		TEXT("ch.Test.ScreenshotTime"), 0.f,
		TEXT("Test helper: take one screenshot at this simulation time in seconds. 0 = off."), ECVF_Cheat);

	TAutoConsoleVariable<int32> ScriptedInput(
		TEXT("ch.Test.ScriptedInput"), 0,
		TEXT("Test helper: ignore the driver and feed a fixed input sequence. 1 = drive test, 2 = drift and boost test, 3 = wall hit test, 4 = close pass along a wall, 5 = straight past a dummy (overtake), 6 = autopilot along the track line (laps), 7 = lean into a dummy beside (side contact), 8 = autopilot with two long drifts (drift chain), 9 = autopilot that presses the use-item button every 8 s, 10 = drift then boost while drifting (experimental drift exit), 11 = drift, stick centred, then stick to the other side (experimental drift slide), 12 = drift that turns strong (experimental strong drift)."), ECVF_Cheat);
}
