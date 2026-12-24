// How the athlete runs, cuts and stops. The planted leg does the pushing, and the help described in docs/PHYSICS.md does what the leg cannot yet.
#include "Athlete.h"
#include "AthleteParts.h"
#include "BodyMechanics.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "HAL/IConsoleManager.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	TAutoConsoleVariable<float> CVarHelp(TEXT("lev.Help"), 1.f, TEXT("How much of the balancing help a running body may use, 0 to 1."));

	// Speed
	constexpr double RoughSpeedMps = 7;     // at 30 fps he steers his legs too coarsely for more, whatever his top speed
	constexpr double FineSpeedMps = 9;      // from 60 fps
	constexpr double RoughFade = 1;
	constexpr double FineFade = 1.15;       // the push fades out at this many times his top speed, because every landing costs some speed again
	constexpr double RoughDriveN = 800;     // at 30 fps the legs cannot keep up with a harder push
	constexpr double TurnSpeedMps = 9;
	constexpr double TryDrive = 0.75;
	constexpr double CutPlain = 0;
	constexpr double TurnCare = 1;          // how far a turn takes him back to the careful push
	constexpr double TurnMemory = 0.6;      // this long after a turn he drives fully again, seconds
	constexpr double LowSpeed = 0.7;        // of the speed upright, with the pads all the way down
	constexpr double SpeedSeconds = 0.25;   // to make up a difference in speed, if muscle and grip allow
	constexpr double GripShare = 0.6;       // of the grip that running plans with
	constexpr double CutGripShare = 0.7;    // when turning or braking
	constexpr double StartGripShare = 0.85; // when speeding up
	constexpr double SpeedUpMps = 3;        // still to go, when speeding up counts in full
	constexpr double CutFromMps = 1;        // off to the side or too fast, when it starts to count as turning or braking
	constexpr double CutFullMps = 3;        // and when it counts in full
	constexpr double CarefulSeconds = 0.02; // with longer frames he takes more care, both starting and cutting
	constexpr double TurnRate = 6;          // of the heading, rad/s
	constexpr double HeadingLead = 0.5;     // of the heading over the hips, rad
	constexpr double SideOnDeg = 80;        // between facing and moving

	// Height and lean
	constexpr double RunHipM = 0.95;        // height of the pelvis
	constexpr double LowDropM = 0.2;        // with the pads all the way down
	constexpr double DropMps = 0.3;
	constexpr double CutSinkM = 0.08;       // so that the leg reaches further to the side
	constexpr double LeanDeg = -4;          // at speed
	constexpr double LeanPerG = 0.12;       // into the push, rad
	constexpr double LowLeanDeg = 30;       // with the pads all the way down

	// Rhythm
	constexpr double FirstStanceSeconds = 0.25;
	constexpr double ShortestStance = 0.1;
	constexpr double LongestStance = 0.25;
	constexpr double StanceTravelM = 0.91;  // how far the body passes over a foot
	constexpr double AirSeconds = 0.115;    // between two steps
	constexpr double RealAir = 0.7;         // how much he goes by the way he really flies, not by the plan, when timing a landing
	constexpr double LandLowerM = 0.08;     // how much lower than usual the hips are when a foot lands
	constexpr double ReachBackM = 0.6;      // from hip to ankle before the leg runs out
	constexpr double StartReachM = 0.45;    // speeding up takes shorter, quicker steps, because a leg far behind pushes weakly
	constexpr double ReachAsideM = 0.42;
	constexpr double HangOn = 1.3;          // how much longer a foot may stay while the body is still sinking

	// The leg on the ground
	constexpr double HighHeightRate = 25;   // how much height matters next to leaving the ground at the right speed, 1/s^2
	constexpr double LowHeightRate = 100;   // with the pads all the way down
	constexpr double LowRise = 0.5;         // of the usual bounce, with the pads all the way down
	constexpr double LeastUp = 0.6;         // of the body's weight
	constexpr double GripUse = 0.6;         // of how hard the foot presses down, how hard it may push along the ground
	constexpr double ShinNm = 50;           // lifts the toes, and so lets the heel press
	constexpr double CalfNm = 190;
	constexpr double LatePush = 0.7;        // how much more of the push comes late in the step than early
	constexpr double StartLatePush = 0.2;   // when speeding up, where the hip has little to hold back
	constexpr double PoseShare = 0.05;      // how firmly the pushing leg also keeps its shape
	constexpr double PoseFirmness = 0.7;
	constexpr double PoseDamping = 0.02;
	constexpr double TrunkRate = 10;        // rad/s
	constexpr double FineTrunkRate = 15;    // upright, from 60 fps. Any slower frame would make it shake
	constexpr double HipTurnNm = 35;        // the hip on the ground turns the pelvis back to where he is going, a modest share of what a hip can do

	// Where the next foot lands
	constexpr double PlaceMost = 0.8;       // m/s^2 of the wanted push that the foot is placed for. More looks bolder and falls more
	constexpr double PlaceThrough = 3;      // the same for a tackler who has met his man. No help holds him up any more, but that man does
	constexpr double PlaceBackM = 0.45;     // behind the body at most when speeding up
	constexpr double TrackM = 0.06;         // of each foot from the middle
	constexpr double ClosestM = -0.03;      // how far a foot may land across the line of its hip
	constexpr double CutClosestM = -0.2;    // when turning or braking. The inside foot has to cross under the body to push the right way
	constexpr double LandAhead = 0.5;       // of the way the body passes over a foot, how much is still to come when it lands
	constexpr double LandAheadFast = 0.4;   // at speed. A foot far ahead brakes, and the hip cannot carry the body on it
	constexpr double LandAheadFromMps = 4;
	constexpr double LandAheadToMps = 8;
	constexpr double LandLegM = 0.875;      // a leg lands a little bent
	constexpr double PressM = 0.01;         // aims below the grass, so that it lands for sure
	constexpr double SweepBack = 1;         // of the speed of the ground, on landing
	constexpr double SweepFrame = 1.0 / 60; // slower frames plan this too coarsely, so they sweep less

	// The leg in the air
	constexpr double HipSpeed = 14;         // rad/s
	constexpr double KneeSpeed = 20;
	constexpr double SmoothSeconds = 0.04;  // no move of the leg is planned shorter
	constexpr double SmoothFrames = 3;      // nor finer than the frame rate allows
	constexpr double HipAt = 0.6;           // of the swing, when the thigh is up. This and the next only at 30 fps
	constexpr double HipOverDeg = 5;        // how much higher than it lands
	constexpr double HipBackRate = 100;     // how fast the thigh gets up speed again on the way back down, rad/s^2
	constexpr double SquareShare = 0.4;     // of a twisted pelvis, that the leg trusts to be straight again on landing
	constexpr double FoldAt = 0.45;         // of the swing, when the knee is most bent
	constexpr double FoldSlowDeg = 75;
	constexpr double FoldFastDeg = 105;
	constexpr double FoldNm = 100;          // at least, to get a dragging foot off the ground
	constexpr double FoldBelowM = 0.06;
	constexpr double ClearM = 0.22;         // room under the hip for the folded leg's foot
	constexpr double ToesUpDeg = -20;
	constexpr double ToeGapM = 0.05;        // between toes and grass on the way past
	constexpr double GapSeconds = 0.03;     // that it looks ahead for this
	constexpr double GapRate = 25;          // rad/s
	constexpr double GapFrames = 0.35;
	constexpr double GapUntil = 0.12;       // before landing, seconds
	constexpr double KneeHold = 0.2;        // sideways
	constexpr double PassWideDeg = 3;       // around the other leg

	// The help, see docs/PHYSICS.md. All of it is off while two athletes touch.
	constexpr double HelpPushN = 400;       // along the ground
	constexpr double HelpLiftN = 300;
	constexpr double HelpTiltNm = 500;      // against tipping
	constexpr double HelpTurnNm = 200;
	constexpr double LeanOnAhead = 0.5;     // cosine from straight ahead. Someone beside him is nothing to lean on
	constexpr double LeanOnNm = 300;        // how far a tackler's push may go beyond what keeps him level, because he leans on the man he has met
	constexpr double HelpSplit = 0.5;       // between helping the body stay level and helping it move
	constexpr double TurnInertia = 2;       // of the body about its length, kg m^2

	// The trunk is kept level as a whole, not only the hips.
	constexpr ESegment TrunkParts[3] = {Pelvis, Abdomen, Chest};
	constexpr double TrunkShare[3] = {0.25, 0.25, 0.5};

	FVector2D Clamped(const FVector2D& Vector, double Length)
	{
		return Vector.GetSafeNormal() * FMath::Min(Vector.Size(), Length);
	}
}

