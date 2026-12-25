// How the athlete stands and steps: what push it needs from the ground, and what its legs do to get it.
#include "Athlete.h"
#include "AthleteParts.h"
#include "Balance.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// Live tuning from the console while the game runs.
	TAutoConsoleVariable<float> CVarPressureGain(TEXT("lev.PressureGain"), 0.8f, TEXT("How far past the capture point the feet press to bring it back, metres per metre."));
	TAutoConsoleVariable<float> CVarHeightRate(TEXT("lev.HeightRate"), 10.f, TEXT("How briskly the legs hold the body's height, per second."));
	TAutoConsoleVariable<float> CVarTrunkRate(TEXT("lev.TrunkRate"), 8.f, TEXT("How briskly the legs level the trunk, per second."));
	TAutoConsoleVariable<float> CVarStepSeconds(TEXT("lev.StepSeconds"), 0.22f, TEXT("How long a catching step takes."));
	TAutoConsoleVariable<float> CVarReaction(TEXT("lev.Reaction"), 0.1f, TEXT("How long the body must be out of balance before it decides to step, seconds."));

	constexpr double PushDamping = 0.02;   // of a leg pushing on the ground, seconds. Low, so the force arrives as planned
	constexpr double SwingDamping = 0.02;  // of a leg in the air, seconds. Low, so it can move fast
	constexpr double PoseShare = 0.1;      // how firmly a pushing leg also holds its pose
	constexpr double TrunkInertia = 12;    // kg*m^2, about what the legs have to turn to level the upper body

	// How far the pressure under one foot can move from its middle, m.
	constexpr double ToeReach = 0.13;
	constexpr double HeelReach = 0.10;
	constexpr double EdgeReach = 0.03;

	constexpr float TrimRate = 2.f;        // how fast a lasting lean is learned away, per second

	// The body steps once its capture point is this far outside the line between its feet, m.
	constexpr double StepForward = 0.14;
	constexpr double StepBackward = 0.08;
	constexpr double StepSideways = 0.045;

	// Catching steps.
	constexpr double FootShare = 0.85;     // how much of the standing foot's help to count on when planning a landing
	constexpr double MaxReach = 0.25;      // furthest a foot lands from under the body, m
	constexpr double MinStanceWidth = 0.17;
	constexpr double FootClearance = 0.12; // m
	constexpr double StepCrouch = 0.045;   // m
	constexpr double StandCrouch = 0.015;
	constexpr double LowCrouch = 0.15;     // with the pads all the way down. Any lower and a tackler's second arm misses
	constexpr double LowBendDeg = 20;      // of the trunk, with the pads all the way down
	constexpr float MinPlantedSeconds = 0.05f;

	// With the hips below this the body is falling, m.
	constexpr double CollapsedM = 0.65;
	constexpr double LowestM = 0.5;        // about the height of the knees
	constexpr float ShakySeconds = 1.5f; // that someone who got up takes short, careful steps

	// Once steady, bring the feet back together.
	constexpr double RestingWidth = 0.20;
	constexpr double OddStance = 0.10;     // how far from a resting stance is worth a step, m
	constexpr double WideStance = 0.40;    // too far to bring together in one step, m
	constexpr double ShiftSpeed = 0.5;     // of the weight moving over one foot, m/s
	constexpr double ShiftSink = 0.6;      // how far ahead of the weight shift the body sinks, as a share of the way
	constexpr float GatherSeconds = 0.3f;

	FVector2D Clamped(const FVector2D& Vector, double Length)
	{
		return Vector.GetSafeNormal() * FMath::Min(Vector.Size(), Length);
	}
}

void AAthlete::PlantFeet()
{
	const FSense Body = Sense();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		StandingSpot[Side] = FVector2D(Body.Ankle[Side]);
	}
}

void AAthlete::AimLeg(int32 Side, const FQuat& PelvisRotation, const FVector& Hip, const FVector& Ankle, const FQuat& FootRotation)
{
	const ::Balance::FLegPose Leg = SolveLeg(Hip, Ankle);
	const double Damping = SwingDamping;
	AimJoint(Thighs[Side], PelvisRotation.Inverse() * Leg.Thigh, 1, Damping);
	AimJoint(Shanks[Side], Leg.Thigh.Inverse() * Leg.Shank, 1, Damping);
	AimJoint(Feet[Side], Leg.Shank.Inverse() * FootRotation, 1, Damping);
}

