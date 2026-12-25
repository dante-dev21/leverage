// How the athlete runs, cuts and stops. The planted leg does the pushing, and the help described in docs/PHYSICS.md does what the leg cannot yet.
#include "Athlete.h"
#include "AthleteParts.h"
#include "BodyMechanics.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "HAL/IConsoleManager.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	TAutoConsoleVariable<float> CVarHelp(TEXT("lev.Help"), 1.f, TEXT("How much of the balancing help a running body may use, 0 to 1."));
	TAutoConsoleVariable<float> CVarPush(TEXT("lev.Push"), 0.f, TEXT("Quick feet: a push from nowhere that turns and starts a runner sooner than his feet can, 0 to 1. The B key switches it in one on one."));

	// Speed
	constexpr double RoughSpeedMps = 7;     // at 30 fps he steers his legs too coarsely for more, whatever his top speed
	constexpr double FineSpeedMps = 9;      // from 60 fps
	constexpr double RoughFade = 1;
	constexpr double FineFade = 1.15;       // the push fades out at this many times his top speed, because every landing costs some speed again
	constexpr double CarefulDrive = 0.75;   // of the push, at 30 fps, with the pads down and against someone, where the legs cannot keep up with a harder one
	constexpr double TurnDrive = 0.89;      // of the push, just after a turn
	constexpr double TurnMemory = 0.6;      // this long after a turn he drives fully again, seconds
	constexpr double LowSpeed = 0.7;        // of the speed upright, with the pads all the way down
	constexpr double DuckSpeed = 0.85;      // the same for a carrier who ducks, see IsDucking
	constexpr double SpeedSeconds = 0.25;   // to make up a difference in speed, if muscle and grip allow
	constexpr double GripShare = 0.6;       // of the grip that running plans with
	constexpr double CutGripShare = 0.7;    // when turning or braking
	constexpr double AbleCutGripShare = 0.8; // and when he is able to take the long steps for it
	constexpr double StartGripShare = 0.85; // when speeding up
	constexpr double SpeedUpMps = 3;        // still to go, when speeding up counts in full
	constexpr double CutFromMps = 1;        // off to the side or too fast, when it starts to count as turning or braking
	constexpr double CutFullMps = 3;        // and when it counts in full
	constexpr double CarefulSeconds = 0.02; // with longer frames he takes more care, both starting and cutting
	constexpr double TurnRate = 6;          // of the heading, rad/s
	constexpr double HeadingLead = 0.5;     // of the heading over the hips, rad
	constexpr double SideOnDeg = 80;        // between facing and moving

	// A hard push, to speed up or to cut, takes other steps than a steady run. This is how hard it has to be for that, m/s^2.
	constexpr double HardFrom = 2.5;
	constexpr double HardTo = 6;
	constexpr double AblePads = 0.5;        // how far down the pads may be for it. A tackler, who is lower, keeps the shorter steps

	// Height and lean
	constexpr double RunHipM = 0.95;        // height of the pelvis
	constexpr double LowDropM = 0.2;        // with the pads all the way down
	constexpr double DuckDropM = 0.13;      // ducking. Any deeper and his knees have too little left to push with when he is hit
	constexpr double DropMps = 0.3;
	constexpr double HardDropMps = 0.6;
	constexpr double HardSinkM = 0.06;      // lower hips leave the back leg more room to push
	constexpr double HardCutSinkM = 0.1;
	constexpr double CutSinkM = 0.08;       // so that the leg reaches further to the side
	constexpr double LeanDeg = -4;          // at speed
	constexpr double LeanPerG = 0.12;       // into the push, rad
	constexpr double HardLeanPerG = 0.35;
	constexpr double CutLeanPerG = 0.2;     // the legs swing across in a cut and throw the trunk over further by themselves
	constexpr double LowLeanDeg = 30;       // with the pads all the way down
	constexpr double DuckLeanDeg = 40;      // ducking he gets under the hit with his trunk, not with his knees
	constexpr double DuckCutLeanDeg = 20;   // in a cut, where he trips over his own feet with more
	constexpr double DuckHitLeanDeg = 10;   // with someone on him. Nothing helps to hold the trunk up there, and he would topple over the man he meets

	// Rhythm
	constexpr double FirstStanceSeconds = 0.25;
	constexpr double ShortestStance = 0.1;
	constexpr double LongestStance = 0.25;
	constexpr double StanceTravelM = 0.91;  // how far the body passes over a foot
	constexpr double HardTravelM = 0.7;     // when speeding up
	constexpr double AirSeconds = 0.115;    // between two steps
	constexpr double RealAir = 0.7;         // how much he goes by the way he really flies, not by the plan, when timing a landing
	constexpr double LandLowerM = 0.08;     // how much lower than usual the hips are when a foot lands
	constexpr double HardLandLowerM = 0.04; // the hips are low already
	constexpr double ShortestAir = 0.015;
	constexpr double LongestAir = 0.138;    // that he plans for
	constexpr double LongestCutAir = 0.2;   // and that he reckons with once he is up
	constexpr double SwingSeconds = 0.2;    // to swing a leg round
	constexpr double SwingPerMps = 0.025;   // and more at speed
	constexpr double CutSwingPerMps = 0.005;
	constexpr double SwingRate = 100;       // how fast a hip gets a leg up to speed, rad/s^2
	constexpr double LongestPush = 0.3;     // that a foot waits for the other one
	constexpr double ReachBackM = 0.6;      // from hip to ankle before the leg runs out
	constexpr double StartReachM = 0.45;    // speeding up takes shorter, quicker steps, because a leg far behind pushes weakly
	constexpr double AbleStartReachM = 0.5; // but not as weakly when it may give up some height
	constexpr double ReachAsideM = 0.42;
	constexpr double StraightLegM = 0.91;   // from hip to ankle
	constexpr double HeelReachM = 0.12;     // further back, with the heel up
	constexpr double HangOn = 1.3;          // how much longer a foot may stay while the body is still sinking

	// The leg on the ground
	constexpr double HighHeightRate = 25;   // how much height matters next to leaving the ground at the right speed, 1/s^2
	constexpr double LowHeightRate = 100;   // with the pads all the way down
	constexpr double LowRise = 0.5;         // of the usual bounce, with the pads all the way down
	constexpr double LeastUp = 0.6;         // of the body's weight
	constexpr double GripUse = 0.6;         // of how hard the foot presses down, how hard it may push along the ground
	constexpr double AlongFirst = 3;        // how much more the push along the ground matters than the push up, when a joint is too weak for both
	constexpr double SteepestPush = 0.65;   // along the ground, of what presses down, before a foot slips
	constexpr double ShinNm = 50;           // lifts the toes, and so lets the heel press
	constexpr double CalfNm = 190;
	constexpr double LatePush = 0.7;        // how much more of the push comes late in the step than early
	constexpr double StartLatePush = 0.2;   // when speeding up, where the hip has little to hold back
	constexpr double PoseShare = 0.05;      // how firmly the pushing leg also keeps its shape
	constexpr double PoseFirmness = 0.7;
	constexpr double PoseDamping = 0.02;
	constexpr double TrunkRate = 10;        // rad/s
	constexpr double FineTrunkRate = 15;    // upright, from 60 fps. Any slower frame would make it shake
	constexpr double HardTrunkRate = 10;    // a stiffer trunk takes the push away from the legs
	constexpr double HipTurnNm = 35;        // the hip on the ground turns the pelvis back to where he is going, a modest share of what a hip can do

	// Where the next foot lands
	constexpr double PlaceMost = 0.8;       // m/s^2 of the wanted push that the foot is placed for. More looks bolder and falls more
	constexpr double HardPlaceMost = 2;     // when speeding up. In a cut it still makes him fall
	constexpr double PlaceThrough = 3;      // the same for a tackler who has met his man. No help holds him up any more, but that man does
	constexpr double PlaceBackM = 0.45;     // behind the body at most when speeding up
	constexpr double HardPlaceBackM = 0.55;
	constexpr double TrackM = 0.06;         // of each foot from the middle
	constexpr double ClosestM = -0.03;      // how far a foot may land across the line of its hip
	constexpr double CutClosestM = -0.2;    // when turning or braking. The inside foot has to cross under the body to push the right way
	constexpr double AbleCutClosestM = -0.35; // and when he is able to take the long steps for it
	constexpr double LandAhead = 0.5;       // of the way the body passes over a foot, how much is still to come when it lands
	constexpr double LandAheadFast = 0.4;   // at speed. A foot far ahead brakes, and the hip cannot carry the body on it
	constexpr double LandAheadFromMps = 4;
	constexpr double LandAheadToMps = 8;
	constexpr double LandLegM = 0.875;      // a leg lands a little bent
	constexpr double CutLandLegM = 0.82;    // and more so in a cut, or he vaults over it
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
	// Quick feet, lev.Push: a second push from nowhere, off unless the player turns it on. See docs/PHYSICS.md.
	constexpr double QuickPushN = 450;      // at most, on 100 kg, the same for both players
	constexpr double PushToShare = 0.8;     // of the speed he wants, that it helps him to. His legs alone bring him further than that
	constexpr double PushFromMps = 0.5;     // still to change, when it begins
	constexpr double PushFullMps = 1.5;     // and when all of it is there
	constexpr double PushRampSeconds = 0.03; // to come and to go
	constexpr double PushSparesLegs = 0.3;  // of the push, that the legs do less. Legs that do all they can as well make him fall
	constexpr double PushStanceShare = 1;   // of the next step on the ground, that the foot is placed for the push
	constexpr double TouchM = 1;            // from middle to middle, when arms begin to reach
	constexpr double PushFadeSeconds = 0.15; // before he could touch someone
	constexpr double PushIntoFromSeconds = 1; // before that, when it stops driving him at the other one. To the side it goes on
	constexpr double PushIntoToSeconds = 0.5;
	constexpr double PushSlowMps = 3;       // slower than this, his legs cannot come round as fast as it would push him, so it waits until he faces the new way
	constexpr double PushFastMps = 6;
	constexpr double PushFacingFrom = 0.3;  // cosine between where he faces and where it pushes, when it stops waiting
	constexpr double PushFacingTo = 0.95;
	constexpr double PushBrakesMps = 1.5;   // still the old way: while he goes back faster than this it brakes him and waits for nothing
	constexpr double PushRoughly = 0.5;     // of it at 30 fps, where he answers too late for more
	constexpr double PushBeyondFromM = 0.05; // in front of both feet
	constexpr double PushBeyondToM = 0.2;
	constexpr double PushBackSeconds = 0.3; // that his own speed takes to bring him back over them, while he brakes
	constexpr double PushTippedFromDeg = 15; // off the way he means to lean
	constexpr double PushTippedToDeg = 40;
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
	return Effort > 0.1 ? FVector2D(Intent.Move).GetSafeNormal() * FMath::Min<double>(Profile.TopSpeedMps, FMath::Lerp(RoughSpeedMps, FineSpeedMps, Finely)) * FMath::Pow(Effort, 0.75) * FMath::Lerp(1.0, IsDucking() ? DuckSpeed : LowSpeed, static_cast<double>(Intent.PadLevel)) : FVector2D::ZeroVector;
}