void AAthlete::LetLimbsPass()
{
	// Some can be left from the last run, if he stopped with his legs crossed.
	for (UPhysicsConstraintComponent* Link : PassLinks)
	{
		Link->DestroyComponent();
	}
	PassLinks.Empty();
	auto Pass = [this](ESegment One, ESegment Other)
	{
		// A joint that holds nothing, only there to say that these two do not touch.
		UPhysicsConstraintComponent* Link = NewObject<UPhysicsConstraintComponent>(this);
		Link->SetupAttachment(Parts[One]);
		Link->SetLinearXLimit(LCM_Free, 0);
		Link->SetLinearYLimit(LCM_Free, 0);
		Link->SetLinearZLimit(LCM_Free, 0);
		Link->SetAngularTwistLimit(ACM_Free, 0);
		Link->SetAngularSwing1Limit(ACM_Free, 0);
		Link->SetAngularSwing2Limit(ACM_Free, 0);
		Link->SetDisableCollision(true);
		Link->RegisterComponent();
		Link->SetConstrainedComponents(Parts[One], NAME_None, Parts[Other], NAME_None);
		PassLinks.Add(Link);
	};
	for (const ESegment Left : {ThighL, ShankL, FootL})
	{
		for (const ESegment Right : {ThighR, ShankR, FootR})
		{
			Pass(Left, Right);
		}
	}
	for (const ESegment Arm : {ForearmL, HandL, ForearmR, HandR})
	{
		for (const ESegment Leg : {ThighL, ThighR, Pelvis})
		{
			Pass(Arm, Leg);
		}
	}
}

void AAthlete::LetLimbsTouch()
{
	for (int32 Index = PassLinks.Num() - 1; Index >= 0; --Index)
	{
		UPrimitiveComponent* One;
		UPrimitiveComponent* Other;
		FName Bone;
		PassLinks[Index]->GetConstrainedComponents(One, Bone, Other, Bone);
		// Two that are still inside each other would be thrown apart.
		if (!One->ComponentOverlapComponent(Other, Other->GetComponentLocation(), Other->GetComponentQuat(), FCollisionQueryParams()))
		{
			PassLinks[Index]->DestroyComponent();
			PassLinks.RemoveAtSwap(Index);
		}
	}
}

double AAthlete::GroundHeight(const FSense& Body) const
{
	const FVector Start = Body.Pelvis * SimUnits::CmPerM;
	FHitResult Hit;
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(AthleteGround), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start - FVector(0, 0, 300), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return Hit.ImpactPoint.Z * SimUnits::MPerCm;
	}
	return FMath::Min(Body.Sole[0], Body.Sole[1]);
}

bool AAthlete::WantsToRun(const FSense& Body) const
{
	return Intent.Move.Size2D() > 0.1;
}

FVector2D AAthlete::WantedVelocity() const
{
	const double Effort = FMath::Min(1.0, Intent.Move.Size2D());
	return Effort > 0.1 ? FVector2D(Intent.Move).GetSafeNormal() * FMath::Min<double>(Profile.TopSpeedMps, FMath::Lerp(RoughSpeedMps, FMath::Lerp(FineSpeedMps, TurnSpeedMps, JustTurned), Finely)) * FMath::Pow(Effort, 0.75) * FMath::Lerp(1.0, LowSpeed, static_cast<double>(Intent.PadLevel)) : FVector2D::ZeroVector;
}

bool AAthlete::IsDrivingThrough() const
{
	return InTouch > 0.f && WrapTarget.IsValid() && FVector::DotProduct((WrapTarget->CentreOfMass() - CentreOfMass()).GetSafeNormal2D(), Heading) > LeanOnAhead;
}