void AAthlete::PushLeg(int32 Side, const FQuat& PelvisRotation, const FVector& Hip, const FVector& Ankle, const FVector& PressureM, const FVector& ForceN, double HoldPose, float DeltaSeconds, const FQuat& FootRotation, const FVector& TurnNm)
{
	const double HalfFrame = 0.5 * DeltaSeconds;
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const ::Balance::FLegPose Leg = SolveLeg(Hip, Ankle);
	const ESegment Chain[3] = {Thighs[Side], Shanks[Side], Feet[Side]};
	const FQuat Poses[3] = {PelvisRotation.Inverse() * Leg.Thigh, Leg.Thigh.Inverse() * Leg.Shank, Leg.Shank.Inverse() * FootRotation};
	for (int32 Link = 0; Link < 3; ++Link)
	{
		const FSegmentPlan& Segment = Plan[Chain[Link]];
		const FTransform Bone = Parts[Chain[Link]]->GetComponentTransform();
		const FQuat Parent = Parts[Segment.Parent]->GetComponentQuat();
		const FVector JointSpot = Bone.GetLocation() * SimUnits::MPerCm + Bone.GetRotation().RotateVector(Segment.Joint - Segment.Centre);

		// For the ground to push back with this force, each joint has to hold against its turning effect.
		const FVector TorqueNm = -FVector::CrossProduct(PressureM - JointSpot, ForceN) - TurnNm;
		// The target stays put for the whole frame while the joint moves, so aim from where the joint will be halfway.
		const FVector Spin = Parts[Chain[Link]]->GetPhysicsAngularVelocityInRadians() - Parts[Segment.Parent]->GetPhysicsAngularVelocityInRadians();
		const FQuat Now = FQuat::MakeFromRotationVector(Parent.UnrotateVector(Spin) * HalfFrame) * Parent.Inverse() * Bone.GetRotation();
		FQuat ToPose = Poses[Link] * Now.Inverse();
		ToPose.EnforceShortestArcWith(FQuat::Identity);
		const FVector Turn = Parent.UnrotateVector(TorqueNm) / Segment.StiffnessNm + ToPose.ToRotationVector() * HoldPose;
		AimJoint(Chain[Link], FQuat::MakeFromRotationVector(Turn) * Now, 1, FMath::Lerp(PushDamping, DampingTime, HoldPose));
	}
}

::Balance::FLegPose AAthlete::SolveLeg(const FVector& Hip, const FVector& Ankle) const
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	return ::Balance::SolveLeg(Hip, Ankle, Heading, Plan[ThighL].Joint.Z - Plan[ShankL].Joint.Z, Plan[ShankL].Joint.Z - Plan[FootL].Joint.Z);
}

FQuat AAthlete::FlatFoot() const
{
	return FRotationMatrix::MakeFromXZ(Heading, FVector::UpVector).ToQuat();
}

AAthlete::FSense AAthlete::Sense() const
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	FSense Body;
	Body.Mass = CentreOfMass() * SimUnits::MPerCm;
	Body.Velocity = CentreOfMassVelocity() * SimUnits::MPerCm;
	Body.Pelvis = Parts[Pelvis]->GetComponentLocation() * SimUnits::MPerCm;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FSegmentPlan& Foot = Plan[Feet[Side]];
		const FTransform Transform = Parts[Feet[Side]]->GetComponentTransform();
		const FVector Centre = Transform.GetLocation() * SimUnits::MPerCm;
		const FQuat Rotation = Transform.GetRotation();
		Body.Foot[Side] = FVector2D(Centre);
		Body.Ankle[Side] = Centre + Rotation.RotateVector(Foot.Joint - Foot.Centre);
		const FVector Half = Foot.Size * 0.5;
		Body.Sole[Side] = Centre.Z - FMath::Abs(Rotation.GetAxisX().Z) * Half.X - FMath::Abs(Rotation.GetAxisY().Z) * Half.Y - FMath::Abs(Rotation.GetAxisZ().Z) * Half.Z;
	}
	Body.Ground = bRunning || !bUp ? GroundHeight(Body) : SwingSide == INDEX_NONE ? FMath::Min(Body.Sole[0], Body.Sole[1]) : Body.Sole[1 - SwingSide];
	Body.Height = FMath::Max(0.3, Body.Mass.Z - Body.Ground);
	Body.Capture = ::Balance::CapturePoint(FVector2D(Body.Mass), FVector2D(Body.Velocity), Body.Height);
	return Body;
}

