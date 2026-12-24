// How the athlete holds his head, trunk and free arms: where he looks, how his shoulders turn against his hips, how he waits.
// All of it is only a pose for the muscles to aim at.
#include "Athlete.h"
#include "AthleteParts.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// Eyes and neck
	constexpr double SeesM = 25;
	constexpr double SeesAside = 2;        // from the way he faces, rad. Behind that he looks where he goes
	constexpr double GazeRate = 9;         // to something new, rad/s
	constexpr double GazeMost = 1.2;       // from the way the chest faces, rad
	constexpr double GazeDown = 0.05;      // on the run, rad
	constexpr double GazeDownMost = 0.5;
	constexpr double GazeDownRate = 3;
	constexpr double StraightBack = 2.6;   // rad
	constexpr double NeckDamping = 0.06;   // seconds

	// Shoulders against hips
	constexpr double ShoulderTurn = 0.12;  // for every radian between the thighs, rad
	constexpr double HipTurn = 0.07;
	constexpr double WidestStride = 1;     // between the thighs, rad
	constexpr double LeadShare = 0.35;     // of the way to where he wants to go, that the shoulders turn ahead of the hips
	constexpr double LeadMost = 0.3;       // rad
	constexpr double LeadRate = 12;        // 1/s
	constexpr double TrunkDamping = 0.1;   // seconds
	constexpr double SteadyDeg = 8;        // between the chest and where it should lean. Beyond that he starts to stiffen up
	constexpr double StiffDeg = 23;
	constexpr double HeldShare = 0.3;      // of the usual movement, while he touches or holds someone
	constexpr double BallShare = 0.75;     // the arm with the ball does not swing
	constexpr double LowShare = 0.5;       // with the pads all the way down
	constexpr double EasyShare = 0.1;      // of the usual movement, when hardly trying
	constexpr double HitFirmness = 0.45;    // of the back of a runner in the moment someone hits him. It takes muscles a while to answer a blow
	constexpr double HitSeconds = 0.2;      // that this lasts
	constexpr double FirmUpSeconds = 0.2;   // and then until he holds himself as firmly as before
	constexpr double SmoothSeconds = 0.023; // with longer frames he answers late, so he moves less

	// Free arms on the run, degrees
	constexpr double ArmSwing = 32;        // for every radian between the thighs
	constexpr double ArmMiddle = 5;        // behind straight down
	constexpr double ArmForwardMost = 50;
	constexpr double ArmBackMost = -45;
	constexpr double ArmOut = 10;
	constexpr double ArmIn = 10;           // so that the hands come in front of the body
	constexpr double ElbowBend = -90;
	constexpr double ElbowSwing = 0.35;    // more bent in front, less behind
	constexpr double StartPower = 1.25;    // times harder when setting off
	constexpr double StartMps = 4;
	constexpr double ArmDamping = 0.06;    // seconds
	constexpr double ArmAhead = 0.1;       // that the arm needs to answer, seconds

	// Waiting for an opponent
	constexpr double ReadyFromM = 2;       // closer than that he gets ready for contact instead
	constexpr float ReadyRate = 2;         // 1/s
	constexpr double ReadyLow = 0.25;      // of the way down with the pads
	constexpr double ReadyTiltDeg = 4;     // of the hips
	constexpr double ShiftM = 0.03;        // of the weight, from foot to foot
	constexpr double ShiftRate = 1.7;      // rad/s
	constexpr double ShiftChange = 0.6;    // so that it comes and goes, rad/s

	FQuat TurnedBy(double Radians)
	{
		return FQuat(FVector::UpVector, Radians);
	}
}

const AAthlete* AAthlete::FindOpponent() const
{
	const AAthlete* Nearest = nullptr;
	double Best = SeesM * SimUnits::CmPerM;
	for (TActorIterator<AAthlete> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (*It != this && Distance < Best)
		{
			Best = Distance;
			Nearest = *It;
		}
	}
	return Nearest;
}

