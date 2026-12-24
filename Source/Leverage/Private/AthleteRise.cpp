// How the athlete falls and gets up again. Hands, knees and feet press on the grass, and nothing else lifts him.
#include "Athlete.h"
#include "ArmReach.h"
#include "AthleteParts.h"
#include "Balance.h"
#include "SimUnits.h"
#include "Support.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// All of these were found by trying them out on hundreds of falls. None is measured on people.

	// Landing.
	constexpr double LandWait = 0.3;  // seconds of falling at least
	constexpr double LandMps = 2.0;  // m/s, slower than this he may start
	constexpr double AskedWait = 0.4;  // seconds without a direction before he gives up

	// Turning over, degrees unless told otherwise.
	constexpr double PlantThigh = -50.0;  // the leading foot stands close to the hip
	constexpr double PlantShank = 110.0;
	constexpr double RollWide = 20.0;  // and to the outside
	constexpr double PlantKnee = 85.0;  // bent this far it stands
	constexpr double PlantWait = 0.6;  // seconds at most
	constexpr double RollPush = 0.8;  // seconds, then he starts again
	constexpr double RollGrace = 0.3;  // seconds before he notices that the foot has lost the grass
	constexpr double RollUpN = 1000.0;  // N, up: push of the leading foot
	constexpr double RollAsideN = 400.0;  // N, towards the side he turns to
	constexpr double RollHighM = 0.5;  // m, no push with the hips this high
	constexpr double UnderN = 700.0;  // N, up: push of the lower foot, once he is on his side
	constexpr double UnderHighM = 0.32;  // m
	constexpr double UnderAt = 0.6;  // of the way to his side
	constexpr double RollEnd = -0.6;  // of the front of the hips, up is 1 and down is -1: far enough over to stop pushing
	constexpr double HipsDone = -0.1;  // the same, for beginning to push up
	constexpr double RollDone = -0.75;  // the same, for the chest
	constexpr double AfterThigh = -60.0;  // the leading leg when it does not push
	constexpr double AfterShank = 60.0;
	constexpr double AfterFirm = 0.6;  // share of full strength, like all that end in Firm
	constexpr double UnderThigh = 5.0;  // the lower leg on his side
	constexpr double UnderShank = 90.0;
	constexpr double UnderFirm = 0.1;
	constexpr double RollTwist = 20.0;  // chest first, in each half of the trunk
	constexpr double TwistFirm = 0.7;
	constexpr double RollArm = -60.0;  // the leading arm swings across
	constexpr double UnderArm = -110.0;  // the lower arm goes up beside the head
	constexpr double FoldAt = 0.8;  // of the way to his side: from here the leading arm folds in
	constexpr double FoldBend = -20.0;
	constexpr double FoldSide = 30.0;
	constexpr double FoldElbow = -120.0;
	constexpr double FoldFirm = 0.4;

	// Pushing up on hands and knees.
	constexpr double PushM = 0.5;  // m, height of the hips
	constexpr double PushTilt = 72.0;  // degrees, of the hips
	constexpr double PushShank = 75.0;  // degrees
	constexpr double PushFirm = 0.45;
	constexpr double PushMaxTilt = 125.0;  // degrees, steeper than this he cannot step yet
	constexpr double PushWait = 0.4;  // seconds, then he steps without both hands
	constexpr double PushAgain = 1.0;  // seconds, then he places his hands again
	constexpr double HandAheadM = 0.25;  // m, before the shoulder
	constexpr double HandOutM = 0.323;  // m, from the middle
	constexpr double HandWait = 0.5;  // seconds, then a hand may stand less exactly
	constexpr double HandMissM = 0.2;  // m
	constexpr double HandLostM = 0.4;  // m, a hand this far off is placed again
	constexpr double ArmStretchM = 0.15;  // m, how far the arms push the shoulders at most
	constexpr double SettleAt = 0.3;  // how much one shoulder is higher, as a share of straight up
	constexpr double SettleUp = 0.5;  // share of the push while that is so
	constexpr double LooseFirm = 0.05;

	// Stepping under the body.
	constexpr double StepM = 0.86;  // m
	constexpr double StepTilt = 44.0;  // degrees
	constexpr double StepSpine = 25.0;  // degrees
	constexpr double SwingSeconds = 0.3;
	constexpr double LiftM = 0.12;  // m
	constexpr double LandAheadM = -0.05;  // m, before the weight
	constexpr double StepMinM = -0.35;  // m, the feet may be this far behind the weight to stand up
	constexpr double StandAtM = -0.12;  // m, the same for both together
	constexpr double StepWait = 1.5;  // seconds
	constexpr double FallenM = 0.25;  // m, lower than this he has fallen again

	// Standing up.
	constexpr double StandM = 1.1;  // m
	constexpr double StandTilt = 13.8;  // degrees
	constexpr double StandSpine = 5.0;  // degrees
	constexpr double StandRate = 1.77;  // m/s
	constexpr double ArmsFreeM = 0.9;  // m, from here the arms are free
	constexpr double UpM = 0.72;  // m, from here he stands or runs, and a runner gets help
	constexpr double UpStraight = 0.8;  // how upright, 1 is straight

	// The push from the ground.
	constexpr double RiseRate = 2.56;  // m/s
	constexpr double TiltRateDeg = 200.0;  // degrees per second
	constexpr double TiltLead = 0.5;  // rad, how far the wanted tilt may be ahead of the real one
	constexpr double PlacePull = 5.0;  // 1/s
	constexpr double HeightPull = 10.65;  // 1/s
	constexpr double TurnPull = 9.0;  // 1/s
	constexpr double TrunkInertia = 10.0;  // kg m2, of the trunk
	// What a push has to move at once, as a share of the body or of the trunk: see Spring. The rest hangs from it loosely.
	constexpr double LiftLoad = 0.6;
	constexpr double TiltLoad = 0.35;
	constexpr double SpinLoad = 0.15;  // about the length of the trunk
	constexpr double MostUpMps2 = 20.0;  // m/s2
	constexpr double StanceFirm = 0.6;

	constexpr double Planned = 0.95;       // of a joint's strength that he counts on. The rest is for turns within a frame that he cannot foresee
	constexpr double Sway = 0.1;           // rad, how far a joint may lie from where he expects it. An ankle is three times weaker one way than aside
	constexpr double Used = 0.85;          // of that, for a planned push. What is left keeps the pose
	constexpr double SwingDamping = 0.02;  // seconds
	constexpr double HoldDamping = 0.06;
	constexpr double TouchM = 0.02;        // how near the grass counts as on it

	double Rad(double Degrees) { return FMath::DegreesToRadians(Degrees); }

	/**
	 * How hard a spring pulls that is planned once for a whole frame. It goes by where the frame will end, not by where it starts,
	 * and gives way for what the pull itself changes until then. Otherwise a long frame pushes too far, and he tips.
	 */
	template <typename T>
	T Spring(const T& Off, const T& Speed, double Pull, double Load, double Frame)
	{
		const double Stiffness = Pull * Pull;
		const double Damping = 1.4 * Pull;
		return ((Off - Speed * Frame) * Stiffness - Speed * Damping) / (1 + (Damping + Stiffness * Frame) * Frame / Load);
	}

	double Toward(double From, double To, double Step)
	{
		return From + FMath::Clamp(To - From, -Step, Step);
	}
}