FVector2D AAthlete::ChooseLanding(const FSense& Body, int32 Swing, double SecondsLeft, double& Miss) const
{
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Stance = Body.Foot[1 - Swing];
	const FVector2D Lean = Body.Capture - Stance;
	// Plan on less help from the standing foot than it can give at best. A step that is too long is easier to fix than one too short.
	const FVector2D Pressure = Stance + (Forward * FMath::Clamp(Lean | Forward, -HeelReach, ToeReach) + Right * FMath::Clamp(Lean | Right, -EdgeReach, EdgeReach)) * FootShare;

	const FVector2D Wanted = ::Balance::PredictCapture(Body.Capture, Pressure, Body.Height, SecondsLeft);

	// Legs do not pass through each other, and they are only so long.
	FVector2D Place = Wanted;
	const double Width = ((Place - Stance) | Right) * Outward[Swing];
	Place += Right * Outward[Swing] * FMath::Max(0.0, MinStanceWidth - Width);
	const FVector2D BodyThen = ::Balance::PredictMass(FVector2D(Body.Mass), FVector2D(Body.Velocity), Pressure, Body.Height, SecondsLeft);
	Place = BodyThen + Clamped(Place - BodyThen, MaxReach);
	Miss = FVector2D::Distance(Place, Wanted);
	return Place;
}

void AAthlete::StartStep(const FSense& Body)
{
	StepSeconds = CVarStepSeconds.GetValueOnGameThread();
	double Best = TNumericLimits<double>::Max();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		double Miss = 0;
		const FVector2D Place = ChooseLanding(Body, Side, StepSeconds, Miss);
		// Between equally good landings, use the foot that has been left behind.
		const double Cost = Miss - 0.1 * FVector2D::Distance(Body.Foot[Side], Place);
		if (Cost < Best)
		{
			Best = Cost;
			SwingSide = Side;
			Landing = Place;
		}
	}
	SwingStart = Body.Ankle[SwingSide];
	StepTime = 0.f;
	GatherSide = INDEX_NONE;
	++Steps;
}

void AAthlete::Gather(const FSense& Body, float DeltaSeconds)
{
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Stance = Body.Foot[1] - Body.Foot[0];
	const FVector2D Odd(Stance | Forward, (Stance | Right) - RestingWidth);
	if (GatherSide == INDEX_NONE)
	{
		if (Odd.Size() > OddStance && PlantedTime > 0.7f && Balance.Size() < 0.1 && Body.Velocity.Size2D() < 0.08)
		{
			GatherSide = Odd.X > 0 ? 0 : 1; // the foot behind catches up
			GatherTime = 0.f;
		}
		return;
	}
	GatherTime += DeltaSeconds;

	// A very wide stance takes two steps: come halfway first. The body then falls gently towards the landing foot,
	// so it does not have to be all the way over the other one.
	const FVector2D Left = Odd.Size() > WideStance ? Odd * 0.5 : FVector2D::ZeroVector;
	const FVector2D Over = Body.Foot[1 - GatherSide];
	const FVector2D Off = Body.Capture - Over;
	if (FMath::Abs(Off | Forward) < 0.06 + 0.35 * FMath::Abs(Left.X) && FMath::Abs(Off | Right) < 0.06 + 0.35 * FMath::Abs(Left.Y))
	{
		SwingSide = GatherSide;
		SwingStart = Body.Ankle[SwingSide];
		Landing = Over + (Forward * Left.X + Right * (RestingWidth + Left.Y)) * Outward[SwingSide];
		StepSeconds = GatherSeconds;
		StepTime = 0.f;
	}
	else if (GatherTime > 4.f)
	{
		GatherSide = INDEX_NONE;
		PlantedTime = 0.f;
	}
}