bool AAthlete::IsDucking() const
{
	return Ball && Intent.PadLevel > 0;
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
	const double Freely = Finely * (1 - JustTurned);
	// A tackler who has met his man gives all he has.
	const double DriveN = Profile.DriveForceN * (IsDrivingThrough() ? 1.0 : FMath::Lerp(CarefulDrive, FMath::Lerp(1.0, TurnDrive, JustTurned), Able));
	const double Muscle = BodyMechanics::DriveForceAtSpeedN(DriveN, Velocity.Size(), Profile.TopSpeedMps * FMath::Lerp(RoughFade, FineFade, Freely)) / MassKg;
	if (Ahead > Muscle)
	{
		Acceleration -= Way * (Ahead - Muscle);
	}
	const double Share = GripShare + (FMath::Lerp(CutGripShare, AbleCutGripShare, Able) - GripShare) * Cutting + (StartGripShare - GripShare) * SpeedingUp;
	return Clamped(Acceleration, Share * Profile.CleatFriction * SimUnits::GravityMps2);
}

double AAthlete::SecondsToMeeting(FVector2D& Towards) const
{
	double Soonest = UE_BIG_NUMBER;
	for (TActorIterator<AAthlete> It(GetWorld()); It; ++It)
	{
		if (*It != this)
		{
			const FVector2D To = FVector2D(It->CentreOfMass() - CentreOfMass()) * SimUnits::MPerCm;
			const double Closing = FVector2D(CentreOfMassVelocity() - It->CentreOfMassVelocity()) * SimUnits::MPerCm | To.GetSafeNormal();
			const double Seconds = FMath::Max(0.0, To.Size() - TouchM) / FMath::Max(Closing, 0.1);
			if (Seconds < Soonest)
			{
				Soonest = Seconds;
				Towards = To.GetSafeNormal();
			}
		}
	}
	return Soonest;
}