void AAthlete::Judge(const FVector2D& Velocity, float DeltaSeconds)
{
	const FVector2D Missing = WantedVelocity() - Velocity;
	const double Ahead = Velocity.Size() < 0.5 ? Missing.Size() : FMath::Max(0.0, Missing | Velocity.GetSafeNormal());
	const double Off = FMath::Sqrt(FMath::Max(0.0, Missing.SizeSquared() - Ahead * Ahead));
	Cutting = FMath::GetMappedRangeValueClamped(FVector2D(CutFromMps, CutFullMps), FVector2D(0, 1), Off);
	SpeedingUp = FMath::Min(1.0, Ahead / SpeedUpMps) * (1 - Cutting);
	// Someone who thinks less often is late to catch himself, so he starts and cuts with more care.
	const double Care = FMath::Min(1.0, CarefulSeconds / DeltaSeconds);
	Cutting *= Care;
	SpeedingUp *= Care;
}

FVector2D AAthlete::WantedAcceleration(const FVector2D& Velocity) const
{
	FVector2D Acceleration = (WantedVelocity() - Velocity) / SpeedSeconds;
	// Speeding up costs muscle. Slowing down and turning are limited by grip.
	const FVector2D Way = Velocity.GetSafeNormal();
	const double Ahead = Acceleration | Way;
	const double Freely = Finely * (1 - TurnCare * JustTurned);
	const double DriveN = FMath::Min<double>(Profile.DriveForceN * TryDrive, FMath::Lerp(RoughDriveN, static_cast<double>(Profile.DriveForceN) * TryDrive, Freely));
	const double Muscle = BodyMechanics::DriveForceAtSpeedN(DriveN, Velocity.Size(), Profile.TopSpeedMps * FMath::Lerp(RoughFade, FineFade, Freely)) / MassKg;
	if (Ahead > Muscle)
	{
		Acceleration -= Way * (Ahead - Muscle);
	}
	const double Share = GripShare + (CutGripShare - GripShare) * Cutting + (StartGripShare - GripShare) * SpeedingUp;
	return Clamped(Acceleration, Share * Profile.CleatFriction * SimUnits::GravityMps2);
}

void AAthlete::StartRun(const FSense& Body)
{
	bRunning = true;
	LetLimbsPass();
	RideHeight = Body.Pelvis.Z - Body.Ground;
	const FVector2D Way = FVector2D(Intent.Move).GetSafeNormal();
	// Push off the foot that is further ahead, unless one is already in the air.
	const int32 Swing = SwingSide != INDEX_NONE ? SwingSide : ((Body.Foot[1] - Body.Foot[0]) | Way) > 0 ? 0 : 1;
	StanceSide = 1 - Swing;
	LandSide = Swing;
	StanceTime = 0.f;
	StanceSeconds = static_cast<float>(FirstStanceSeconds);
	FlightSeconds = 0.f;
	FlightTime = 0.f;
	SwingTime[Swing] = 0.f;
	Drift = FVector2D::ZeroVector;
	RunLean = FVector2D(Parts[Chest]->GetUpVector()); // as he stands, not as he ended the last run
	SwingSide = INDEX_NONE;
	GatherSide = INDEX_NONE;
}

void AAthlete::StopRun(const FSense& Body)
{
	bRunning = false;
	Trim = FVector2D::ZeroVector;
	OutsideTime = 0.f;
	PlantedTime = 0.f;
	GatherTime = 0.f;
	Crouch = FMath::Clamp(1.02 - (Body.Pelvis.Z - Body.Ground), 0.0, 0.2);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		StandingSpot[Side] = FVector2D(Body.Ankle[Side]);
	}
	// A foot still in the air becomes a catching step.
	if (StanceSide != INDEX_NONE && Body.Sole[1 - StanceSide] - Body.Ground > 0.02)
	{
		SwingSide = 1 - StanceSide;
		SwingStart = Body.Ankle[SwingSide];
		StepTime = 0.f;
		StepSeconds = 0.22f;
	}
	StanceSide = INDEX_NONE;
}

void AAthlete::TurnHeading(const FVector2D& Velocity, float DeltaSeconds)
{
	const double Speed = Velocity.Size();
	double Aim = Heading.HeadingAngle();
	if (Intent.Move.Size2D() > 0.1)
	{
		Aim = Intent.Move.HeadingAngle();
	}
	if (Speed > 1.5)
	{
		// Legs brake well ahead and to the side, but not behind, so do not turn the back on the way the body is still going.
		const double Way = FMath::Atan2(Velocity.Y, Velocity.X);
		double Off = FMath::FindDeltaAngleRadians(Way, Aim);
		const double Now = FMath::FindDeltaAngleRadians(Way, Heading.HeadingAngle());
		if (FMath::Abs(Off) > 2.6)
		{
			Off = FMath::Abs(Off) * (Now < 0 ? -1 : 1);
		}
		const double Most = FMath::DegreesToRadians(SideOnDeg);
		Aim = Way + FMath::Clamp(Off, -Most, Most);
	}
	const double Turn = FMath::FindDeltaAngleRadians(Heading.HeadingAngle(), Aim);
	double Step = FMath::Clamp(Turn, -TurnRate * DeltaSeconds, TurnRate * DeltaSeconds);
	// The legs work from where the hips really face, so do not get far ahead of them.
	const double Ahead = FMath::FindDeltaAngleRadians(Parts[Pelvis]->GetForwardVector().HeadingAngle(), Heading.HeadingAngle());
	Step = FMath::Clamp(Step, FMath::Min(0.0, -HeadingLead - Ahead), FMath::Max(0.0, HeadingLead - Ahead));
	Heading = Heading.RotateAngleAxisRad(Step, FVector::UpVector);
}

double AAthlete::SecondsToLanding(int32 Side) const
{
	if (StanceSide != INDEX_NONE)
	{
		return FMath::Max(0.f, StanceSeconds - StanceTime) + FlightSeconds;
	}
	const double Next = FMath::Max(0.f, FlightSeconds - FlightTime);
	return Side == LandSide ? Next : Next + StanceSeconds + FlightSeconds;
}

