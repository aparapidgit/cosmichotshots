#include "Vehicle/HoverSim.h"

#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

namespace
{
	// Below this speed (cm/s) the slip angle is reported as zero: direction of travel is meaningless when standing.
	constexpr double MinSpeedForSlipAngle = 50.0;

	/** Torque that gives the body the requested angular acceleration (world space), using its real inertia. */
	FVector TorqueForAngularAcceleration(const Chaos::FRigidBodyHandle_Internal& Body, const FQuat& Rotation, const FVector& AngularAcceleration)
	{
		const FQuat MassRotation = Rotation * FQuat(Body.RotationOfMass());
		const FVector Inertia(Body.I());
		const FVector LocalAcceleration = MassRotation.UnrotateVector(AngularAcceleration);
		return MassRotation.RotateVector(LocalAcceleration * Inertia);
	}
}

float FHoverSimParams::GetAccelerationShare(float SpeedRatio) const
{
	const float Position = FMath::Clamp(SpeedRatio, 0.f, 1.f) * (AccelerationSamples - 1);
	const int32 Index = FMath::Min(FMath::FloorToInt32(Position), AccelerationSamples - 2);
	return FMath::Lerp(AccelerationBySpeed[Index], AccelerationBySpeed[Index + 1], Position - Index);
}

float FHoverSimParams::GetSteeringMultiplier(float SpeedRatio) const
{
	const float Position = FMath::Clamp(SpeedRatio / SteeringSampleRange, 0.f, 1.f) * (SteeringSamples - 1);
	const int32 Index = FMath::Min(FMath::FloorToInt32(Position), SteeringSamples - 2);
	return FMath::Lerp(SteeringBySpeed[Index], SteeringBySpeed[Index + 1], Position - Index);
}