void AAthlete::Think(float DeltaSeconds)
{
	FSense Body = Sense();
	HelpN = FVector::ZeroVector;
	HelpNm = FVector::ZeroVector;
	LegN = FVector::ZeroVector;
	PushedN = FVector::ZeroVector;
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D FromMiddle = Body.Capture - (Body.Foot[0] + Body.Foot[1]) * 0.5;
	Balance = FVector2D(FromMiddle | Forward, FromMiddle | Right);

	// Someone who gets low on purpose has further to go before he is falling.
	const double Collapsed = FMath::Max(CollapsedM - Lowered, LowestM);
	const bool bTipped = Parts[Pelvis]->GetUpVector().Z < 0.5 || Body.Pelvis.Z - Body.Ground < Collapsed;
	if (bUp && bTipped)
	{
		bUp = false;
		bFallen = true;
		bFellForward = FVector::DotProduct(Body.Velocity, Heading) > 0;
		SwingSide = INDEX_NONE;
		GatherSide = INDEX_NONE;
	}
	// A carrier who drives on comes straight out of his run, one leg close behind the other. If they could touch, the back one would never get past.
	if ((!bRunning && !bDriving) || !bUp)
	{
		LetLimbsTouch();
	}
	if (!bUp)
	{
		bBlocking = bDriving = false;
		Shaky = ShakySeconds;
		PoseFall(Body, DeltaSeconds);
		return;
	}
	Shaky = FMath::Max(0.f, Shaky - DeltaSeconds);
	const bool bBlock = WantsToBlock(Body);
	bDriving = !bBlock && WantsToDrive(Body);
	if (bBlock || bDriving)
	{
		if (!bBlocking)
		{
			StartBlock(Body);
			Body = Sense();
		}
		Block(Body, DeltaSeconds);
		return;
	}
	bBlocking = false;
	if (WantsToRun(Body) && !bRunning)
	{
		StartRun(Body);
		Body = Sense();
	}
	else if (bRunning && !WantsToRun(Body) && Body.Velocity.Size2D() < 0.8 && StanceSide != INDEX_NONE)
	{
		StopRun(Body);
		Body = Sense();
	}
	if (bRunning)
	{
		Run(Body, DeltaSeconds);
		return;
	}

	if (SwingSide != INDEX_NONE)
	{
		StepTime += DeltaSeconds;
		if (GatherSide != INDEX_NONE && FVector2D::Distance(Body.Capture, FMath::ClosestPointOnSegment2D(Body.Capture, Body.Foot[1 - SwingSide], Landing)) > 0.08)
		{
			GatherSide = INDEX_NONE; // losing balance: forget about being tidy and catch the fall
		}
		const bool bTouching = Body.Sole[SwingSide] - Body.Ground < 0.015;
		if ((StepTime > StepSeconds * 0.6 && bTouching) || StepTime > StepSeconds * 1.6)
		{
			SwingSide = INDEX_NONE;
			GatherSide = INDEX_NONE;
			PlantedTime = 0.f;
			OutsideTime = 0.f;
		}
		else if (GatherSide == INDEX_NONE && StepTime < StepSeconds * 0.8)
		{
			double Miss = 0;
			Landing = ChooseLanding(Body, SwingSide, StepSeconds - StepTime, Miss);
		}
	}
	else
	{
		PlantedTime += DeltaSeconds;
		const FVector2D Off = Body.Capture - FMath::ClosestPointOnSegment2D(Body.Capture, Body.Foot[0], Body.Foot[1]);
		const bool bOutside = (Off | Forward) > StepForward || (Off | Forward) < -StepBackward || FMath::Abs(Off | Right) > StepSideways;
		OutsideTime = bOutside ? OutsideTime + DeltaSeconds : 0.f;
		// The first step waits for the body to notice. After that it is already busy catching itself.
		if (bOutside && PlantedTime > MinPlantedSeconds && (OutsideTime >= CVarReaction.GetValueOnGameThread() || PlantedTime < 1.f))
		{
			StartStep(Body);
		}
		else
		{
			Gather(Body, DeltaSeconds);
		}
	}
	PoseUpright(Body, DeltaSeconds);
}