void AAthlete::Stride(const FSense& Body, const FVector2D& Acceleration, float DeltaSeconds)
{
	const FVector2D Velocity(Body.Velocity);
	const double Speed = Velocity.Size();
	const double HalfFrame = 0.5 * DeltaSeconds;
	const double Fall = Body.Height / SimUnits::GravityMps2; // how far off the feet the body has to be for one m/s^2, m

	// To speed up, the foot has to come down behind where it would for a steady run, but not so far that the leg is soon used up.
	const FVector2D Way = Velocity.GetSafeNormal();
	const FVector2D Drive = Acceleration.GetSafeNormal();
	const double Planned = FMath::Clamp(StanceTravelM / FMath::Max(Speed, 0.1), ShortestStance, LongestStance);
	const double Room = FMath::Max(0.0, PlaceBackM - FMath::Max(0.0, Velocity | Drive) * Planned * 0.5 - 0.03);
	const double Most = IsDrivingThrough() ? PlaceThrough : PlaceMost;
	Placing = Clamped(Acceleration, FMath::Min(Most, FMath::Lerp(Most, Room / Fall, FMath::Clamp((Way | Drive) + 1, 0.0, 1.0))));
	StanceNext = Planned;
	FlightSeconds = AirSeconds * FMath::Clamp(Speed / 4, 0.25, 1.0);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		SwingTime[Side] += DeltaSeconds;
	}
	if (StanceSide != INDEX_NONE)
	{
		StanceTime += DeltaSeconds;
		// Leave the ground before the leg runs out of length.
		const FVector Hip = Body.Pelvis + Parts[Pelvis]->GetComponentQuat().RotateVector(Segments()[Thighs[StanceSide]].Joint - Segments()[Pelvis].Centre);
		// With the heel up a leg reaches far back. To the side it does not.
		const FVector2D Toe = FVector2D(Parts[Feet[StanceSide]]->GetForwardVector()).GetSafeNormal();
		const FVector2D Off = FVector2D(Hip) - FVector2D(Body.Ankle[StanceSide]);
		const double ReachBack = FMath::Lerp(ReachBackM, StartReachM, SpeedingUp);
		const FVector2D Used((Off | Toe) / ReachBack, (Off ^ Toe) / ReachAsideM);
		const FVector2D Using((Velocity | Toe) / ReachBack, (Velocity ^ Toe) / ReachAsideM);
		const double Leaving = Used | Using;
		const double Fast = Using.SizeSquared();
		// Someone who hardly moves does not run out of leg.
		const double Until = Fast < 0.01 && Used.SizeSquared() < 1 ? 1.0 : (FMath::Sqrt(FMath::Max(0.0, Leaving * Leaving + Fast * (1 - Used.SizeSquared()))) - Leaving) / FMath::Max(Fast, 0.01);
		StanceSeconds = FMath::Min(static_cast<double>(StanceSeconds), StanceTime + FMath::Max(0.0, Until));
		// Do not let go while the body is still sinking.
		const bool bSinking = Body.Velocity.Z < 0.1 && Until > DeltaSeconds && StanceTime < StanceNext * HangOn;
		if (StanceTime + HalfFrame > StanceSeconds && bSinking)
		{
			StanceSeconds = StanceTime + DeltaSeconds;
		}
		if (StanceTime + HalfFrame > StanceSeconds)
		{
			LandSide = 1 - StanceSide;
			SwingTime[StanceSide] = 0.f;
			StanceSide = INDEX_NONE;
			FlightTime = 0.f;
		}
	}
	else
	{
		FlightTime += DeltaSeconds;
		// He feels how high and how fast he flies, and has the foot ready when the hips have come down to where it can carry them.
		const double Above = FMath::Max(0.0, Body.Pelvis.Z - (Body.Ground + RideHeight - LandLowerM));
		const double Down = (Body.Velocity.Z + FMath::Sqrt(FMath::Square(Body.Velocity.Z) + 2 * SimUnits::GravityMps2 * Above)) / SimUnits::GravityMps2;
		FlightSeconds = FMath::Lerp(static_cast<double>(FlightSeconds), FMath::Clamp(FlightTime + Down, 0.5 * FlightSeconds, 1.5 * FlightSeconds), RealAir * Finely * (1 - CutPlain * JustTurned));
	}
	if (StanceSide == INDEX_NONE)
	{
		StanceSeconds = Planned;
		// The foot whose turn it is counts as down once it is on the turf, early or late. On top of someone it does not.
		const double Sinking = FMath::Min(0.0, Parts[Feet[LandSide]]->GetPhysicsLinearVelocity().Z * SimUnits::MPerCm);
		if (Body.Sole[LandSide] - Body.Ground + Sinking * HalfFrame < 0.015 && FlightTime + HalfFrame > FlightSeconds * 0.5)
		{
			StanceSide = LandSide;
			LandSide = 1 - StanceSide;
			StanceTime = 0.f;
		}
	}
}

void AAthlete::Run(const FSense& Body, float DeltaSeconds)
{
	const FVector2D Velocity(Body.Velocity);
	Finely = FMath::Clamp(2 - 60 * static_cast<double>(DeltaSeconds), 0.0, 1.0);
	JustTurned = FMath::Max(Cutting, JustTurned - DeltaSeconds / TurnMemory);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Physics tells of a landing foot a frame late, when it may have slid on already.
		Tread(Feet[Side], Body.Ground * SimUnits::CmPerM);
	}
	Judge(Velocity, DeltaSeconds);
	TurnHeading(Velocity, DeltaSeconds);
	const FVector2D Acceleration = WantedAcceleration(Velocity);
	Stride(Body, Acceleration, DeltaSeconds);
	FeelStride(DeltaSeconds);
	bAlert = false;
	RideHeight = FMath::FInterpConstantTo(RideHeight, static_cast<float>(RunHipM - LowDropM * Intent.PadLevel), DeltaSeconds, DropMps);

	FVector SwingNm = FVector::ZeroVector;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side != StanceSide)
		{
			SwingNm += SwingLeg(Side, Body, Acceleration, DeltaSeconds);
		}
	}
	Drive(Body, Acceleration, SwingNm, DeltaSeconds);
	PoseTrunk();
	LookAround(DeltaSeconds, -10);
}

void AAthlete::TurnJoint(int32 Index, const FVector& TorqueNm)
{
	// A muscle pulls equally hard on both bones it joins.
	Parts[Index]->AddTorqueInRadians(TorqueNm * SimUnits::UETorquePerNm);
	Parts[Segments()[Index].Parent]->AddTorqueInRadians(-TorqueNm * SimUnits::UETorquePerNm);
}