bool AAthlete::WantsUp() const
{
	// Between two keys there is a moment without a direction, and the whistle takes it away for good. Someone who has begun goes on
	// for a while, and once his feet come under him he finishes, because he cannot stop halfway without falling.
	const bool bAsked = Intent.Move.Size2D() > 0.1 || Rising >= ERise::Stepping || (Rising != ERise::Lying && Unasked < AskedWait);
	return !bUp && bAsked && !IsWrapping() && !WrapTarget.IsValid();
}

bool AAthlete::IsHeldFast() const
{
	int32 HandsOnMe = 0;
	for (TActorIterator<AAthlete> It(GetWorld()); It; ++It)
	{
		HandsOnMe += It->GetHeld() == this ? It->HandsHolding() : 0;
	}
	return HandsOnMe > 1;
}

void AAthlete::SetRise(ERise Next)
{
	Rising = Next;
	RiseTime = 0.f;
}

void AAthlete::Work(int32 Index, const FVector& TorqueNm, const FQuat& Relative, double Firmness, double Damping)
{
	// Bending has a strength for each way. Leaning sideways and turning have the one for bending.
	const double Bend = Planned * StrengthNm(Index, true);
	const double Unbend = Planned * StrengthNm(Index, false);
	const double Strongest = FMath::Max(Bend, Unbend); // and no turn at all is ever harder than this, however the bones lie
	UPrimitiveComponent* Parent = Parts[Segments()[Index].Parent];
	const FVector Axis = Parent->GetRightVector();
	FVector& Nm = Working[Index];
	Nm = Axis * FMath::Clamp(TorqueNm | Axis, -Used * Unbend, Used * Bend) + FVector::VectorPlaneProject(TorqueNm, Axis).GetClampedToMaxSize(Used * Bend);

	// This push keeps its direction for a whole frame while the bones turn, so it has to fit until the end of the frame,
	// also when a knock turns them twice as fast.
	const double Frame = GetWorld()->GetDeltaSeconds();
	auto After = [Frame](UPrimitiveComponent* Part, int32 Frames) { return FQuat::MakeFromRotationVector(Part->GetPhysicsAngularVelocityInRadians() * Frame * Frames) * Part->GetComponentQuat(); };
	for (int32 Frames = 1; Frames <= 2; ++Frames)
	{
		const FVector About = After(Parent, Frames).GetAxisY();
		const double Bending = Nm | About;
		const double Aside = FVector::VectorPlaneProject(Nm, About).Size();
		Nm *= FMath::Min3(1.0, Used * (Bending > 0 ? Bend : Unbend) / FMath::Max(FMath::Abs(Bending) + Aside * Sway, 1e-3), Used * Bend / FMath::Max(Aside, 1e-3));
	}
	Nm = Nm.GetClampedToMaxSize(Used * Strongest);
	TurnJoint(Index, Nm);

	// The pose gets what is left. Which way it pulls can change within a frame, so that has to be enough both ways.
	// Chaos limits a drive about each axis of the bone by itself, and what it does about several of them adds up.
	double Left = (Strongest - Nm.Size()) / UE_DOUBLE_SQRT_3;
	for (int32 Frames = 0; Frames <= 2; ++Frames)
	{
		const FVector About = After(Parent, Frames).GetAxisY();
		const FQuat Bone = After(Parts[Index], Frames);
		const double Aside = FVector::VectorPlaneProject(Nm, About).Size();
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const FVector All = Bone.RotateVector(FVector(1, Corner & 1 ? 1 : -1, Corner & 2 ? 1 : -1));
			Left = FMath::Min(Left, (FMath::Min(Bend - (Nm | About), Unbend + (Nm | About)) - Aside * Sway) / FMath::Max(FMath::Abs(All | About), 1e-3));
			Left = FMath::Min(Left, (Bend - Aside) / FMath::Max(FVector::VectorPlaneProject(All, About).Size(), 1e-3));
		}
	}
	AimJoint(Index, Relative, Firmness, Damping, 1, Left);
}