void AAthlete::PoseUpright(const FSense& Body, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const bool bStepping = SwingSide != INDEX_NONE;
	bAlert = GatherSide == INDEX_NONE && (bStepping || PlantedTime < 0.6f || Balance.Size() > 0.08);
	const FReadyStance Ready = GetReady(DeltaSeconds);
	const double Low = FMath::Max<double>(FMath::Clamp(Intent.PadLevel, 0.f, 1.f), Ready.Low);
	Crouch = FMath::FInterpTo(Crouch, static_cast<float>((bAlert ? StepCrouch : StandCrouch) + LowCrouch * Low), DeltaSeconds, 8.f);

	// Where the body should come to rest.
	const FVector2D Ride(Body.Pelvis);
	FVector2D Support = bStepping ? Body.Foot[1 - SwingSide] : (Body.Foot[0] + Body.Foot[1]) * 0.5;
	const bool bShifting = !bStepping && GatherSide != INDEX_NONE;
	if (bShifting)
	{
		Support = FMath::Lerp(Support, Body.Foot[1 - GatherSide], FMath::SmoothStep(0.0, FVector2D::Distance(Support, Body.Foot[1 - GatherSide]) / ShiftSpeed, static_cast<double>(GatherTime)));
	}
	// Standing still, slowly learn away any lasting lean.
	if (!bStepping && !bShifting && PlantedTime > 1.f)
	{
		Trim = Clamped(Trim + (Support - Body.Capture) * FMath::Min(1.f, DeltaSeconds * TrimRate), 0.05);
	}
	else
	{
		Trim = FVector2D::ZeroVector;
	}
	Support += Trim + Right * Ready.Aside;
	const FQuat PelvisAim = FRotationMatrix::MakeFromXZ(Heading, FVector::UpVector).ToQuat() * FQuat(FVector::RightVector, Ready.Tilt);
	const FQuat PelvisNow = Parts[Pelvis]->GetComponentQuat();

	// Stand as tall as the planted legs allow.
	FVector PelvisSpot(Ride, Body.Ground + Plan[Pelvis].Centre.Z - Crouch);
	const double StraightLeg = Plan[ThighL].Joint.Z - Plan[FootL].Joint.Z;
	const double AnkleHeight = Body.Ground + Plan[FootL].Joint.Z;
	const FVector2D ToAnkle = Forward * (Plan[FootL].Joint.X - Plan[FootL].Centre.X);
	const double SecondsLeft = bStepping ? FMath::Max(0.0f, StepSeconds - StepTime) : 0.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Sink during a step so the landing foot can reach the ground.
		const bool bSwing = Side == SwingSide;
		const FVector HipOffset = PelvisAim.RotateVector(Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre);
		const double LegLength = StraightLeg - 0.015; // keep some bend to push with
		// Look ahead to where the hip will be when this leg needs its length: at landing, or at the end of a push to the side.
		const FVector2D HipThen = (bSwing ? Ride + FVector2D(Body.Velocity) * SecondsLeft : bShifting ? FMath::Lerp(Ride, Body.Foot[1 - GatherSide], ShiftSink) : Ride) + FVector2D(HipOffset);
		const double Across = FVector2D::Distance(HipThen, bSwing ? Landing + ToAnkle : FVector2D(Body.Ankle[Side]));
		const double Tallest = AnkleHeight + FMath::Sqrt(FMath::Max(0.0, LegLength * LegLength - Across * Across)) - HipOffset.Z;
		PelvisSpot.Z = FMath::Max(Body.Ground + 0.8 - LowCrouch * Low, FMath::Min(PelvisSpot.Z, Tallest));
	}
	Lowered = LowCrouch * Low;

	// Press on the ground past the capture point to turn the body around. Split the weight so the pressure can get there.
	const FVector2D Press = Body.Capture + (Body.Capture - Support) * CVarPressureGain.GetValueOnGameThread();
	const FVector2D Span = Body.Foot[1] - Body.Foot[0];
	const double OnRight = bStepping ? 1 - SwingSide : FMath::Clamp(((Press - Body.Foot[0]) | Span) / FMath::Max(Span.SizeSquared(), 0.01), 0.0, 1.0);
	const double Load[2] = {1 - OnRight, OnRight};
	const FVector2D Off = Press - (Body.Foot[0] + Span * OnRight);
	const FVector2D UnderFoot = Forward * FMath::Clamp(Off | Forward, -HeelReach, ToeReach) + Right * FMath::Clamp(Off | Right, -EdgeReach, EdgeReach);
	const FVector2D Pressure = Body.Foot[0] + Span * OnRight + UnderFoot;

	// The push the whole body needs: hold its height, level its trunk, and tip about the pressure point.
	const double HeightRate = CVarHeightRate.GetValueOnGameThread();
	const double TrunkRate = CVarTrunkRate.GetValueOnGameThread();
	const double Up = FMath::Clamp(MassKg * (SimUnits::GravityMps2 + HeightRate * HeightRate * (PelvisSpot.Z - Body.Pelvis.Z) - 2 * HeightRate * Body.Velocity.Z), 0.2 * MassKg * SimUnits::GravityMps2, 2.5 * MassKg * SimUnits::GravityMps2);
	FQuat ToUpright = PelvisAim * PelvisNow.Inverse();
	ToUpright.EnforceShortestArcWith(FQuat::Identity);
	const FVector Level = (ToUpright.ToRotationVector() * TrunkRate * TrunkRate - Parts[Pelvis]->GetPhysicsAngularVelocityInRadians() * 2 * TrunkRate) * TrunkInertia;
	const FVector2D Tip = (FVector2D(Body.Mass) - Pressure) * (Up / Body.Height);
	const FVector2D Along = Clamped(Tip + FVector2D(-Level.Y, Level.X) / Body.Height, Up * 0.9);
	const FVector Push(Along, Up);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Remember where each foot stands. A light foot goes back there, or it would skate away unnoticed.
		if (Side == SwingSide || Load[Side] > 0.2 || PlantedTime == 0.f)
		{
			StandingSpot[Side] = FVector2D(Body.Ankle[Side]);
		}
		const FVector HipOffset = Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre;
		if (Side != SwingSide)
		{
			// A foot with little weight on it mostly holds its pose, so it stays down.
			// One that is about to lift only follows the body, or it would keep propping the body up.
			const bool bFollow = Side == GatherSide;
			const FQuat PelvisPose = bFollow ? PelvisNow : PelvisAim;
			const FVector Hip = (bFollow ? Body.Pelvis : PelvisSpot) + PelvisPose.RotateVector(HipOffset);
			const double HoldPose = bShifting ? PoseShare : FMath::Max(PoseShare, 1 - 3 * Load[Side]);
			PushLeg(Side, PelvisPose, Hip, FVector(StandingSpot[Side], AnkleHeight),
				FVector(Body.Foot[Side] + UnderFoot, Body.Ground), Push * Load[Side], HoldPose, DeltaSeconds, FlatFoot());
			continue;
		}
		// Damping makes the leg lag behind, so aim that much ahead of time.
		const double Progress = (StepTime + SwingDamping) / StepSeconds;
		const FVector2D Across = FMath::Lerp(FVector2D(SwingStart), Landing + ToAnkle, FMath::SmoothStep(0.0, 0.9, Progress));
		const double Lift = Progress < 0.95 ? FootClearance * FMath::Sin(PI * Progress / 0.95) : -0.03;
		const FVector Ankle(Across, AnkleHeight + Lift);
		const FVector Hip = Body.Pelvis + PelvisNow.RotateVector(HipOffset) + Body.Velocity * SwingDamping;
		AimLeg(Side, PelvisNow, Hip, Ankle, FlatFoot());
	}

	const FQuat Bend(FVector::RightVector, FMath::DegreesToRadians(LowBendDeg * 0.5 * Low));
	AimJoint(Abdomen, Bend * FQuat(FVector::UpVector, ArmTurn * AbdomenShare));
	AimJoint(Chest, Bend * FQuat(FVector::UpVector, ArmTurn * (1 - AbdomenShare)));
	LookAround(DeltaSeconds, -LowBendDeg * 0.5 * Low);
}