FVector AAthlete::DriveLeg(int32 Side, const FVector& PressureM, const FVector& WantedN, const FQuat& FootRotation, bool bApply, float DeltaSeconds)
{
	const double HalfFrame = 0.5 * DeltaSeconds;
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const ESegment Chain[3] = {Thighs[Side], Shanks[Side], Feet[Side]};
	FVector Joint[3];
	double Share = 1;
	for (int32 Link = 0; Link < 3; ++Link)
	{
		// The targets stay put for the whole frame while the body flies on, so work from where each joint will be halfway.
		const FSegmentPlan& Segment = Plan[Chain[Link]];
		const UPrimitiveComponent* Bone = Parts[Chain[Link]];
		const UPrimitiveComponent* Parent = Parts[Segment.Parent];
		const FVector Spot = Bone->GetComponentTransform().TransformPositionNoScale((Segment.Joint - Segment.Centre) * SimUnits::CmPerM);
		Joint[Link] = (Spot + Bone->GetPhysicsLinearVelocityAtPoint(Spot) * HalfFrame) * SimUnits::MPerCm;
		// A push is only as strong as the weakest joint in the leg.
		const FVector TorqueNm = -FVector::CrossProduct(PressureM - Joint[Link], WantedN);
		const double Bend = TorqueNm | Parent->GetRightVector();
		Share = FMath::Min(Share, (1 - PoseShare) * StrengthNm(Chain[Link], Bend > 0) / FMath::Max(TorqueNm.Size(), 1.0));
	}
	const FVector ForceN = WantedN * Share;
	if (!bApply)
	{
		return ForceN;
	}
	const ::Balance::FLegPose Leg = SolveLeg(Joint[0], Joint[2]);
	const FQuat Poses[3] = {Parts[Pelvis]->GetComponentQuat().Inverse() * Leg.Thigh, Leg.Thigh.Inverse() * Leg.Shank, Leg.Shank.Inverse() * FootRotation};
	for (int32 Link = 0; Link < 3; ++Link)
	{
		TurnJoint(Chain[Link], -FVector::CrossProduct(PressureM - Joint[Link], ForceN));
		const FSegmentPlan& Segment = Plan[Chain[Link]];
		const FQuat Parent = Parts[Segment.Parent]->GetComponentQuat();
		const FVector Turning = Parent.UnrotateVector(Parts[Chain[Link]]->GetPhysicsAngularVelocityInRadians() - Parts[Segment.Parent]->GetPhysicsAngularVelocityInRadians());
		const FQuat Now = FQuat::MakeFromRotationVector(Turning * HalfFrame) * Parent.Inverse() * Parts[Chain[Link]]->GetComponentQuat();
		FQuat ToPose = Poses[Link] * Now.Inverse();
		ToPose.EnforceShortestArcWith(FQuat::Identity);
		AimJoint(Chain[Link], FQuat::MakeFromRotationVector(ToPose.ToRotationVector() * PoseShare / PoseFirmness + Turning * PoseDamping) * Now, PoseFirmness, PoseDamping);
	}
	return ForceN;
}