void AAthlete::PoseFall(const FSense& Body, float DeltaSeconds)
{
	FallTime += DeltaSeconds;
	RiseTime += DeltaSeconds;
	Unasked = Intent.Move.Size2D() > 0.1 ? 0.f : Unasked + DeltaSeconds;
	for (FVector& Nm : Working)
	{
		Nm = FVector::ZeroVector;
	}
	if (!WantsUp())
	{
		Rising = ERise::Lying;
	}
	else if (Rising == ERise::Lying)
	{
		// Wait until the fall is over.
		const bool bLanded = FallTime > LandWait && Body.Velocity.Size() < LandMps && Body.Mass.Z < 0.45;
		if (bLanded)
		{
			SetRise(ERise::Planting);
		}
	}
	if (Rising != ERise::Lying)
	{
		Rise(Body, DeltaSeconds);
		return;
	}
	// Fold up and tuck the chin. Go limp once down.
	const bool bDown = FallTime > LimpAfterSeconds;
	const double Legs = bDown ? 0.05 : 0.25;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		AimJoint(Thighs[Side], bDown ? -10 : -50, 0, Legs);
		AimJoint(Shanks[Side], bDown ? 15 : 60, 0, Legs);
		AimJoint(Feet[Side], 10, 0, Legs);
	}
	AimJoint(Abdomen, bFellForward ? 0 : 25, 0, Legs);
	AimJoint(Chest, bFellForward ? 0 : 15, 0, Legs);
	AimJoint(Head, bFellForward ? -25 : 35, 0, bDown ? 0.05 : 1.0);
}

void AAthlete::PoseFallenArm(int32 Side)
{
	if (Rising != ERise::Lying)
	{
		return; // busy getting up
	}
	// Reach for the ground, then go limp.
	const double Strength = FallTime > LimpAfterSeconds ? 0.05 : 1.0;
	AimJoint(UpperArms[Side], bFellForward ? -85 : 45, 30 * Outward[Side], Strength);
	AimJoint(Forearms[Side], -30, 0, Strength);
	AimJoint(Hands[Side], FQuat::Identity);
}