void FHoverSim::Step(
	Chaos::FRigidBodyHandle_Internal& Body,
	const FHoverSimParams& Params,
	const FVehicleInputState& Input,
	bool bBoostPressed,
	bool bAbilityPressed,
	FHoverTraceFunction Trace,
	float DeltaTime,
	FHoverSimState& OutState)
{
	const FVector Location = Body.X();
	const FQuat Rotation = Body.R();
	// Not const: the drift kick and the boost exit from a drift change them during the step.
	FVector LinearVelocity = Body.V();
	FVector AngularVelocity = Body.W();
	const double Mass = Body.M();
	const FVector CenterOfMass = Location + Rotation.RotateVector(Body.CenterOfMass());
	const FVector Forward = Rotation.GetForwardVector();
	const FVector Right = Rotation.GetRightVector();
	const FVector Up = Rotation.GetUpVector();

	const int32 NumPoints = Params.HoverPoints.Num();

	OutState.Points.SetNum(NumPoints, EAllowShrinking::No);
	OutState.PointsOverGround = 0;
	OutState.Location = Location;
	OutState.Velocity = LinearVelocity;
	OutState.DeltaTime = DeltaTime;

	// ------------------------------------------------------------------ Hover
	// Spring and damper from frequency and damping ratio, so the feel does not change with mass.
	// k = m * w^2, c = 2 * zeta * m * w, shared equally by all points.
	const double AngularFrequency = UE_DOUBLE_TWO_PI * Params.HoverFrequency;
	const double PointShare = NumPoints > 0 ? 1.0 / NumPoints : 0.0;
	const double Stiffness = Mass * FMath::Square(AngularFrequency) * PointShare;
	const double Damping = 2.0 * Params.HoverDampingRatio * Mass * AngularFrequency * PointShare;

	// The spring is longer than the ride height by the amount gravity compresses it at rest,
	// so the resting clearance is exactly RideHeight.
	const double RestCompression = AngularFrequency > UE_DOUBLE_SMALL_NUMBER
		? Params.GravityAcceleration / FMath::Square(AngularFrequency)
		: 0.0;
	const double SpringLength = Params.RideHeight + RestCompression;

	// The sweep starts above the point (inside the body) so it still works when the body is very low.
	const double StartLift = Params.TraceRadius;
	const double SweepLength = StartLift + SpringLength + Params.GroundedExtraReach - Params.TraceRadius;

	double HeightSum = 0.0;

	for (int32 Index = 0; Index < NumPoints; ++Index)
	{
		FHoverPointState& Point = OutState.Points[Index];

		const FVector WorldPoint = Location + Rotation.RotateVector(Params.HoverPoints[Index]);
		const FVector Start = WorldPoint + Up * StartLift;
		const FVector End = Start - Up * SweepLength;

		Point.WorldPosition = WorldPoint;
		Point.TraceEnd = End;
		Point.Compression = 0.f;

		float Distance = 0.f;
		Point.bOverGround = Trace(Start, End, Params.TraceRadius, Distance);
		if (!Point.bOverGround)
		{
			Point.Height = 0.f;
			continue;
		}

		// Sphere centre travelled Distance from Start; the surface is one radius further.
		const double Height = Distance - StartLift + Params.TraceRadius;
		Point.Height = static_cast<float>(Height);
		HeightSum += Height;
		++OutState.PointsOverGround;

		const double Compression = SpringLength - Height;
		if (Compression <= 0.0)
		{
			continue;
		}
		Point.Compression = static_cast<float>(Compression);

		// Velocity of this point along the push direction (positive = moving away from the ground).
		const FVector PointVelocity = LinearVelocity + FVector::CrossProduct(AngularVelocity, WorldPoint - CenterOfMass);
		const double ClosingSpeed = FVector::DotProduct(PointVelocity, Up);

		// A hover thruster only pushes, it never pulls the car down.
		const double ForceMagnitude = FMath::Max(0.0, Stiffness * Compression - Damping * ClosingSpeed);
		const FVector Force = Up * ForceMagnitude;

		Body.AddForce(Force);
		Body.AddTorque(FVector::CrossProduct(WorldPoint - CenterOfMass, Force));
	}

	const bool bGrounded = OutState.PointsOverGround >= Params.MinGroundedPoints;
	OutState.bGrounded = bGrounded;
	OutState.AverageHeight = OutState.PointsOverGround > 0
		? static_cast<float>(HeightSum / OutState.PointsOverGround)
		: -1.f;

	// ---------------------------------------------------------------- Gravity
	// Custom gravity (engine gravity is disabled on the body). Stronger in the air.
	const double GravityScale = bGrounded ? 1.0 : Params.AirGravityMultiplier;
	Body.AddForce(FVector::DownVector * (Mass * Params.GravityAcceleration * GravityScale));

	// ------------------------------------------------------------------ Drive
	double ForwardSpeed = FVector::DotProduct(LinearVelocity, Forward);
	double LateralSpeed = FVector::DotProduct(LinearVelocity, Right);

	const double SlipAngle = LinearVelocity.SizeSquared() > FMath::Square(MinSpeedForSlipAngle)
		? FMath::RadiansToDegrees(FMath::Atan2(LateralSpeed, FMath::Abs(ForwardSpeed)))
		: 0.0;
	const double SteerInput = FMath::Clamp(Input.Steer, -1.f, 1.f);

	// --------------------------------------------------------- Control loss
	// A strong hit (wobble, spin-out) briefly weakens grip and steering. A drift cannot survive it.
	const bool bControlLoss = OutState.ControlLossTimeRemaining > 0.f;
	OutState.ControlLossTimeRemaining = FMath::Max(OutState.ControlLossTimeRemaining - DeltaTime, 0.f);
	double ControlGripScale = bControlLoss ? Params.ControlLossGripMultiplier : 1.0;
	double ControlSteerScale = bControlLoss ? Params.ControlLossSteerMultiplier : 1.0;

	FDriftBoostState& DriftBoost = OutState.DriftBoost;

	// ------------------------------------------------------- Drift overslide
	// A drift is a controlled slide only up to a critical slip angle. Past it the car loses part
	// of its grip and steering and keeps sliding on inertia. The loss stays at full strength while
	// the slide is still past the critical angle, then fades out as the car stabilises.
	const bool bPastCriticalAngle = FMath::Abs(SlipAngle) > Params.DriftCriticalSlipAngle;
	const bool bOversliding = DriftBoost.OverslideTimeRemaining > 0.f;
	if (bGrounded && bPastCriticalAngle && (DriftBoost.bDrifting || bOversliding))
	{
		DriftBoost.OverslideTimeRemaining = Params.DriftRecoveryTime;
		// The drift is over; a new one needs a fresh press of a drift button.
		DriftBoost.bDriftNeedsNewPress = true;
	}
	else
	{
		DriftBoost.OverslideTimeRemaining = FMath::Max(DriftBoost.OverslideTimeRemaining - DeltaTime, 0.f);
	}
	if (!Input.bDriftLeft && !Input.bDriftRight)
	{
		DriftBoost.bDriftNeedsNewPress = false;
	}

	// 1 right after losing control, fading to 0 when control is fully back.
	const double Overslide = Params.DriftRecoveryTime > UE_SMALL_NUMBER
		? FMath::Clamp(DriftBoost.OverslideTimeRemaining / Params.DriftRecoveryTime, 0.f, 1.f)
		: 0.0;
	ControlGripScale *= FMath::Lerp(1.0, static_cast<double>(Params.OverslideGripMultiplier), Overslide);
	ControlSteerScale *= FMath::Lerp(1.0, static_cast<double>(Params.OverslideSteerMultiplier), Overslide);

	// ---------------------------------------------------------- Drift state
	if (bControlLoss || Overslide > 0.0)
	{
		DriftBoost.bDrifting = false;
		DriftBoost.DriftDirection = 0.f;
	}
	else if (!DriftBoost.bDrifting)
	{
		// The button picks the direction: left button drifts left, right button drifts right.
		// A drift needs exactly one of them, the ground and enough speed. Both pressed together start nothing.
		if (Input.bDriftLeft != Input.bDriftRight && !DriftBoost.bDriftNeedsNewPress && bGrounded && ForwardSpeed >= Params.DriftMinSpeed)
		{
			DriftBoost.bDrifting = true;
			DriftBoost.DriftDirection = Input.bDriftRight ? 1.f : -1.f;
			// The second turn: a drift to the other side right after the one before.
			DriftBoost.bDriftSwitched = DriftBoost.LastDriftDirection != 0.f && DriftBoost.DriftDirection != DriftBoost.LastDriftDirection
				&& DriftBoost.SinceLastDrift <= Params.DriftSwitchWindow;

			// A drift can start strong right away (strong drift, see below): its kick is stronger too.
			const bool bStartsStrong = Input.bDriftStrong && (Params.DriftStrongYawScale > 1.f || Params.DriftStrongSlideScale > 1.f);
			DriftBoost.bDriftStrong = bStartsStrong;

			// Start kick: the nose snaps into the slide at once instead of easing into it.
			if (Params.DriftStartYawKick > 0.f)
			{
				const double KickScale = bStartsStrong ? Params.DriftStrongYawScale : 1.0;
				AngularVelocity += Up * (DriftBoost.DriftDirection * Params.DriftStartYawKick * KickScale);
				Body.SetW(AngularVelocity);
			}
		}
	}
	else
	{
		// A running drift lasts while ITS button is held; pressing the other one as well changes nothing.
		const bool bOwnButtonHeld = DriftBoost.DriftDirection > 0.f ? Input.bDriftRight : Input.bDriftLeft;
		if (!bOwnButtonHeld || ForwardSpeed < Params.DriftEndSpeed)
		{
			DriftBoost.bDrifting = false;
			DriftBoost.DriftDirection = 0.f;
		}
	}

	// Strong drift: the drift turns faster and slides harder. A running drift that turns strong gets the
	// start kick again so the step up is felt (one that STARTS strong got its kick above). Lasts until the drift ends.
	const bool bStrongDriftAllowed = Params.DriftStrongYawScale > 1.f || Params.DriftStrongSlideScale > 1.f;
	if (DriftBoost.bDrifting && Input.bDriftStrong && bStrongDriftAllowed && !DriftBoost.bDriftStrong)
	{
		DriftBoost.bDriftStrong = true;
		if (Params.DriftStartYawKick > 0.f)
		{
			AngularVelocity += Up * (DriftBoost.DriftDirection * Params.DriftStartYawKick);
			Body.SetW(AngularVelocity);
		}
	}
	if (!DriftBoost.bDrifting)
	{
		DriftBoost.bDriftStrong = false;
	}

	if (DriftBoost.bDrifting)
	{
		DriftBoost.LastDriftDirection = DriftBoost.DriftDirection;
		DriftBoost.SinceLastDrift = 0.f;
	}
	else
	{
		DriftBoost.bDriftSwitched = false;
		DriftBoost.SinceLastDrift += static_cast<float>(DeltaTime);
	}

	// Drifting fills the boost meter; a bigger slide fills it faster, a faster car too, and a drift that
	// switched sides from the one before more still. No charge in the air.
	if (DriftBoost.bDrifting && bGrounded)
	{
		const double SlideAmount = FMath::Clamp(FMath::Abs(SlipAngle) / Params.DriftFullChargeSlipAngle, 0.0, 1.0);
		const double StrongScale = DriftBoost.bDriftStrong ? Params.DriftStrongChargeScale : 1.0;
		const double SwitchScale = DriftBoost.bDriftSwitched ? Params.DriftSwitchChargeScale : 1.0;
		const double SpeedScale = Params.DriftChargeHighSpeed > Params.DriftChargeLowSpeed
			? FMath::GetMappedRangeValueClamped(FVector2D(Params.DriftChargeLowSpeed, Params.DriftChargeHighSpeed),
				FVector2D(Params.DriftChargeLowSpeedScale, Params.DriftChargeHighSpeedScale), ForwardSpeed)
			: 1.0;
		DriftBoost.BoostCharge += static_cast<float>(Params.DriftChargeRate * StrongScale * SwitchScale * SpeedScale * SlideAmount * DeltaTime);
	}

	// ------------------------------------------------------------- Close pass
	// One sweep to each side from the body's centre measures the gap between the side of the body
	// and the nearest wall or obstacle (the trace only sees geometry that blocks vehicles, never
	// other cars). Driving fast close to it fills the meter; closer = faster. Touching it (here, or
	// a hit reported by the impact component) stops charging for a moment, so scraping pays nothing.
	OutState.WallClearance = -1.f;
	const double ProbeReach = Params.BodyHalfWidth + Params.ClosePassMaxDistance;
	for (int32 Side = 0; Side < FHoverSimState::NumWallProbes; ++Side)
	{
		FWallProbeState& Probe = OutState.WallProbes[Side];
		const double SideSign = Side == 0 ? -1.0 : 1.0;
		Probe.Start = Location;
		Probe.End = Location + Right * (SideSign * (ProbeReach - Params.ClosePassTraceRadius));
		Probe.Clearance = -1.f;

		float Distance = 0.f;
		if (Trace(Probe.Start, Probe.End, Params.ClosePassTraceRadius, Distance))
		{
			// The sphere centre stopped Distance from the body's centre; the wall is one radius further.
			Probe.Clearance = static_cast<float>(FMath::Max(Distance + Params.ClosePassTraceRadius - Params.BodyHalfWidth, 0.0));
			if (OutState.WallClearance < 0.f || Probe.Clearance < OutState.WallClearance)
			{
				OutState.WallClearance = Probe.Clearance;
			}
		}
	}

	const bool bWallInReach = OutState.WallClearance >= 0.f;
	if (bWallInReach && OutState.WallClearance <= Params.ClosePassContactDistance)
	{
		DriftBoost.ClosePassLockoutRemaining = FMath::Max(DriftBoost.ClosePassLockoutRemaining, Params.ClosePassHitLockout);
	}
	else
	{
		DriftBoost.ClosePassLockoutRemaining = FMath::Max(DriftBoost.ClosePassLockoutRemaining - DeltaTime, 0.f);
	}

	DriftBoost.bClosePassCharging = false;
	if (bWallInReach && bGrounded && ForwardSpeed >= Params.ClosePassMinSpeed && DriftBoost.ClosePassLockoutRemaining <= 0.f)
	{
		// 0 at the far edge of the range, 1 at the full-rate distance or closer.
		const double RangeLength = FMath::Max(static_cast<double>(Params.ClosePassMaxDistance - Params.ClosePassFullDistance), UE_DOUBLE_KINDA_SMALL_NUMBER);
		const double Closeness = FMath::Clamp((Params.ClosePassMaxDistance - OutState.WallClearance) / RangeLength, 0.0, 1.0);
		if (Closeness > 0.0)
		{
			DriftBoost.BoostCharge += static_cast<float>(Params.ClosePassChargeRate * Closeness * DeltaTime);
			DriftBoost.bClosePassCharging = true;
		}
	}

	if (Params.bInfiniteBoost)
	{
		DriftBoost.BoostCharge = FDriftBoostState::MaxBoostCharge;
	}
	DriftBoost.BoostCharge = FMath::Clamp(DriftBoost.BoostCharge, 0.f, FDriftBoostState::MaxBoostCharge);

	// -------------------------------------------------------- Active ability
	// The ability button spends one whole segment of the meter. The abilities themselves do not
	// exist yet (Phase 3); AbilityUseCount is what an ability system will react to.
	const float SegmentSize = FDriftBoostState::MaxBoostCharge / FMath::Max(Params.BoostSegments, 1);
	if (bAbilityPressed && DriftBoost.BoostCharge >= SegmentSize - UE_KINDA_SMALL_NUMBER)
	{
		DriftBoost.BoostCharge = FMath::Max(DriftBoost.BoostCharge - SegmentSize, 0.f);
		++DriftBoost.AbilityUseCount;
	}

	// ---------------------------------------------------------- Boost state
	// Boost runs while the button is held and drains the meter continuously.
	double BoostKickAcceleration = 0.0;
	const bool bJetBoosting = DriftBoost.IsJetBoosting();
	// A car that spins without control (an item hit, an ability, a zone) has no boost: a running one ends,
	// the button starts none, and a free boost does not push until the spin is over (its time runs on).
	const bool bSpinning = OutState.SpinTimeRemaining > 0.f;
	if (bSpinning)
	{
		DriftBoost.bBoosting = false;
	}
	if (bJetBoosting)
	{
		// Jet Boost (item): the same push as the boost, for its own time and without touching the meter.
		// The boost from the meter does not run on top of it; it needs a new press afterwards.
		DriftBoost.bBoosting = false;
		if (DriftBoost.bJetBoostKickPending && !bSpinning)
		{
			DriftBoost.bJetBoostKickPending = false;
			++DriftBoost.JetBoostCount;
			BoostKickAcceleration = DeltaTime > UE_SMALL_NUMBER ? Params.BoostImpulse / DeltaTime : 0.0;
		}
		DriftBoost.JetBoostTimeRemaining = FMath::Max(DriftBoost.JetBoostTimeRemaining - DeltaTime, 0.f);
	}
	else if (!DriftBoost.bBoosting)
	{
		// Starting costs a little and needs a minimum charge, so tapping the button cannot farm the kick.
		// Only a new press starts a boost: a button kept held after the meter ran dry (or pressed while
		// it was too low) starts nothing, even once drifting refills the meter.
		if (bBoostPressed && !bSpinning && DriftBoost.BoostCharge >= FMath::Max(Params.BoostMinStartCharge, Params.BoostStartCost))
		{
			DriftBoost.bBoosting = true;
			DriftBoost.BoostCharge -= Params.BoostStartCost;
			++DriftBoost.BoostCount;

			// The kick: an instant speed gain, delivered as one step of acceleration.
			BoostKickAcceleration = DeltaTime > UE_SMALL_NUMBER ? Params.BoostImpulse / DeltaTime : 0.0;

			// A boost started in a drift pulls the car out of it: the drift ends and most of the sideways
			// slide is turned into the nose's direction, speed kept. A new drift needs a new press.
			if (DriftBoost.bDrifting && Params.DriftBoostExitAlign > 0.f)
			{
				DriftBoost.bDrifting = false;
				DriftBoost.DriftDirection = 0.f;
				DriftBoost.bDriftNeedsNewPress = true;
				++DriftBoost.DriftBoostExitCount;
				DriftBoost.bDriftStrong = false;

				const double UpSpeed = FVector::DotProduct(LinearVelocity, Up);
				const FVector Planar = LinearVelocity - Up * UpSpeed;
				const double PlanarSpeed = Planar.Size();
				const FVector Aligned = Forward * (ForwardSpeed >= 0.0 ? PlanarSpeed : -PlanarSpeed);
				const FVector NewPlanar = FMath::Lerp(Planar, Aligned, static_cast<double>(Params.DriftBoostExitAlign)).GetSafeNormal() * PlanarSpeed;

				LinearVelocity = NewPlanar + Up * UpSpeed;
				Body.SetV(LinearVelocity);
				ForwardSpeed = FVector::DotProduct(LinearVelocity, Forward);
				LateralSpeed = FVector::DotProduct(LinearVelocity, Right);
			}
		}
	}
	else if (!Input.bBoost || DriftBoost.BoostCharge <= 0.f)
	{
		DriftBoost.bBoosting = false;
	}

	const bool bBoosting = (DriftBoost.bBoosting || bJetBoosting) && !bSpinning;
	if (DriftBoost.bBoosting && !Params.bInfiniteBoost)
	{
		DriftBoost.BoostCharge = FMath::Max(DriftBoost.BoostCharge - Params.BoostDrainRate * DeltaTime, 0.f);
	}

	// While boosting the car pushes at full throttle towards a higher top speed.
	const double MaxSpeed = bBoosting ? FMath::Max(Params.BoostMaxSpeed, Params.MaxSpeed) : Params.MaxSpeed;
	const double Acceleration = bBoosting ? Params.Acceleration * Params.BoostAccelMultiplier : Params.Acceleration;

	// A car spinning from an item hit has little thrust: it wins its speed back only once it has straightened.
	const double ThrustShare = OutState.SpinTimeRemaining > 0.f ? OutState.SpinThrustShare : 1.0;
	const double Throttle = (bBoosting ? 1.0 : FMath::Clamp(Input.Throttle, 0.f, 1.f)) * ThrustShare;
	const double Brake = FMath::Clamp(Input.Brake, 0.f, 1.f);

	double DriveAcceleration = 0.0;

	if (Throttle > 0.0)
	{
		const double SpeedRatio = FMath::Clamp(ForwardSpeed / MaxSpeed, 0.0, 1.0);
		// The acceleration curve (tuning asset) fades the pull towards top speed.
		DriveAcceleration += Acceleration * Throttle * Params.GetAccelerationShare(static_cast<float>(SpeedRatio));
	}

	if (Brake > 0.0)
	{
		if (ForwardSpeed > Params.BrakeToReverseSpeed)
		{
			DriveAcceleration -= Params.BrakeDeceleration * Brake;
		}
		else
		{
			const double ReverseRatio = FMath::Clamp(-ForwardSpeed / Params.ReverseMaxSpeed, 0.0, 1.0);
			// Reversing is thrust too: a spinning car has little of it, a car stopped in a vortex's eye none.
			DriveAcceleration -= Params.ReverseAcceleration * Brake * ThrustShare * (1.0 -FMath::Pow(ReverseRatio, static_cast<double>(Params.AccelFalloffExponent)));
		}
	}

	if (!bGrounded)
	{
		DriveAcceleration *= Params.AirThrustMultiplier;
	}

	// Drag only acts on the ground: in the air the car keeps its momentum.
	if (bGrounded)
	{
		if (Throttle <= 0.0 && Brake <= 0.0)
		{
			DriveAcceleration -= ForwardSpeed * Params.CoastDrag;
		}
		if (ForwardSpeed > MaxSpeed)
		{
			DriveAcceleration -= (ForwardSpeed - MaxSpeed) * Params.OverspeedDrag;
		}
	}

	Body.AddForce(Forward * ((DriveAcceleration + BoostKickAcceleration) * Mass));

	// ------------------------------------------------------------------- Grip
	// Sideways velocity damping. This is what makes the hovercar hold a line instead of sliding.
	// Drifting lowers it, so the car slides.
	if (bGrounded)
	{
		const double Grip = (DriftBoost.bDrifting ? Params.DriftGrip : Params.LateralGrip) * ControlGripScale;
		Body.AddForce(Right * (-LateralSpeed * Grip * Mass));
		// Track zones that pull or push (Magnetonium, Dust Vortex, Arrows Pad).
		Body.AddForce(Params.ExternalAcceleration * Mass);

		// Drift slide (DriftStickSlide): the drift's side is picked once, at its start; from then on the
		// stick's direction pushes the car sideways that way, so the stick moves the car across the road.
		double SlideAcceleration = 0.0;
		if (DriftBoost.bDrifting && Params.DriftStickSlide > 0.f)
		{
			SlideAcceleration = SteerInput * Params.DriftStickSlide * (DriftBoost.bDriftStrong ? Params.DriftStrongSlideScale : 1.f);
			Body.AddForce(Right * (SlideAcceleration * Mass));
		}

		// Drift keeps speed (DriftKeepSpeed): the sideways forces of a drift (the grip that bends its slide,
		// and the stick's slide when it pushes against the slide) also brake the car. Give that share back
		// along the direction of travel, so a drift costs no speed against driving straight. Never above
		// the current top speed.
		if (DriftBoost.bDrifting && Params.DriftKeepSpeed > 0.f)
		{
			const FVector Planar = LinearVelocity - Up * FVector::DotProduct(LinearVelocity, Up);
			const double PlanarSpeed = Planar.Size();
			if (PlanarSpeed > UE_DOUBLE_KINDA_SMALL_NUMBER && PlanarSpeed < MaxSpeed)
			{
				// Sideways acceleration projected on the direction of travel: negative = it slows the car.
				const double SidewaysAcceleration = -LateralSpeed * Grip + SlideAcceleration;
				const double SpeedChangeRate = SidewaysAcceleration * LateralSpeed / PlanarSpeed;
				if (SpeedChangeRate < 0.0)
				{
					Body.AddForce(Planar / PlanarSpeed * (-SpeedChangeRate * Params.DriftKeepSpeed * Mass));
				}
			}
		}
	}

	// --------------------------------------------------------------- Steering
	// Drive the turn rate around the car's up axis towards the requested rate.
	const double YawRate = FVector::DotProduct(AngularVelocity, Up);
	const float SpeedRatioForSteering = static_cast<float>(FMath::Abs(ForwardSpeed) / Params.MaxSpeed);

	// A drift always turns the way it was started: the stick only widens or tightens the line.
	double EffectiveSteer = SteerInput;
	double YawRateScale = 1.0;
	if (DriftBoost.bDrifting)
	{
		const double IntoDrift = (SteerInput * DriftBoost.DriftDirection + 1.0) * 0.5; // 0 = against, 1 = fully into
		EffectiveSteer = DriftBoost.DriftDirection * FMath::Lerp(static_cast<double>(Params.DriftMinTurn), 1.0, IntoDrift);
		YawRateScale = Params.DriftYawMultiplier * (DriftBoost.bDriftStrong ? Params.DriftStrongYawScale : 1.f);
	}

	double TargetYawRate = EffectiveSteer * YawRateScale * ControlSteerScale * Params.MaxYawRate * Params.GetSteeringMultiplier(SpeedRatioForSteering);
	if (Params.bInvertSteeringInReverse && ForwardSpeed < -Params.BrakeToReverseSpeed)
	{
		TargetYawRate = -TargetYawRate;
	}
	if (!bGrounded)
	{
		TargetYawRate *= Params.AirSteeringMultiplier;
	}

	// During control loss the car also holds its heading less firmly, so a spin-out can actually spin.
	FVector AngularAcceleration = Up * ((TargetYawRate - YawRate) * Params.YawResponse * ControlSteerScale);

	// ------------------------------------------------------------ Air control
	// On the ground the hover points keep the car level with the surface. In the air nothing does,
	// so level pitch and roll towards the horizon to land flat.
	if (!bGrounded)
	{
		const FVector LevelError = FVector::CrossProduct(Up, FVector::UpVector);
		const FVector PitchRollVelocity = AngularVelocity - Up * YawRate;
		AngularAcceleration += LevelError * Params.AirLevelStrength - PitchRollVelocity * Params.AirLevelDamping;
	}

	Body.AddTorque(TorqueForAngularAcceleration(Body, Rotation, AngularAcceleration));

	// ------------------------------------------------------------------ State
	OutState.ForwardSpeed = static_cast<float>(ForwardSpeed);
	OutState.LateralSpeed = static_cast<float>(LateralSpeed);
	OutState.YawRate = static_cast<float>(FMath::RadiansToDegrees(YawRate));
	OutState.SlipAngle = static_cast<float>(SlipAngle);
	OutState.Yaw = static_cast<float>(Rotation.Rotator().Yaw);
}