void AAthlete::Drive(const FSense& Body, const FVector2D& Acceleration, const FVector& SwingNm, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const double HalfFrame = 0.5 * DeltaSeconds;
	const double Weight = MassKg * SimUnits::GravityMps2;

	// Lean into the push, as a runner does.
	const FVector2D LeanAim = Clamped(Acceleration * (LeanPerG / SimUnits::GravityMps2), 0.5) + FVector2D(Heading) * FMath::DegreesToRadians(LeanDeg) * FMath::Clamp(Body.Velocity.Size2D() / 4, 0.0, 1.0)
		+ FVector2D(Heading) * FMath::DegreesToRadians(LowLeanDeg * Intent.PadLevel);
	RunLean = FMath::Vector2DInterpTo(RunLean, LeanAim, DeltaSeconds, 8.f);
	const FQuat Upright = FRotationMatrix::MakeFromXZ(Heading, FVector::UpVector).ToQuat();
	const FQuat TrunkAim = FQuat::MakeFromRotationVector(FVector(-RunLean.Y, RunLean.X, 0)) * Upright;
	Lifted = 0;
	if (StanceSide == INDEX_NONE)
	{
		return;
	}

	// How high to be, and how fast to be rising, when this foot leaves the ground.
	const double Left = FMath::Max(DeltaSeconds, StanceSeconds - StanceTime);
	// The hips sink into a hard cut, so that the leg can reach far enough to the side.
	const double TopZ = Body.Ground + RideHeight - CutSinkM * FMath::Min(1.0, FMath::Abs(Acceleration ^ FVector2D(Parts[Feet[StanceSide]]->GetForwardVector())) / 7);
	Lowered = FMath::Max(0.0, Body.Ground + RunHipM - TopZ);
	// Someone low bounces less, and looks after his height more.
	const double Low = FMath::Clamp(Intent.PadLevel, 0.f, 1.f);
	const double Rise = SimUnits::GravityMps2 * FlightSeconds * 0.5 * FMath::Lerp(1.0, LowRise, Low);
	const double HeightRate = FMath::Lerp(HighHeightRate, LowHeightRate, Low);
	const double Climb = Body.Velocity.Z;
	// A steady push that comes closest to both. Leaving at the right speed matters most.
	const double Time = FMath::Max(Left, 0.05);
	const double Lift = (Time * (Rise - Climb) + HeightRate * 0.5 * Time * Time * (TopZ - Body.Pelvis.Z - Climb * Time)) / (Time * Time * (1 + HeightRate * 0.25 * Time * Time));
	const double Up = FMath::Clamp(MassKg * (SimUnits::GravityMps2 + Lift), LeastUp * Weight, 3 * Weight);

	const double Progress = FMath::Clamp((StanceTime + HalfFrame) / StanceSeconds, 0.0, 1.0);
	const FQuat TrunkNow = Parts[Pelvis]->GetComponentQuat();
	const FVector Hip = Body.Pelvis + TrunkNow.RotateVector(Plan[Thighs[StanceSide]].Joint - Plan[Pelvis].Centre) + Body.Velocity * HalfFrame;
	const UPrimitiveComponent* Foot = Parts[Feet[StanceSide]];
	const FVector2D Toe = FVector2D(Foot->GetForwardVector()).GetSafeNormal();
	const FVector2D Aside(-Toe.Y, Toe.X);
	const double Past = (FVector2D(Hip) - FVector2D(Body.Ankle[StanceSide])) | Toe;

	// Press where the push through the body goes the wanted way: from heel to toe as the body passes over.
	// The heel lifts at the end, and the calf holds only so much weight that far forward.
	const FVector2D Middle = FVector2D(Body.Mass) + FVector2D(Body.Velocity) * HalfFrame;
	const FVector2D Wish = Middle - Acceleration * (Body.Height / SimUnits::GravityMps2) - Body.Foot[StanceSide];
	const double Rear = FMath::Lerp(FMath::Max(-0.10, -0.05 - ShinNm / Up), 0.11, FMath::Clamp((Past - 0.1) / 0.25, 0.0, 1.0));
	const double Front = FMath::Clamp(CalfNm / Up - 0.05, Rear < 0 ? 0.0 : -0.05, 0.11);
	const FVector2D Pressure = Body.Foot[StanceSide] + Toe * FMath::Min(FMath::Max(Wish | Toe, Rear), Front) + Aside * FMath::Clamp(Wish | Aside, -0.03, 0.03);

	// What turns the trunk the way it should lean and face.
	FVector Error = FVector::ZeroVector;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FQuat Off = TrunkAim * FQuat(FVector::UpVector, TrunkTurn[Index]) * Parts[TrunkParts[Index]]->GetComponentQuat().Inverse();
		Off.EnforceShortestArcWith(FQuat::Identity);
		Error += Off.ToRotationVector() * TrunkShare[Index];
	}
	const FVector Spin = (Parts[Pelvis]->GetPhysicsAngularVelocityInRadians() + Parts[Abdomen]->GetPhysicsAngularVelocityInRadians() + Parts[Chest]->GetPhysicsAngularVelocityInRadians()) / 3;
	const double Rate = FMath::Lerp(TrunkRate, FineTrunkRate, Finely * (1 - Low) * (1 - CutPlain * JustTurned));
	const FVector Level = (Error * Rate * Rate - Spin * 2 * Rate) * 12 + SwingNm; // swinging a leg forward tips the trunk the same way

	// A push through the centre of mass moves the body without turning it. Anything beside that needs help to stay level.
	const FVector2D Arm = FVector2D(Body.Mass) + FVector2D(Body.Velocity) * HalfFrame - Pressure;
	const FVector2D Through = Arm * (Up / Body.Height);
	Drift = (FVector2D(Body.Mass) - Body.Foot[StanceSide] + FVector2D(Body.Velocity) * (StanceSeconds * 0.5 - StanceTime)) * (SimUnits::GravityMps2 / Body.Height);
	// The hip cannot pull hard on a foot that is still ahead, so most of the push comes late.
	const double Late = FMath::Lerp(LatePush, StartLatePush, SpeedingUp);
	const FVector2D Extra = (Acceleration - Drift) * (Up / SimUnits::GravityMps2 * FMath::Lerp(1 - Late, 1 + Late, Progress));
	const FVector2D Honest(-Level.Y / Body.Height, Level.X / Body.Height);
	const double Falling = FMath::SmoothStep(FMath::DegreesToRadians(30.0), FMath::DegreesToRadians(55.0), Error.Size2D());
	// No help against another athlete.
	const double HelpNow = InTouch > 0.f ? 0.0 : CVarHelp.GetValueOnGameThread();
	const double Allowed = HelpNow * FMath::Min(1.0, Up / Weight) * (1 - Falling);
	const double Most = HelpTiltNm * Allowed;
	const double Leans = IsDrivingThrough() ? LeanOnNm : 0;
	// What the legs cannot do while also keeping the trunk level is shared between help to stay level and help to move.
	const FVector2D Along = Clamped(Through + Honest + Clamped((Extra - Honest) * HelpSplit, (Most + Leans) / Body.Height), GripUse * Up);
	const FVector FootAt(Pressure, Body.Ground);
	const FVector Push = DriveLeg(StanceSide, FootAt, FVector(Along, Up), Upright, false, DeltaSeconds);
	const FVector2D Beside = FVector2D(Push) - Arm * (Push.Z / Body.Height);

	const FVector2D Tilt = Clamped(FVector2D(Level.X, Level.Y) - FVector2D(Beside.Y, -Beside.X) * Body.Height, Most);
	const double MostTurn = HelpTurnNm * Allowed;
	const double FromPush = -Arm.X * Push.Y + Arm.Y * Push.X; // the push turns the body when the foot is off to one side
	// The hip turns what it can against the foot on the grass. Only the rest needs help.
	const double TurnNm = (Error.Z * Rate * Rate - Spin.Z * 2 * Rate) * TurnInertia - FromPush;
	const double HipDoesNm = FMath::Clamp(TurnNm, -HipTurnNm, HipTurnNm) * FMath::Min(1.0, Push.Z / Weight);
	TurnJoint(Thighs[StanceSide], FVector(0, 0, -HipDoesNm));
	HelpNm = FVector(Tilt, FMath::Clamp(TurnNm - HipDoesNm, -MostTurn, MostTurn));
	const double Slack = FMath::Clamp(0.85 * Push.Z - FVector2D(Push).Size(), 0.0, HelpPushN * Allowed);
	HelpN = FVector(Clamped(Through + Extra - FVector2D(Push), Slack), FMath::Clamp(Up - Push.Z, 0.0, HelpLiftN * Allowed));
	Lifted = (Push.Z + HelpN.Z) / MassKg;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Parts[TrunkParts[Index]]->AddTorqueInRadians(HelpNm * TrunkShare[Index] * SimUnits::UETorquePerNm);
	}
	Parts[Pelvis]->AddForce(HelpN * SimUnits::UEForcePerN);

	// The heel comes up as the body passes over the foot.
	const double Heel = FMath::DegreesToRadians(45) * FMath::Clamp((Past - 0.15) / 0.35, 0.0, 1.0);
	const FQuat FootAim = FRotationMatrix::MakeFromXZ(FVector(Toe, 0), FVector::UpVector).ToQuat() * FQuat(FVector::RightVector, Heel);
	LegN = DriveLeg(StanceSide, FootAt, Push, FootAim, true, DeltaSeconds);
}