void AAthlete::PushOn(const FSense& Body, float DeltaSeconds)
{
	// Not with the pads down: bent over like that it makes him fall when he turns.
	const double Share = FMath::Clamp(CVarPush.GetValueOnGameThread(), 0.f, 1.f) * (1 - FMath::Clamp(Intent.PadLevel, 0.f, 1.f));
	if (Share <= 0 || InTouch > 0.f || Shaky > 0.f)
	{
		Pushing = FVector2D::ZeroVector;
		return;
	}
	const FVector2D Velocity(Body.Velocity);
	// Running straight on he never gets as fast as he wants, so ahead it helps him only up to a speed that he reaches anyway.
	const FVector2D Wanted = WantedVelocity();
	const FVector2D Way = Wanted.GetSafeNormal();
	const double Along = Velocity | Way;
	const FVector2D Missing = Way * FMath::Max(0.0, Wanted.Size() * PushToShare - Along) - (Velocity - Way * Along);
	const FVector2D Aim = Missing.GetSafeNormal();
	const double Needed = FMath::SmoothStep(PushFromMps, PushFullMps, Missing.Size());
	const double Slow = (1 - FMath::SmoothStep(PushSlowMps, PushFastMps, Velocity.Size())) * FMath::SmoothStep(-PushBrakesMps, 0.0, Along);
	const double Faces = 1 - Slow * (1 - FMath::SmoothStep(PushFacingFrom, PushFacingTo, FVector2D(Heading) | Aim));
	// With both feet behind him already it would only push him over. While he brakes, his own speed still brings him back over them.
	const FVector2D Middle(Body.Mass);
	const double Beyond = FMath::Min((Middle - Body.Foot[0]) | Aim, (Middle - Body.Foot[1]) | Aim) + FMath::Min(0.0, Velocity | Aim) * PushBackSeconds;
	const double Tipped = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Parts[Chest]->GetUpVector() | FVector(RunLean, 1).GetSafeNormal(), -1.0, 1.0)));
	const double Steady = (1 - FMath::SmoothStep(PushBeyondFromM, PushBeyondToM, Beyond)) * (1 - FMath::SmoothStep(PushTippedFromDeg, PushTippedToDeg, Tipped));
	FVector2D Towards = FVector2D::ZeroVector;
	const double Meeting = SecondsToMeeting(Towards);
	const double Free = FMath::Clamp(Meeting / PushFadeSeconds, 0.0, 1.0) * Steady * Faces;
	const double Most = QuickPushN * Share * FMath::Lerp(PushRoughly, 1.0, Finely) / 100;
	FVector2D Wish = Aim * (Most * Needed * Free);
	// Shortly before they meet it stops driving him at the other one. Both still arrive about 1 m/s faster, because they got up to speed sooner.
	Wish -= Towards * (FMath::Max(0.0, Wish | Towards) * (1 - FMath::SmoothStep(PushIntoToSeconds, PushIntoFromSeconds, Meeting)));
	// It comes and goes within a moment, not from one frame to the next.
	Pushing = Clamped(Pushing + Clamped(Wish - Pushing, Most * DeltaSeconds / PushRampSeconds), Most * Free);
	// Every part gets its share by weight, so that it does not tip him over. For the body it is as if the field sloped.
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Parts[Index]->AddForce(FVector(Pushing * MassKg * Segments()[Index].MassFraction, 0) * SimUnits::UEForcePerN);
	}
	PushedN = FVector(Pushing * MassKg, 0);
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
	JustTurned = 0; // whatever he did before he stopped
	SwingNeeds[0] = SwingNeeds[1] = 0;
	StanceSeconds = static_cast<float>(FirstStanceSeconds);
	FlightSeconds = 0.f;
	FlightTime = 0.f;
	SwingTime[Swing] = 0.f;
	Drift = FVector2D::ZeroVector;
	Pushing = FVector2D::ZeroVector;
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
	const double Planned = FMath::Clamp(FMath::Lerp(StanceTravelM, HardTravelM, Hard * (1 - Cutting)) / FMath::Max(Speed, 0.1), ShortestStance, LongestStance);
	const double Room = FMath::Max(0.0, FMath::Lerp(PlaceBackM, HardPlaceBackM, Hard) - FMath::Max(0.0, Velocity | Drive) * Planned * 0.5 - 0.03);
	const double Most = IsDrivingThrough() ? PlaceThrough : FMath::Lerp(PlaceMost, HardPlaceMost, Hard * (1 - Cutting));
	Placing = Clamped(Acceleration, FMath::Min(Most, FMath::Lerp(Most, Room / Fall, FMath::Clamp((Way | Drive) + 1, 0.0, 1.0))));
	StanceNext = Planned;
	// A hard push needs the ground, so he is in the air only as long as the other leg still has to swing round.
	const double RoundSeconds = SwingSeconds + FMath::Lerp(SwingPerMps, CutSwingPerMps, Cutting) * Speed;
	FlightSeconds = FMath::Lerp(AirSeconds * FMath::Clamp(Speed / 4, 0.25, 1.0), FMath::Clamp((RoundSeconds - Planned) * 0.5, ShortestAir, LongestAir), Hard);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		SwingTime[Side] += DeltaSeconds;
	}
	if (StanceSide != INDEX_NONE)
	{
		StanceTime += DeltaSeconds;
		// This foot goes on pushing until the other one is nearly there.
		const double Ready = SwingNeeds[1 - StanceSide];
		const double Wait = StanceTime + Ready - ShortestAir;
		if (Wait > StanceSeconds)
		{
			StanceSeconds = FMath::Lerp(static_cast<double>(StanceSeconds), FMath::Min(Wait, LongestPush), Hard);
		}
		// Leave the ground before the leg runs out of length.
		const FVector Hip = Body.Pelvis + Parts[Pelvis]->GetComponentQuat().RotateVector(Segments()[Thighs[StanceSide]].Joint - Segments()[Pelvis].Centre);
		// With the heel up a leg reaches far back. To the side it does not.
		const FVector2D Toe = FVector2D(Parts[Feet[StanceSide]]->GetForwardVector()).GetSafeNormal();
		const FVector2D Off = FVector2D(Hip) - FVector2D(Body.Ankle[StanceSide]);
		const double ReachBack = FMath::Lerp(ReachBackM, FMath::Lerp(StartReachM, AbleStartReachM, Able), SpeedingUp);
		// The lower the hips, the further a leg reaches before it is straight.
		const double Tall = Hip.Z + FMath::Min(0.0, Body.Velocity.Z) * DeltaSeconds - Body.Ground - 0.08;
		const double Flat = FMath::Sqrt(FMath::Max(0.05, StraightLegM * StraightLegM - Tall * Tall));
		const double Beside = FMath::Lerp(ReachAsideM, Flat, Hard);
		const double Behind = FMath::Lerp(ReachBack, FMath::Min(ReachBackM, Flat + HeelReachM), Cutting * Hard);
		const FVector2D Used((Off | Toe) / Behind, (Off ^ Toe) / Beside);
		const FVector2D Using((Velocity | Toe) / Behind, (Velocity ^ Toe) / Beside);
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
		FlightSeconds = FMath::Lerp(static_cast<double>(FlightSeconds), FMath::Clamp(Ready - FMath::Max(0.0, static_cast<double>(StanceSeconds - StanceTime)), ShortestAir, LongestAir), Hard);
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
		const double Above = FMath::Max(0.0, Body.Pelvis.Z - (Body.Ground + RideHeight - FMath::Lerp(LandLowerM, HardLandLowerM, Hard)));
		const double Down = (Body.Velocity.Z + FMath::Sqrt(FMath::Square(Body.Velocity.Z) + 2 * SimUnits::GravityMps2 * Above)) / SimUnits::GravityMps2;
		// A cut to the side can throw him up further than planned. A leg that is out early then hangs there, and swings past where it should land.
		const double Sideways = FMath::Min(1.0, 2 * FMath::Abs(Way ^ Drive));
		const double Longest = FMath::Max(1.5 * FlightSeconds, LongestCutAir * Hard * Cutting * Sideways);
		FlightSeconds = FMath::Lerp(static_cast<double>(FlightSeconds), FMath::Clamp(FlightTime + Down, 0.5 * FlightSeconds, Longest), RealAir * Finely);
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
	// Nothing helps him balance against another athlete, and the long steps lean on that help. Someone who just got up finds his feet first.
	// Someone who ducks keeps them until he is hit: it is the speed he brings and the feet behind him that carry him on.
	const bool bDucks = IsDucking();
	Able = InTouch > 0.f || Shaky > 0.f ? 0.0 : Finely * (bDucks ? 1.0 : FMath::Clamp(1 - Intent.PadLevel / AblePads, 0.0, 1.0));
	Judge(Velocity, DeltaSeconds);
	TurnHeading(Velocity, DeltaSeconds);
	PushOn(Body, DeltaSeconds);
	FVector2D Acceleration = WantedAcceleration(Velocity);
	if (!Pushing.IsZero())
	{
		Acceleration -= Pushing * PushSparesLegs;
	}
	Hard = FMath::GetMappedRangeValueClamped(FVector2D(HardFrom, HardTo), FVector2D(0, 1), Acceleration.Size()) * Able;
	Stride(Body, Acceleration, DeltaSeconds);
	if (!Pushing.IsZero())
	{
		// A foot behind the body lets it fall the way he wants to go. The push already does that.
		Placing *= 1 - FMath::Min(1.0, Pushing.Size() * 100 / QuickPushN);
	}
	FeelStride(DeltaSeconds);
	bAlert = false;
	RideHeight = FMath::FInterpConstantTo(RideHeight, static_cast<float>(RunHipM - (bDucks ? DuckDropM : LowDropM) * Intent.PadLevel - FMath::Lerp(HardSinkM, HardCutSinkM, Cutting) * Hard), DeltaSeconds, FMath::Lerp(DropMps, HardDropMps, Hard));

	FVector SwingNm = FVector::ZeroVector;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side != StanceSide)
		{
			FSense Then = Body;
			if (!Pushing.IsZero())
			{
				// The push goes on until this foot lands, and while it carries him, so it has to come down for the speed he will have by then.
				Then.Velocity += FVector(Pushing, 0) * (SecondsToLanding(Side) + StanceNext * PushStanceShare);
			}
			SwingNm += SwingLeg(Side, Then, Acceleration, DeltaSeconds);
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
	for (int32 Link = 0; Link < 3; ++Link)
	{
		// The targets stay put for the whole frame while the body flies on, so work from where each joint will be halfway.
		const FSegmentPlan& Segment = Plan[Chain[Link]];
		const UPrimitiveComponent* Bone = Parts[Chain[Link]];
		const FVector Spot = Bone->GetComponentTransform().TransformPositionNoScale((Segment.Joint - Segment.Centre) * SimUnits::CmPerM);
		Joint[Link] = (Spot + Bone->GetPhysicsLinearVelocityAtPoint(Spot) * HalfFrame) * SimUnits::MPerCm;
	}
	auto StrongestNm = [&](int32 Link, const FVector& TorqueNm)
	{
		return (1 - PoseShare) * StrengthNm(Chain[Link], (TorqueNm | Parts[Plan[Chain[Link]].Parent]->GetRightVector()) > 0);
	};
	// A push is only as strong as the weakest joint in the leg.
	auto Share = [&](const FVector& PushN)
	{
		double Least = 1;
		for (int32 Link = 0; Link < 3; ++Link)
		{
			const FVector TorqueNm = -FVector::CrossProduct(PressureM - Joint[Link], PushN);
			Least = FMath::Min(Least, StrongestNm(Link, TorqueNm) / FMath::Max(TorqueNm.Size(), 1.0));
		}
		return Least;
	};
	FVector PushN = WantedN;
	if ((Able > 0.5 || IsDrivingThrough()) && Share(WantedN) < 1)
	{
		// Rather than weaken all of the push, find the nearest one that every joint can hold. Late in a step that saves most of the push forward.
		const FVector Easy(1 / AlongFirst, 1 / AlongFirst, 1);
		for (int32 Round = 0; Round < 8; ++Round)
		{
			for (int32 Link = 0; Link < 3; ++Link)
			{
				const FVector Arm = PressureM - Joint[Link];
				const FVector TorqueNm = -FVector::CrossProduct(Arm, PushN);
				const double Over = TorqueNm.Size() - StrongestNm(Link, TorqueNm);
				if (Over > 0)
				{
					const FVector Growing = FVector::CrossProduct(Arm, TorqueNm.GetSafeNormal()); // of the torque with the push
					const FVector Less = Growing * Easy;
					PushN -= Less * (Over / FMath::Max(Growing | Less, 1e-6));
				}
			}
			PushN.Z = FMath::Clamp(PushN.Z, 0.0, WantedN.Z);
			PushN = FVector(Clamped(FVector2D(PushN), SteepestPush * PushN.Z), PushN.Z);
		}
	}
	const FVector ForceN = PushN * Share(PushN);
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
	const FVector2D LeanAim = Clamped(Acceleration * (FMath::Lerp(LeanPerG, FMath::Lerp(HardLeanPerG, CutLeanPerG, Cutting), Hard) / SimUnits::GravityMps2), 0.5) + FVector2D(Heading) * FMath::DegreesToRadians(LeanDeg) * FMath::Clamp(Body.Velocity.Size2D() / 4, 0.0, 1.0)
		+ FVector2D(Heading) * FMath::DegreesToRadians((IsDucking() ? InTouch > 0.f ? DuckHitLeanDeg : FMath::Lerp(DuckLeanDeg, DuckCutLeanDeg, Cutting) : LowLeanDeg) * Intent.PadLevel);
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
	// Ducking he needs his legs for speed and for the hit instead, so he looks after his height as usual, unless he thinks too seldom to get away with it.
	const bool bDucks = IsDucking();
	const double Rise = SimUnits::GravityMps2 * FlightSeconds * 0.5 * FMath::Lerp(1.0, LowRise, bDucks && InTouch > 0.f ? 0.0 : Low);
	const double HeightRate = FMath::Lerp(HighHeightRate, LowHeightRate, bDucks ? Low * (1 - Finely) : Low);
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
	const double Rate = FMath::Lerp(FMath::Lerp(TrunkRate, FineTrunkRate, Able), HardTrunkRate, Hard);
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
	Land += Right * (Outward[Side] * FMath::Max(0.0, FMath::Lerp(ClosestM, FMath::Lerp(CutClosestM, AbleCutClosestM, Able), Cutting) - Out));
	// Where the hip will be when the foot lands, falling freely for the last part.
	const double Falling = FMath::Min(ToLand, FlightSeconds);
	double HipThen = StanceSide == INDEX_NONE ? Hip.Z + Body.Velocity.Z * Falling - 0.5 * SimUnits::GravityMps2 * Falling * Falling : Body.Ground + RideHeight - 0.04;
	if (StanceSide != INDEX_NONE)
	{
		// In a cut the hips do not get down to the planned height in time. Counting on that, the leg would have to pull in at the last moment.
		// He leaves the ground where the push takes him, and comes down again to the same height.
		const double Left = FMath::Max(0.0, static_cast<double>(StanceSeconds - StanceTime));
		HipThen = FMath::Lerp(HipThen, Hip.Z + 0.5 * (Body.Velocity.Z + 0.5 * SimUnits::GravityMps2 * FlightSeconds) * Left, Hard * Cutting);
	}
	const double Drop = HipThen - (Body.Ground + 0.08 + 0.02);
	const double LandLeg = FMath::Lerp(LandLegM, CutLandLegM, Hard * Cutting);
	const double Reach = FMath::Sqrt(FMath::Max(0.01, LandLeg * LandLeg - Drop * Drop));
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
	// How long this leg still needs to come round, as fast as the hip can swing it. The foot on the ground waits for that.
	const double Gap = HipBend - (HipEnd - HipOver) + HipTurning.Y * FMath::Abs(HipTurning.Y) / (2 * SwingRate);
	SwingNeeds[Side] = FMath::Max(0.0, HipTurning.Y / SwingRate + FMath::Sqrt(6 * FMath::Max(0.0, Gap) / SwingRate)) + Turnaround;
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
	// In a cut it has so far to go that it is still on its way when it lands.
	const FQuat AsideNow = Wide * FQuat::Slerp(FQuat::Identity, Aside, FMath::SmoothStep(0.0, FMath::Lerp(0.8, 1.0, Cutting * Able), S));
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