void AAthlete::TurnOver(const FSense& Body, float DeltaSeconds)
{
	const FTransform Hips = Parts[Pelvis]->GetComponentTransform();
	const FVector Along = FVector(Hips.GetUnitAxis(EAxis::Z).X, Hips.GetUnitAxis(EAxis::Z).Y, 0).GetSafeNormal();
	const double Higher = Parts[Pelvis]->GetRightVector().Z + Parts[Chest]->GetRightVector().Z;
	if (Rising == ERise::Planting && RiseTime <= DeltaSeconds && FMath::Abs(Higher) > 0.2)
	{
		RiseSide = Higher > 0 ? 1 : 0; // the side that is already higher goes over
	}
	const int32 Lead = RiseSide;
	const int32 Under = 1 - Lead;
	const double Over = Outward[Lead] * Parts[Pelvis]->GetRightVector().Z; // 0 on his back, 1 on his side
	const bool bPast = Parts[Pelvis]->GetForwardVector().Z < RollEnd;
	const double Knee = FMath::RadiansToDegrees((Parts[Thighs[Lead]]->GetComponentQuat().Inverse() * Parts[Shanks[Lead]]->GetComponentQuat()).GetTwistAngle(FVector::RightVector));
	if (Rising == ERise::Planting)
	{
		// First the leading foot has to stand on the grass, wide and close to the hip.
		if (Over > UnderAt || (Knee > PlantKnee && Body.Sole[Lead] - Body.Ground < 0.03) || RiseTime > PlantWait)
		{
			SetRise(ERise::Rolling);
		}
	}
	else if (RiseTime > RollPush || (RiseTime > RollGrace && !bPast && (Over < -0.2 || (Over < UnderAt && Body.Sole[Lead] - Body.Ground > 0.04))))
	{
		SetRise(ERise::Planting); // that was not enough, so once more
	}
	const bool bPlant = Rising == ERise::Planting;

	FVector JointNm[Count] = {};
	// A foot on the grass behind him pushes him over.
	const FVector Across = FVector::CrossProduct(FVector::UpVector, Along) * Outward[Lead];
	auto Lowest = [&](int32 Part)
	{
		const FTransform Box = Parts[Part]->GetComponentTransform();
		FVector Spot(0, 0, UE_BIG_NUMBER);
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector At = Box.TransformPositionNoScale(Segments()[Part].Size * 0.5 * FVector(Corner & 1 ? 1 : -1, Corner & 2 ? 1 : -1, Corner & 4 ? 1 : -1) * SimUnits::CmPerM) * SimUnits::MPerCm;
			Spot = At.Z < Spot.Z ? At : Spot;
		}
		return Spot;
	};
	auto PushOff = [&](int32 Side, double Newton, double AsideN, double HighM)
	{
		const FVector Sole = Lowest(Feet[Side]);
		if (Sole.Z - Body.Ground > 0.04 || ((Sole - Body.Mass) | Across) > -0.05)
		{
			return false;
		}
		// Less as the hips come up, or he hops instead of turning.
		const FVector ForceN = (FVector(0, 0, Newton) + Across * AsideN) * FMath::Clamp((HighM - (Body.Pelvis.Z - Body.Ground)) / 0.1, 0.0, 1.0);
		for (int32 Index = Feet[Side]; Index != Pelvis; Index = Segments()[Index].Parent)
		{
			const FVector Joint = Parts[Index]->GetComponentTransform().TransformPositionNoScale((Segments()[Index].Joint - Segments()[Index].Centre) * SimUnits::CmPerM) * SimUnits::MPerCm;
			JointNm[Index] = -FVector::CrossProduct(Sole - Joint, ForceN);
		}
		return true;
	};
	const bool bPush = !bPast && !bPlant && PushOff(Lead, RollUpN, RollAsideN, RollHighM);
	const bool bOnSide = !bPast && Over > UnderAt;
	const bool bUnder = bOnSide && PushOff(Under, UnderN, 0, UnderHighM);
	const bool bAfter = !bPast && !bPlant && !bPush;
	auto Pose = [&](ESegment Segment, double Bend, double Side, double Firmness) { Work(Segment, JointNm[Segment], FQuat(FVector::RightVector, Rad(Bend)) * FQuat(FVector::ForwardVector, Rad(Side)), Firmness, HoldDamping); };
	const double Firmly = bPush ? 0.0 : bAfter ? AfterFirm : 0.8;
	Pose(Thighs[Lead], bPast ? -50 : bAfter ? AfterThigh : PlantThigh, (bPast || bAfter ? 0 : RollWide) * Outward[Lead], Firmly);
	Pose(Shanks[Lead], bPast ? 70 : bAfter ? AfterShank : PlantShank, 0, Firmly);
	Pose(Feet[Lead], 0, 0, Firmly);
	Pose(Thighs[Under], bOnSide ? UnderThigh : 0, 0, bUnder ? UnderFirm : 0.4);
	Pose(Shanks[Under], bOnSide ? UnderShank : 15, 0, 0.4);
	Pose(Feet[Under], 10, 0, 0.3);
	const FQuat Twist(FVector::UpVector, Rad(-RollTwist * Outward[Lead]) * (bPast ? 0 : 1));
	Work(Abdomen, FVector::ZeroVector, Twist, TwistFirm, HoldDamping);
	Work(Chest, FVector::ZeroVector, Twist, TwistFirm, HoldDamping);
	AimJoint(Head, bPast ? -20 : 25, 0);
	// The leading arm swings across, and the other one gets out of the way.
	if (Lead != BallSide)
	{
		// Once on his side it folds in beside the chest, or it would prop him up there.
		const bool bFold = Over > FoldAt || bPast;
		AimJoint(UpperArms[Lead], bFold ? FoldBend : -80, (bFold ? FoldSide : bPlant ? 0 : RollArm) * Outward[Lead], bFold ? FoldFirm : 1);
		AimJoint(Forearms[Lead], bFold ? FoldElbow : -20, 0, bFold ? FoldFirm : 1);
		AimJoint(Hands[Lead], FQuat::Identity);
	}
	if (Under != BallSide)
	{
		AimJoint(UpperArms[Under], UnderArm, 10 * Outward[Under]);
		AimJoint(Forearms[Under], -90, 0);
		AimJoint(Hands[Under], FQuat::Identity);
	}
}