void AAthlete::LookAround(float DeltaSeconds, double BracedDeg)
{
	const double Facing = Heading.HeadingAngle();
	const double Turned = FMath::FindDeltaAngleRadians(LastFacing, Facing);
	LastFacing = Facing;

	// A runner looks where he wants to go. Someone who waits, or goes after the ball, keeps his eyes on the other one.
	const bool bMoving = Intent.Move.Size2D() > 0.1;
	double Aside = bMoving ? FMath::FindDeltaAngleRadians(Facing, Intent.Move.HeadingAngle()) : 0;
	double Down = GazeDown;
	const AAthlete* Other = FindOpponent();
	if (Other && (!bMoving || (Other->Ball && !Ball)))
	{
		const FVector To = Other->Parts[Chest]->GetComponentLocation() - Parts[Head]->GetComponentLocation();
		const double There = FMath::FindDeltaAngleRadians(Facing, To.HeadingAngle());
		if (FMath::Abs(There) < SeesAside)
		{
			Aside = There;
			Down = FMath::Min(GazeDownMost, FMath::Atan2(-To.Z, To.Size2D()));
		}
	}
	if (FMath::Abs(Aside) > StraightBack && Turned != 0)
	{
		Aside = FMath::Abs(Aside) * FMath::Sign(Turned); // over the shoulder that he turns to
	}
	const FQuat ChestNow = Parts[Chest]->GetComponentQuat();
	const double ChestAside = FMath::FindDeltaAngleRadians(Facing, ChestNow.GetAxisX().HeadingAngle());
	Aside = FMath::Clamp(Aside, ChestAside - GazeMost, ChestAside + GazeMost);
	GazeAside = FMath::FInterpConstantTo(FMath::UnwindRadians(GazeAside - Turned), Aside, DeltaSeconds, GazeRate);
	GazeLow = FMath::FInterpConstantTo(GazeLow, Down, DeltaSeconds, GazeDownRate);

	// Up close, or while he catches himself, he braces his neck.
	const bool bClose = Other && FVector::Dist2D(Other->CentreOfMass(), CentreOfMass()) < ReadyFromM * SimUnits::CmPerM;
	if (bAlert || bClose || InTouch > 0.f)
	{
		AimJoint(Head, BracedDeg, 0);
		return;
	}
	// The gaze stays level while the chest moves under it, so aim from where the chest will be once the neck has answered.
	const FQuat Gaze = TurnedBy(Facing + GazeAside) * FQuat(FVector::RightVector, GazeLow);
	const FQuat ChestThen = FQuat::MakeFromRotationVector(Parts[Chest]->GetPhysicsAngularVelocityInRadians() * (NeckDamping + 0.5 * DeltaSeconds)) * ChestNow;
	AimJoint(Head, ChestThen.Inverse() * Gaze, 1, NeckDamping);
}

void AAthlete::FeelStride(float DeltaSeconds)
{
	LeftAhead = FMath::DegreesToRadians(BendDeg(ThighR) - BendDeg(ThighL));
	LeftAheadRate = FVector::DotProduct(Parts[ThighR]->GetPhysicsAngularVelocityInRadians() - Parts[ThighL]->GetPhysicsAngularVelocityInRadians(), Parts[Pelvis]->GetRightVector());

	// Arms and shoulders work less when he jogs, and someone who is thrown off balance stiffens up.
	const double Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Parts[Chest]->GetUpVector(), FVector(RunLean, 1).GetSafeNormal()), -1.0, 1.0)));
	Vigour = FMath::Lerp(EasyShare, 1.0, FMath::Min(1.0, Intent.Move.Size2D())) * (1 - FMath::SmoothStep(SteadyDeg, StiffDeg, Off)) * FMath::Min(1.0, SmoothSeconds / DeltaSeconds);
	TwistShare = Vigour * (InTouch > 0.f || WrapTarget.IsValid() ? HeldShare : 1) * (Ball ? BallShare : 1) * FMath::Lerp(1.0, LowShare, FMath::Clamp(static_cast<double>(Intent.PadLevel), 0.0, 1.0));

	// The hips go forward a little with each leg and the shoulders go the other way. Into a turn the shoulders go first.
	const double Wish = Intent.Move.Size2D() > 0.1 ? FMath::FindDeltaAngleRadians(Heading.HeadingAngle(), Intent.Move.HeadingAngle()) : 0;
	ShoulderLead = FMath::FInterpTo(ShoulderLead, FMath::Clamp(Wish * LeadShare, -LeadMost, LeadMost), static_cast<double>(DeltaSeconds), LeadRate);
	const double Ahead = FMath::Clamp(LeftAhead, -WidestStride, WidestStride) * TwistShare;
	TrunkTurn[0] = Ahead * HipTurn;
	TrunkTurn[2] = -Ahead * ShoulderTurn + ShoulderLead + ArmTurn;
	TrunkTurn[1] = FMath::Lerp(TrunkTurn[0], TrunkTurn[2], AbdomenShare);
}