FVector AAthlete::SwingLeg(int32 Side, const FSense& Body, const FVector2D& Acceleration, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FQuat PelvisNow = Parts[Pelvis]->GetComponentQuat();
	const FVector HipOffset = PelvisNow.RotateVector(Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre);
	const FVector Hip = Body.Pelvis + HipOffset;
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Velocity(Body.Velocity);
	const double Speed = Velocity.Size();
	const double ToLand = FMath::Max(SecondsToLanding(Side), 0.0);

	// Land where the body passing over the foot gives the push that is wanted.
	const double HeelUp = FMath::DegreesToRadians(8.0);
	// By then the other leg will have pushed the body some more.
	const FVector2D Then = Velocity + Acceleration * (StanceSide == INDEX_NONE ? 0.0 : FMath::Max(0.0, static_cast<double>(StanceSeconds - StanceTime)));
	const double Ahead = FMath::GetMappedRangeValueClamped(FVector2D(LandAheadFromMps, LandAheadToMps), FVector2D(LandAhead, LandAheadFast), Speed);
	FVector2D Land = Then * (StanceNext * Ahead) - Placing * (Body.Height / SimUnits::GravityMps2) + Right * (TrackM * Outward[Side]);
	Land += FVector2D(Body.Mass) - FVector2D(Hip); // from the hip
	Land -= Forward * 0.05; // the middle of the foot is ahead of the ankle
	// Legs do not cross, except in a cut.
	const double Out = (Land | Right) * Outward[Side];
	Land += Right * (Outward[Side] * FMath::Max(0.0, FMath::Lerp(ClosestM, CutClosestM, Cutting) - Out));
	// Where the hip will be when the foot lands, falling freely for the last part.
	const double Falling = FMath::Min(ToLand, FlightSeconds);
	const double HipThen = StanceSide == INDEX_NONE ? Hip.Z + Body.Velocity.Z * Falling - 0.5 * SimUnits::GravityMps2 * Falling * Falling : Body.Ground + RideHeight - 0.04;
	const double Drop = HipThen - (Body.Ground + 0.08 + 0.02);
	const double Reach = FMath::Sqrt(FMath::Max(0.01, LandLegM * LandLegM - Drop * Drop));
	Land = Clamped(Land, Reach);
	const FVector To(Land, -Drop - PressM);

	const double Whole = FMath::Max(SwingTime[Side] + ToLand, 0.05);
	const double S = FMath::Clamp(SwingTime[Side] / Whole, 0.0, 1.0);
	const double HalfFrame = 0.5 * DeltaSeconds;

	// How the leg should be bent when it lands, and how fast it should then already be sweeping back to match the ground.
	const ::Balance::FLegPose Landed = SolveLeg(Hip, Hip + To);
	FQuat Aside;
	FQuat Bent;
	(PelvisNow.Inverse() * Landed.Thigh).ToSwingTwist(FVector::RightVector, Aside, Bent);
	const double HipEnd = FMath::UnwindRadians(Bent.GetTwistAngle(FVector::RightVector));
	// A leg that keeps pointing straight ahead while the pelvis twists under it twists the pelvis further, so it gives way a little.
	const double Twisted = FMath::FindDeltaAngleRadians(Heading.HeadingAngle(), PelvisNow.GetAxisX().HeadingAngle());
	FQuat Unused;
	((FQuat(FVector::UpVector, -SquareShare * Finely * Twisted) * PelvisNow).Inverse() * Landed.Thigh).ToSwingTwist(FVector::RightVector, Aside, Unused);
	const double KneeEnd = FMath::UnwindRadians((Landed.Thigh.Inverse() * Landed.Shank).GetTwistAngle(FVector::RightVector));
	const double Sweep = (Velocity | Forward) * SweepBack * FMath::Min(1.0, SweepFrame / DeltaSeconds) / FMath::Max(0.5, Drop);

	auto Relative = [&](ESegment Segment) { return Parts[Plan[Segment].Parent]->GetComponentQuat().Inverse() * Parts[Segment]->GetComponentQuat(); };
	auto Turning = [&](ESegment Segment)
	{
		const UPrimitiveComponent* Parent = Parts[Plan[Segment].Parent];
		return Parent->GetComponentQuat().UnrotateVector(Parts[Segment]->GetPhysicsAngularVelocityInRadians() - Parent->GetPhysicsAngularVelocityInRadians());
	};
	const FQuat ThighNow = Relative(Thighs[Side]);
	const FQuat ShankNow = Relative(Shanks[Side]);
	const double HipBend = FMath::UnwindRadians(ThighNow.GetTwistAngle(FVector::RightVector));
	const double KneeBend = FMath::UnwindRadians(ShankNow.GetTwistAngle(FVector::RightVector));
	const FVector HipTurning = Turning(Thighs[Side]);
	const FVector KneeTurning = Turning(Shanks[Side]);
	const double Pitch = FMath::Atan2(PelvisNow.GetAxisX() | FVector::DownVector, PelvisNow.GetAxisZ().Z);
	const double PitchRate = Parts[Pelvis]->GetPhysicsAngularVelocityInRadians() | PelvisNow.GetAxisY();

	// The gentlest way to get there in the time left. The knee first folds, to make the leg short and quick.
	const double Soonest = FMath::Max(SmoothSeconds, SmoothFrames * DeltaSeconds);
	auto Ease = [HalfFrame, Soonest](double From, double Rate, double End, double EndRate, double Seconds)
	{
		const double Left = FMath::Max(Seconds, Soonest);
		End += EndRate * (Left - Seconds); // a plan that reaches past the landing has to go on sweeping, or the foot would still fly forward when it lands
		const double First = 6 * (End - From) / (Left * Left) - (4 * Rate + 2 * EndRate) / Left;
		const double Last = -6 * (End - From) / (Left * Left) + (2 * Rate + 4 * EndRate) / Left;
		return FMath::Clamp(FMath::Lerp(First, Last, FMath::Min(1.0, HalfFrame / Left)), -300.0, 300.0);
	};
	// Lower hips take a tighter fold to keep the toes off the ground.
	const double Room = FMath::Clamp(Hip.Z - Body.Ground - ClearM, 0.35, 0.88);
	const double Needed = FMath::Acos(FMath::Clamp((Room * Room - 0.46 * 0.46 - 0.44 * 0.44) / (2 * 0.46 * 0.44), -0.7, 1.0));
	const double Fold = FMath::Max(Needed, FMath::DegreesToRadians(FMath::Lerp(FoldSlowDeg, FoldFastDeg, FMath::Clamp(Speed / 6, 0.0, 1.0))));
	const double FoldLeft = Whole * FoldAt - SwingTime[Side];
	// The thigh comes up first and the shin reaches out after it.
	// It has to turn around early enough, and high enough, to come down as fast as the ground passes by.
	const double Turnaround = FMath::Max(0.0, Sweep / HipBackRate);
	const double HipLeft = FMath::Lerp(Whole * HipAt - SwingTime[Side], ToLand - Turnaround, Finely);
	const double HipOver = FMath::Lerp(FMath::DegreesToRadians(HipOverDeg), 0.5 * Sweep * Turnaround, Finely);
	double HipGain = HipLeft > HalfFrame ? Ease(HipBend, HipTurning.Y, HipEnd - HipOver, 0, HipLeft) : Ease(HipBend, HipTurning.Y, HipEnd, Sweep - PitchRate, ToLand);
	double KneeGain = FoldLeft > HalfFrame ? Ease(KneeBend, KneeTurning.Y, Fold, 0, FoldLeft) : Ease(KneeBend, KneeTurning.Y, KneeEnd, 0, ToLand);

	// Do not straighten the knee before the thigh is far enough forward, or the toes scrape the ground on the way past.
	if (ToLand > GapUntil)
	{
		const double ThighSoon = Pitch + HipBend + (PitchRate + HipTurning.Y) * GapSeconds;
		const double HipUp = Hip.Z + Body.Velocity.Z * GapSeconds - Body.Ground - 0.46 * FMath::Cos(ThighSoon) - ToeGapM;
		double Straightest = FMath::Max(KneeBend, FMath::DegreesToRadians(40.0));
		for (; Straightest > KneeEnd; Straightest -= 0.05)
		{
			const double ShinThen = ThighSoon + Straightest;
			const double Sole = ShinThen + FMath::DegreesToRadians(ToesUpDeg);
			if (HipUp - 0.44 * FMath::Cos(ShinThen) < 0.08 * FMath::Cos(Sole) + 0.19 * FMath::Sin(Sole))
			{
				break;
			}
		}
		if (Straightest > KneeEnd)
		{
			const double Hurry = FMath::Min(GapRate, GapFrames / DeltaSeconds);
			KneeGain = FMath::Max(KneeGain, Hurry * Hurry * (Straightest + 0.05 - KneeBend) - 2 * Hurry * KneeTurning.Y);
			KneeGain = FMath::Min(KneeGain, 300.0);
		}
	}

	// Muscles only move a joint so fast.
	HipGain = FMath::Clamp(HipGain, (-HipSpeed - HipTurning.Y) / DeltaSeconds, (HipSpeed - HipTurning.Y) / DeltaSeconds);
	KneeGain = FMath::Clamp(KneeGain, (-KneeSpeed - KneeTurning.Y) / DeltaSeconds, (KneeSpeed - KneeTurning.Y) / DeltaSeconds);

	// The turning effort that takes, for a thigh with a shin hanging from it.
	constexpr double ThighLength = 0.46;
	constexpr double ShinArm = 0.28;
	const double ShinMass = MassKg * (Plan[ShankL].MassFraction + Plan[FootL].MassFraction);
	const double ThighMass = MassKg * Plan[ThighL].MassFraction;
	const double Thigh = Pitch + HipBend + (PitchRate + HipTurning.Y) * HalfFrame;
	const double Shin = Thigh + KneeBend + KneeTurning.Y * HalfFrame;
	const double ThighRate = PitchRate + HipTurning.Y;
	const double ShinRate = ThighRate + KneeTurning.Y;
	const double Coupling = ShinMass * ThighLength * ShinArm;
	const double Gravity = Lifted; // what hangs from a falling body weighs nothing
	const double OfThigh = 0.25 + ThighMass * 0.053 + ShinMass * ThighLength * ThighLength;
	const double OfShin = 0.135 + ShinMass * ShinArm * ShinArm;
	const double Shared = Coupling * FMath::Cos(Thigh - Shin);
	const double Fling = Coupling * FMath::Sin(Thigh - Shin);
	const double OnShin = Gravity * ShinMass * ShinArm * FMath::Sin(Shin) - Fling * ThighRate * ThighRate;
	const double OnThigh = Gravity * (ThighMass * 0.23 + ShinMass * ThighLength) * FMath::Sin(Thigh) + Fling * ShinRate * ShinRate + OnShin;
	// The hip is only so strong. What it cannot do, the knee must not count on.
	const double HipNm = FMath::Clamp((OfThigh + OfShin + 2 * Shared) * HipGain + (OfShin + Shared) * KneeGain + OnThigh, -StrengthNm(Thighs[Side], false), StrengthNm(Thighs[Side], true));
	const double HipDoes = (HipNm - OnThigh - (OfShin + Shared) * KneeGain) / (OfThigh + OfShin + 2 * Shared);
	double KneeNm = OfShin * (HipDoes + KneeGain) + Shared * HipDoes + OnShin;
	// A toe that drags holds the whole leg back, so first of all the foot has to come off the ground.
	if ((FoldLeft > HalfFrame || ToLand > GapUntil + 0.03) && Body.Sole[Side] - Body.Ground < FoldBelowM && KneeBend < Fold && KneeTurning.Y < KneeSpeed * 0.5)
	{
		KneeNm = FMath::Max(KneeNm, FoldNm);
	}

	// Sideways the leg simply goes to where it will land, a little wide of the other one on the way.
	const FQuat Wide(FVector::ForwardVector, FMath::DegreesToRadians(-PassWideDeg * Outward[Side] * FMath::Sin(PI * S)));
	const FQuat AsideNow = Wide * FQuat::Slerp(FQuat::Identity, Aside, FMath::SmoothStep(0.0, 0.8, S));
	const FVector Across = PelvisNow.GetAxisY();
	TurnJoint(Thighs[Side], Across * HipNm);
	TurnJoint(Shanks[Side], Parts[Thighs[Side]]->GetRightVector() * FMath::Clamp(KneeNm, -StrengthNm(Shanks[Side], false), StrengthNm(Shanks[Side], true)));
	AimJoint(Thighs[Side], AsideNow * FQuat(FVector::RightVector, HipBend + HipTurning.Y * HalfFrame), 1, 0.005);
	AimJoint(Shanks[Side], FQuat(FVector::RightVector, KneeBend + KneeTurning.Y * HalfFrame), KneeHold, 0.005);
	// In the air the foot hangs from the shin with the toes up a little. It comes down almost flat.
	const double Pointed = FMath::DegreesToRadians(ToesUpDeg) * FMath::SmoothStep(0.0, 0.3, S);
	const double Toes = FMath::Lerp(Pointed, HeelUp - Shin, FMath::SmoothStep(0.6, 0.95, S));
	AimJoint(Feet[Side], FQuat(FVector::RightVector, Toes), 1, PoseDamping);

	return Across * HipNm;
}