void AAthlete::Rise(const FSense& Body, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FQuat PelvisNow = Parts[Pelvis]->GetComponentQuat();
	const FVector Front = PelvisNow.GetAxisX();
	const FVector Top = PelvisNow.GetAxisZ();
	// 0 is upright, 90 degrees is lying flat. It does not mind a roll to the side.
	const double Tilt = FMath::Acos(FMath::Clamp(Top.Z, -1.0, 1.0)) * (Front.Z > 0.25 ? -1 : 1);
	const bool bFaceDown = Front.Z < 0.25 && Parts[Chest]->GetForwardVector().Z < 0.25;

	// Which part of it he is in follows from how he lies.
	const bool bStarting = Rising <= ERise::Rolling;
	if (bStarting && Front.Z < HipsDone && Parts[Chest]->GetForwardVector().Z < RollDone)
	{
		RiseHeight = Body.Pelvis.Z - Body.Ground;
		RiseTilt = Tilt;
		RiseSpine = 0;
		bHandDown[0] = bHandDown[1] = false;
		SetRise(ERise::Pushing);
	}
	else if (!bStarting && Rising == ERise::Pushing && !bFaceDown)
	{
		SetRise(ERise::Planting);
	}
	if (Rising <= ERise::Rolling)
	{
		TurnOver(Body, DeltaSeconds);
		return;
	}

	Heading = (FVector(Top.X, Top.Y, 0) * FMath::Max(0.0, -Front.Z) + FVector(Front.X, Front.Y, 0) * Top.Z).GetSafeNormal(UE_SMALL_NUMBER, Heading);
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FQuat Flat = FlatFoot();
	auto Leaning = [&Flat](double Radians) { return Flat * FQuat(FVector::RightVector, Radians); };
	auto JointAt = [&](int32 Index) { return Parts[Index]->GetComponentTransform().TransformPositionNoScale((Plan[Index].Joint - Plan[Index].Centre) * SimUnits::CmPerM) * SimUnits::MPerCm; };
	const FVector2D Mass(Body.Mass);
	const double Ground = GroundHeight(Body);
	const double Hips = Body.Pelvis.Z - Ground;

	// What the body should look like in this part of getting up.
	double WantH = PushM, WantTilt = Rad(PushTilt), WantSpine = 0;
	const FVector2D KneesMiddle = FVector2D(JointAt(ShankL) + JointAt(ShankR)) * 0.5;
	const FVector2D HandsMiddle = FVector2D(Parts[HandL]->GetComponentLocation() + Parts[HandR]->GetComponentLocation()) * 0.5 * SimUnits::MPerCm;
	FVector2D Goal = FMath::Lerp(KneesMiddle, HandsMiddle, 0.4);
	int32 Swing = INDEX_NONE;
	auto AheadOf = [&](int32 Side) { return (Body.Foot[Side] - Mass) | Forward; };
	const FVector2D FeetMiddle = (Body.Foot[0] + Body.Foot[1]) * 0.5;
	switch (Rising)
	{
	case ERise::Pushing:
		// Held with two hands he struggles on his hands and knees, but does not try to stand.
		if (!IsHeldFast() && Hips > PushM - 0.07 && RiseTime > 0.15f && Tilt < Rad(PushMaxTilt) && ((FVector2D(Body.Pelvis) - KneesMiddle) | Forward) < 0.2 && ((bHandDown[0] || BallSide == 0) && (bHandDown[1] || BallSide == 1) || RiseTime > PushWait))
		{
			// The foot that is further ahead comes under first.
			RiseSide = ((Body.Foot[1] - Body.Foot[0]) | Forward) > 0 ? 1 : 0;
			SwingStart = Body.Ankle[RiseSide];
			SetRise(ERise::Stepping);
		}
		break;
	case ERise::Stepping:
		if (RiseTime > SwingSeconds * 0.6 && Body.Sole[RiseSide] - Ground < 0.015)
		{
			const FVector2D Ahead(AheadOf(0), AheadOf(1));
			if (Ahead.GetMin() > StepMinM && Ahead.X + Ahead.Y > 2 * StandAtM)
			{
				SetRise(ERise::Standing);
				break;
			}
			RiseSide = Ahead.X < Ahead.Y ? 0 : 1; // the one behind
			SwingStart = Body.Ankle[RiseSide];
			SetRise(ERise::Stepping);
		}
		break;
	default:
		break;
	}
	if (Rising == ERise::Stepping)
	{
		WantH = StepM; WantTilt = Rad(StepTilt); WantSpine = Rad(StepSpine);
		Swing = RiseSide;
		Goal = Body.Foot[1 - RiseSide];
	}
	else if (Rising == ERise::Standing)
	{
		WantH = StandM; WantTilt = Rad(StandTilt); WantSpine = Rad(StandSpine);
		Goal = FeetMiddle;
	}
	if (Rising == ERise::Standing && !IsHeldFast() && Hips > UpM && Top.Z > UpStraight)
	{
		bUp = true;
		FallTime = 0.f;
		Rising = ERise::Lying;
		StopRun(Body);
		Steps = 0;
		// He comes up looking straight ahead. Where he looked before he fell may be behind him now.
		LastFacing = Heading.HeadingAngle();
		GazeAside = GazeLow = 0;
		return;
	}
	if (Rising == ERise::Pushing && RiseTime > PushAgain)
	{
		// Stuck. Place the hands again.
		bHandDown[0] = bHandDown[1] = false;
		RiseHeight = Hips;
		RiseTilt = Tilt;
		RiseTime = 0.f;
	}
	else if (RiseTime > StepWait && Rising > ERise::Pushing)
	{
		RiseHeight = Hips;
		RiseTilt = Tilt;
		SetRise(ERise::Pushing);
	}
	else if (Rising > ERise::Pushing && (Hips < FallenM || FMath::Abs(PelvisNow.GetAxisY().Z) > 0.7))
	{
		SetRise(ERise::Planting);
		return;
	}
	const double Rate = (Rising == ERise::Standing ? StandRate : RiseRate) * DeltaSeconds;
	RiseHeight = FMath::Clamp(Toward(RiseHeight, WantH, Rate), Hips - 0.12, Hips + 0.12);
	RiseTilt = FMath::Clamp(Toward(RiseTilt, WantTilt, Rad(TiltRateDeg) * DeltaSeconds), Tilt - TiltLead, Tilt + TiltLead);
	RiseSpine = Toward(RiseSpine, WantSpine, Rad(TiltRateDeg) * 0.5 * DeltaSeconds);

	// Everything that touches the grass and may press on it.
	struct FPlace { int32 Part; FVector Spot; };
	TArray<FPlace, TInlineAllocator<20>> Places;
	TArray<Support::FContact, TInlineAllocator<20>> Contacts;
	auto Press = [&](int32 Part, const FVector& Spot, double Grip, double MostN)
	{
		if (Spot.Z - Ground < TouchM)
		{
			Places.Add({Part, Spot});
			Contacts.Add({Spot - Body.Mass, Grip, MostN});
		}
	};
	auto Corners = [&](int32 Part, double Grip, double MostN)
	{
		const FTransform Box = Parts[Part]->GetComponentTransform();
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			Press(Part, Box.TransformPositionNoScale(Plan[Part].Size * 0.5 * FVector(Corner & 1 ? 1 : -1, Corner & 2 ? 1 : -1, Corner & 4 ? 1 : -1) * SimUnits::CmPerM) * SimUnits::MPerCm, Grip, MostN);
		}
	};
	// While he still lies half on his side, the higher side stays loose. Pushing there would turn him back.
	auto Raised = [&](int32 Part, int32 Side) { return Rising == ERise::Pushing && Outward[Side] * Parts[Part]->GetRightVector().Z > SettleAt; };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side != Swing && !Raised(Pelvis, Side))
		{
			Corners(Feet[Side], 0.7, 600);
			Press(Shanks[Side], JointAt(Shanks[Side]) - FVector(0, 0, 0.055), 0.5, 1000);
		}
		if (Side != BallSide && bHandDown[Side] && !Raised(Chest, Side))
		{
			Corners(Hands[Side], 0.5, 300);
			Press(Forearms[Side], JointAt(Hands[Side]) - FVector(0, 0, 0.04), 0.5, 400);
		}
	}

	// The push from the ground that would bring the body there.
	const FVector2D PushAlong = (((Goal - Mass) * PlacePull - FVector2D(Body.Velocity) * 2) * PlacePull * MassKg).GetClampedToMaxSize(350);
	// Still on his side: only turn, and do not lift yet.
	const bool bSettle = Raised(Chest, 0) || Raised(Chest, 1);
	const double Up = (bSettle ? SettleUp : 1) * MassKg * FMath::Clamp(SimUnits::GravityMps2 + Spring(RiseHeight - Hips, Parts[Pelvis]->GetPhysicsLinearVelocity().Z * SimUnits::MPerCm, HeightPull, LiftLoad, DeltaSeconds), 3.0, MostUpMps2);
	const FQuat PelvisAim = Leaning(RiseTilt);
	FQuat Off = PelvisAim * PelvisNow.Inverse();
	Off.EnforceShortestArcWith(FQuat::Identity);
	const FVector TurnOff = Off.ToRotationVector();
	const FVector Spin = Parts[Pelvis]->GetPhysicsAngularVelocityInRadians();
	const FVector Turn = (FVector::VectorPlaneProject(Spring(TurnOff, Spin, TurnPull, TiltLoad, DeltaSeconds), Top) + Top * (Spring(TurnOff, Spin, TurnPull, SpinLoad, DeltaSeconds) | Top)) * TrunkInertia;
	Support::Share(Contacts, FVector(PushAlong, Up), Turn);

	// What every joint has to hold for that, and for the weight that hangs from it.
	FVector JointNm[Count] = {};
	auto Load = [&](int32 Part, const FVector& Spot, const FVector& ForceN)
	{
		for (int32 Index = Part; Index != Pelvis; Index = Plan[Index].Parent)
		{
			JointNm[Index] -= FVector::CrossProduct(Spot - JointAt(Index), ForceN);
		}
	};
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		Load(Places[Index].Part, Places[Index].Spot, Contacts[Index].ForceN);
	}
	for (int32 Index = 1; Index < Count; ++Index)
	{
		Load(Index, Parts[Index]->GetCenterOfMass() * SimUnits::MPerCm, FVector(0, 0, -SimUnits::GravityMps2 * MassKg * Plan[Index].MassFraction));
	}

	// The limbs also pull towards the pose they would have with the body in place.
	const FVector PelvisSpot(FVector2D(Body.Pelvis) + (Goal - Mass).GetClampedToMaxSize(0.15), Ground + RiseHeight);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FVector HipOffset = Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre;
		if (Side == Swing)
		{
			const double Progress = FMath::Clamp((RiseTime + SwingDamping) / SwingSeconds, 0.0, 1.0);
			const FVector2D Land = Mass + Forward * LandAheadM + Right * (0.12 * Outward[Side]);
			const FVector2D Across = FMath::Lerp(FVector2D(SwingStart), Land, FMath::SmoothStep(0.0, 0.9, Progress));
			const double High = Progress < 0.95 ? FMath::Lerp(SwingStart.Z - Ground, 0.08, Progress) + LiftM * FMath::Sin(PI * Progress / 0.95) : 0.04;
			const FVector Hip = Body.Pelvis + PelvisNow.RotateVector(HipOffset);
			const ::Balance::FLegPose Leg = SolveLeg(Hip, FVector(Across, Ground + High));
			Work(Thighs[Side], JointNm[Thighs[Side]], PelvisNow.Inverse() * Leg.Thigh, 1.0, SwingDamping);
			Work(Shanks[Side], JointNm[Shanks[Side]], Leg.Thigh.Inverse() * Leg.Shank, 1.0, SwingDamping);
			Work(Feet[Side], JointNm[Feet[Side]], Leg.Shank.Inverse() * Flat, 1, SwingDamping);
			continue;
		}
		if (Rising == ERise::Pushing)
		{
			// Pull the knee under the hip, with the toes tucked in behind.
			const FQuat Thigh = Leaning(0);
			const FQuat Shank = Leaning(Rad(PushShank));
			Work(Thighs[Side], JointNm[Thighs[Side]], PelvisNow.Inverse() * Thigh, Raised(Pelvis, Side) ? LooseFirm : PushFirm, HoldDamping);
			Work(Shanks[Side], JointNm[Shanks[Side]], Thigh.Inverse() * Shank, Raised(Pelvis, Side) ? LooseFirm : PushFirm, HoldDamping);
			Work(Feet[Side], JointNm[Feet[Side]], FQuat(FVector::RightVector, Rad(-38)), 0.6, HoldDamping);
			continue;
		}
		// Keep the toes where they are, with the heel only as high as the leg needs.
		const FVector Hip = PelvisSpot + PelvisAim.RotateVector(HipOffset);
		const FTransform Foot = Parts[Feet[Side]]->GetComponentTransform();
		const FVector ToToe = FVector(Plan[Feet[Side]].Size.X, 0, -Plan[Feet[Side]].Size.Z) * 0.5;
		const FVector Toe(FVector2D(Foot.TransformPositionNoScale(ToToe * SimUnits::CmPerM) * SimUnits::MPerCm), Ground);
		const FVector ToAnkle = Plan[Feet[Side]].Joint - Plan[Feet[Side]].Centre - ToToe;
		::Balance::FLegPose Leg;
		FQuat FootAim;
		for (int32 Heel = 0; Heel <= 80; Heel += 8)
		{
			FootAim = Leaning(Rad(Heel));
			const FVector Ankle = Toe + FootAim.RotateVector(ToAnkle);
			Leg = SolveLeg(Hip, Ankle);
			const FVector Shin = Flat.UnrotateVector(Leg.Shank.GetAxisZ());
			if (Rad(Heel) - FMath::Atan2(Shin.X, Shin.Z) > Rad(-35) && FVector::Dist(Hip, Ankle) < 0.89)
			{
				break;
			}
		}
		Work(Thighs[Side], JointNm[Thighs[Side]], PelvisAim.Inverse() * Leg.Thigh, StanceFirm, HoldDamping);
		Work(Shanks[Side], JointNm[Shanks[Side]], Leg.Thigh.Inverse() * Leg.Shank, StanceFirm, HoldDamping);
		Work(Feet[Side], JointNm[Feet[Side]], Leg.Shank.Inverse() * FootAim, StanceFirm, HoldDamping);
	}
	const FQuat Bent(FVector::RightVector, RiseSpine * 0.5);
	Work(Abdomen, JointNm[Abdomen], Bent, 0.6, HoldDamping);
	Work(Chest, JointNm[Chest], Bent, 0.6, HoldDamping);
	Work(Head, JointNm[Head], FQuat(FVector::RightVector, Rad(-30)), 1, HoldDamping);

	// Arms: first bring the hands beside the chest, then push.
	const FQuat ChestAim = PelvisAim * Bent * Bent;
	const FVector ChestSpot = PelvisSpot + PelvisAim.RotateVector(Plan[Abdomen].Joint - Plan[Pelvis].Centre) + (PelvisAim * Bent).RotateVector(Plan[Chest].Joint - Plan[Abdomen].Joint);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side == BallSide)
		{
			continue;
		}
		const FVector Hand = Parts[Hands[Side]]->GetComponentLocation() * SimUnits::MPerCm;
		const FVector Elbow = FVector(Right * Outward[Side] * 0.6 - Forward, 0.4);
		const FVector ShoulderNow = Shoulder(Side);
		const FVector2D Spot = FVector2D(ShoulderNow) + Forward * HandAheadM + Right * ((HandOutM - 0.24) * Outward[Side]);
		const double Miss = (FVector2D(Hand) - Spot).Size();
		if (!bHandDown[Side])
		{
			bHandDown[Side] = Miss < (RiseTime > HandWait ? HandMissM : 0.1) && Hand.Z - Ground < 0.14;
			HandSpot[Side] = Spot;
		}
		else
		{
			// A hand that has slid away is of no use there.
			bHandDown[Side] = Rising != ERise::Pushing || Miss < HandLostM;
			HandSpot[Side] = FVector2D(Hand);
		}
		const bool bFree = Rising == ERise::Standing && Hips > ArmsFreeM;
		if (bFree)
		{
			Work(UpperArms[Side], JointNm[UpperArms[Side]], FQuat(FVector::RightVector, Rad(-20)) * FQuat(FVector::ForwardVector, Rad(25 * Outward[Side])), 0.6, HoldDamping);
			Work(Forearms[Side], JointNm[Forearms[Side]], FQuat(FVector::RightVector, Rad(-70)), 0.6, HoldDamping);
			Work(Hands[Side], JointNm[Hands[Side]], FQuat::Identity, 1, HoldDamping);
			continue;
		}
		const FVector ShoulderAim = ShoulderNow + (bHandDown[Side] ? (ChestSpot + ChestAim.RotateVector(Plan[UpperArms[Side]].Joint - Plan[Chest].Joint) - ShoulderNow).GetClampedToMaxSize(ArmStretchM) : FVector::ZeroVector);
		const FSegmentPlan& Upper = Plan[UpperArms[Side]];
		const FSegmentPlan& Lower = Plan[Forearms[Side]];
		const ArmReach::FArmPose Arm = ArmReach::SolveArm(ShoulderAim, FVector(HandSpot[Side], Ground + 0.07), Elbow, Upper.Joint.Z - Lower.Joint.Z, Lower.Joint.Z - Plan[Hands[Side]].Centre.Z);
		const FQuat ChestNow = Parts[Chest]->GetComponentQuat();
		Work(UpperArms[Side], JointNm[UpperArms[Side]], ChestNow.Inverse() * Arm.UpperArm, Raised(Chest, Side) ? LooseFirm : 1.0, HoldDamping);
		Work(Forearms[Side], JointNm[Forearms[Side]], Arm.UpperArm.Inverse() * Arm.Forearm, Raised(Chest, Side) ? LooseFirm : 1.0, HoldDamping);
		Work(Hands[Side], JointNm[Hands[Side]], FQuat::Identity, 1, HoldDamping);
	}
}