void AAthlete::PoseTrunk()
{
	// Damping makes the trunk lag behind the legs, so aim that much ahead of time.
	const double Rate = FMath::Abs(LeftAhead) < WidestStride ? -LeftAheadRate * TwistShare * (ShoulderTurn + HipTurn) : 0;
	const double Turn = TrunkTurn[2] - TrunkTurn[0] + Rate * TrunkDamping;
	// A tackler has braced himself for the hit, and so has a carrier with his arm out. Anyone else who is touched, hard or not, bends before his back answers.
	const bool bHit = InTouch > 0.f && !WrapTarget.IsValid() && !bArmOut;
	const double Firmness = bHit ? FMath::Lerp(HitFirmness, 1.0, FMath::Clamp((TouchTime - HitSeconds) / FirmUpSeconds, 0.0, 1.0)) : 1;
	AimJoint(Abdomen, TurnedBy(Turn * AbdomenShare), Firmness, TrunkDamping);
	AimJoint(Chest, TurnedBy(Turn * (1 - AbdomenShare)), Firmness, TrunkDamping);
}

void AAthlete::SwingArm(int32 Side)
{
	// Each arm goes forward with the leg on the other side, which keeps the body from twisting. It swings hardest when he sets off.
	const double Speed = CentreOfMassVelocity().Size2D() * SimUnits::MPerCm;
	const double Power = Vigour * FMath::Lerp(StartPower, 1.0, FMath::Min(1.0, Speed / StartMps));
	const double Forward = FMath::Clamp((LeftAhead + LeftAheadRate * ArmAhead) * Outward[Side] * ArmSwing * Power, ArmBackMost, ArmForwardMost);
	const FVector Rest(FMath::DegreesToRadians(ArmOut * Outward[Side]), 0, FMath::DegreesToRadians(-ArmIn * Outward[Side]));
	AimJoint(UpperArms[Side], FQuat(FVector::RightVector, FMath::DegreesToRadians(ArmMiddle - Forward)) * FQuat::MakeFromRotationVector(Rest), 1, ArmDamping);
	AimJoint(Forearms[Side], FQuat(FVector::RightVector, FMath::DegreesToRadians(ElbowBend - ElbowSwing * Forward)), 1, ArmDamping);
	AimJoint(Hands[Side], FQuat::Identity);
}

AAthlete::FReadyStance AAthlete::GetReady(float DeltaSeconds)
{
	const AAthlete* Other = FindOpponent();
	const bool bWaits = Other && Other->bUp && FVector::Dist2D(Other->CentreOfMass(), CentreOfMass()) > ReadyFromM * SimUnits::CmPerM;
	// Nobody changes his stance while he is busy keeping his balance.
	if (!bAlert)
	{
		Readiness = FMath::FInterpConstantTo(Readiness, bWaits ? 1.f : 0.f, DeltaSeconds, ReadyRate);
	}
	WaitTime = bWaits && !bAlert ? WaitTime + DeltaSeconds : 0.f;
	const double Shift = FMath::SmoothStep(0.0, 1.0, static_cast<double>(WaitTime)) * FMath::Sin(ShiftRate * WaitTime) * FMath::Cos(ShiftChange * WaitTime);
	return {ReadyLow * Readiness, FMath::DegreesToRadians(ReadyTiltDeg) * Readiness, ShiftM * Readiness * Shift};
}
