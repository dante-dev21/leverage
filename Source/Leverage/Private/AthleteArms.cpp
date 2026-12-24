// What the athlete does with its arms and hands: balance, carry the ball, reach and wrap. How hands hold on is in AthleteGrip.cpp.
// Arms only ever pull with their own muscles. The ball sits in a link that breaks when pulled harder than the arm can hold.
#include "Athlete.h"
#include "AthletePads.h"
#include "ArmReach.h"
#include "AthleteParts.h"
#include "BrokenLink.h"
#include "Football.h"
#include "SimUnits.h"
#include "Algo/AllOf.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// Live tuning from the console while the game runs.
	TAutoConsoleVariable<float> CVarMeet(TEXT("lev.Meet"), 0.5f, TEXT("How firmly free hands meet someone who comes close, 0 to 1."));

	// How the arm carries the ball: elbow in at the side, forearm under and outside the ball, hand over its front.
	// Worked out so that the ball touches the ribs, the forearm and the hand without overlapping them.
	constexpr double CradleBend = 11;      // of the upper arm, degrees
	constexpr double CradleSide = 9;
	constexpr double CradleTurn = 35;
	constexpr double CradleElbow = -127;
	constexpr double CradleForearmTurn = -14;
	constexpr double CradleHand = -57;
	const FVector BallOnRightForearm(0.095, -0.065, -0.06); // m

	constexpr double BallStiffness = 8000;  // N/m. Stiffer, and the ball alone landing on a rigid floor would tear itself loose
	constexpr double BallDamping = 20;

	constexpr double ReachDamping = 0.05;   // of an arm that reaches or pulls, seconds: quicker than one that holds a pose
	constexpr double WideM = 0.36;          // how far out a hand swings to get around someone
	constexpr double NoticeSeconds = 0.3;   // how far ahead the arms get ready for someone coming closer
	constexpr double MeetReach = 1.0;      // m
	constexpr double BeginAhead = 0.6;      // cosine from straight ahead, within which he begins to reach for someone
	constexpr double StillBeside = -0.2;    // and within which he goes on, once he has begun
	constexpr double TackleTurnDeg = 40;    // of the shoulders against the hips, as far as the back can turn
	constexpr double PassesFrom = 0.85;     // cosine between where he faces and how the other one comes past him, from which he turns to him
	constexpr double PassesFully = 0.97;    // and from which he turns as far as he can
	constexpr double MeetSpeed = 60;       // cm/s
	constexpr float MeetSeconds = 0.5f;    // how long the hands stay up
	constexpr double CoverAt = 0.5;        // pad level from which a carrier puts both hands on the ball
	constexpr double CoverReach = 0.2;     // from the middle of a hand to the middle of the ball it holds, m

	/** Makes a link pull its two parts together, and break when pulled harder than its limit. */
	void MakeHold(UPhysicsConstraintComponent& Link, double Stiffness, double Damping, double LimitN)
	{
		Link.SetLinearPositionDrive(true, true, true);
		Link.SetLinearVelocityDrive(true, true, true);
		Link.SetLinearDriveAccelerationMode(false);
		Link.SetLinearDriveParams(Stiffness, Damping, 0); // N/m and N*s/m are the same numbers in Unreal's units
		Link.SetLinearBreakable(true, LimitN * SimUnits::UEForcePerN);
	}
}

void AAthlete::EndPlay(const EEndPlayReason::Type Reason)
{
	DropBall();
	ReleaseGrip(0);
	ReleaseGrip(1);
	Pads::TakeOff(Padding);
	Super::EndPlay(Reason);
}

bool AAthlete::TakeBall(AFootball* InBall)
{
	if (Ball || !InBall || InBall->IsHeld() || !bUp)
	{
		return false;
	}
	const FTransform Trunk = Parts[Chest]->GetComponentTransform();
	BallSide = FVector::DotProduct(InBall->GetActorLocation() - Trunk.GetLocation(), Trunk.GetUnitAxis(EAxis::Y)) < 0 ? 0 : 1;
	if (Grips[BallSide] && !Grips[1 - BallSide])
	{
		BallSide = 1 - BallSide;
	}
	ReleaseGrip(BallSide);

	UPrimitiveComponent* Forearm = Parts[Forearms[BallSide]];
	const FTransform Arm = Forearm->GetComponentTransform();
	const FVector Spot = Arm.TransformPositionNoScale(BallOnRightForearm * FVector(1, Outward[BallSide], 1) * SimUnits::CmPerM);
	const FQuat Along = Arm.GetRotation() * FQuat::FindBetweenNormals(FVector::ForwardVector, FVector::DownVector);
	InBall->SetActorLocationAndRotation(Spot, Along, false, nullptr, ETeleportType::TeleportPhysics);
	InBall->GetBody()->SetPhysicsLinearVelocity(Forearm->GetPhysicsLinearVelocityAtPoint(Spot));
	InBall->GetBody()->SetPhysicsAngularVelocityInRadians(Forearm->GetPhysicsAngularVelocityInRadians());
	InBall->SetHeld(true);
	InBall->SetOwner(this);
	Ball = InBall;

	// The forearm holds the ball. The other links hold nothing: they only let the ball pass through the body on its way to the ribs.
	UPhysicsConstraintComponent* Hold = MakeLink(this, Forearm, Spot);
	Hold->SetAngularTwistLimit(ACM_Locked, 0);
	Hold->SetAngularSwing1Limit(ACM_Locked, 0);
	Hold->SetAngularSwing2Limit(ACM_Locked, 0);
	MakeHold(*Hold, BallStiffness, BallDamping, Profile.BallGripN);
	Hold->SetConstrainedComponents(InBall->GetBody(), NAME_None, Forearm, NAME_None);
	BallLinks.Add(Hold);
	for (const ESegment Part : {Hands[BallSide], UpperArms[BallSide], Chest, Abdomen, Pelvis, Thighs[BallSide]})
	{
		UPhysicsConstraintComponent* Pass = MakeLink(this, Parts[Part], Spot);
		Pass->SetDisableCollision(true);
		Pass->SetConstrainedComponents(InBall->GetBody(), NAME_None, Parts[Part], NAME_None);
		BallLinks.Add(Pass);
	}
	return true;
}

void AAthlete::DropBall()
{
	// Removing the links also lets the ball bump into this body again.
	for (UPhysicsConstraintComponent* Link : BallLinks)
	{
		if (Link)
		{
			Link->DestroyComponent();
		}
	}
	BallLinks.Empty();
	if (Ball)
	{
		Ball->SetHeld(false);
		Ball->SetOwner(nullptr);
	}
	Ball = nullptr;
	BallSide = INDEX_NONE;
}

void AAthlete::UpdateBall()
{
	if (BallSide != INDEX_NONE && (!IsValid(Ball) || HasBroken(*BallLinks[0])))
	{
		DropBall(); // fumble
	}
	if (!Ball)
	{
		return;
	}
	// Once the ball has come clear of a part it touches it for real. So when the carrier lands on the ball, his ribs and arm take the load, not his grip.
	const TInlineComponentArray<USphereComponent*> Spheres(Ball);
	for (int32 Index = BallLinks.Num() - 1; Index > 0; --Index)
	{
		const UPrimitiveComponent* Part = CastChecked<UPrimitiveComponent>(BallLinks[Index]->GetAttachParent());
		const bool bClear = Algo::AllOf(Spheres, [Part](const USphereComponent* Sphere)
		{
			FVector Nearest;
			return Part->GetClosestPointOnCollision(Sphere->GetComponentLocation(), Nearest) > Sphere->GetScaledSphereRadius();
		});
		if (bClear)
		{
			BallLinks[Index]->DestroyComponent();
			BallLinks.RemoveAt(Index);
		}
	}
}

AAthlete* AAthlete::FindInFront(double ReachM) const
{
	const FVector Mine = CentreOfMass();
	const FVector Moving = CentreOfMassVelocity();
	AAthlete* Nearest = nullptr;
	double Best = ReachM * SimUnits::CmPerM;
	for (TActorIterator<AAthlete> It(GetWorld()); It; ++It)
	{
		// A tackler who loses his footing goes on reaching for the one he was reaching for, whichever way he lands, but for nobody else.
		if (*It == this || (!bUp && *It != WrapTarget))
		{
			continue;
		}
		const FVector To = (It->CentreOfMass() - Mine) * FVector(1, 1, 0);
		const FVector Way = To.GetSafeNormal();
		const double Closing = FMath::Max(0.0, FVector::DotProduct(Moving - It->CentreOfMassVelocity(), Way));
		const double Distance = To.Size() - Closing * NoticeSeconds;
		if (Distance < Best && (!bUp || FVector::DotProduct(Way, Heading) > (*It == WrapTarget ? StillBeside : BeginAhead)))
		{
			Best = Distance;
			Nearest = *It;
		}
	}
	return Nearest;
}

AAthlete::FOpponent AAthlete::Face(const AAthlete& Other, const FVector& Where) const
{
	const FTransform Trunk = Parts[Chest]->GetComponentTransform();
	FOpponent Seen;
	Seen.Up = Other.Parts[Pelvis]->GetUpVector();
	Seen.Forward = FVector::VectorPlaneProject(Where - Trunk.GetLocation(), Seen.Up).GetSafeNormal(UE_SMALL_NUMBER, Trunk.GetUnitAxis(EAxis::X));
	Seen.Right = FVector::CrossProduct(Seen.Up, Seen.Forward);
	if (FVector::DotProduct(Seen.Right, Trunk.GetUnitAxis(EAxis::Y)) < 0)
	{
		Seen.Right = -Seen.Right;
	}
	return Seen;
}

FVector AAthlete::Shoulder(int32 Side) const
{
	return Parts[Chest]->GetComponentTransform().TransformPositionNoScale((Segments()[UpperArms[Side]].Joint - Segments()[Chest].Centre) * SimUnits::CmPerM) * SimUnits::MPerCm;
}

void AAthlete::AimArm(int32 Side, const FVector& Hand, const FVector& ElbowSide, double HandBendDeg, double Strength, double Damping)
{
	const FSegmentPlan& Upper = Segments()[UpperArms[Side]];
	const FSegmentPlan& Lower = Segments()[Forearms[Side]];
	const ArmReach::FArmPose Arm = ArmReach::SolveArm(Shoulder(Side), Hand, ElbowSide, Upper.Joint.Z - Lower.Joint.Z, Lower.Joint.Z - Segments()[Hands[Side]].Centre.Z);
	AimJoint(UpperArms[Side], Parts[Chest]->GetComponentQuat().Inverse() * Arm.UpperArm, Strength, Damping);
	// Turn the palm the way the elbow bends, so the hand closes around what the arm goes around.
	AimJoint(Forearms[Side], Arm.UpperArm.Inverse() * Arm.Forearm * FQuat(FVector::UpVector, FMath::DegreesToRadians(Lower.TurnDeg * Outward[Side])), Strength, Damping);
	AimJoint(Hands[Side], 0, HandBendDeg * -Outward[Side], Strength);
}

double AAthlete::TurnToTackle() const
{
	// Two who run past each other are side by side within a tenth of a second. Arms alone cannot reach there, so the shoulders turn with him.
	// Someone who runs across in front of him, or away from him, has to be caught with the legs, and turned shoulders cost them their stride.
	const FVector To = WrapTarget->Parts[Abdomen]->GetComponentLocation() - Parts[Pelvis]->GetComponentLocation();
	const double Passing = FVector::DotProduct((CentreOfMassVelocity() - WrapTarget->CentreOfMassVelocity()).GetSafeNormal2D(), Heading);
	const double Most = FMath::DegreesToRadians(TackleTurnDeg) * FMath::GetMappedRangeValueClamped(FVector2D(PassesFrom, PassesFully), FVector2D(0, 1), Passing);
	return FMath::Clamp(FMath::FindDeltaAngleRadians(Heading.HeadingAngle(), To.HeadingAngle()), -Most, Most);
}

void AAthlete::ReachAround(int32 Side)
{
	const AAthlete& Other = *WrapTarget;
	// A low tackler goes for the hips and thighs, a tall one for the waist.
	const FVector Waist = Other.Parts[Abdomen]->GetComponentLocation();
	const FVector Legs = (Other.Parts[ThighL]->GetComponentLocation() + Other.Parts[ThighR]->GetComponentLocation()) * 0.5;
	const FVector Where = FMath::Lerp(Waist, Legs, FMath::Clamp(static_cast<double>(Intent.PadLevel), 0.0, 1.0)) * SimUnits::MPerCm;
	const FOpponent Seen = Face(Other, Where * SimUnits::CmPerM);

	// Go wide until the hand is beside them, then swing in behind. An arm too short for that, with no more speed to carry it there, closes on what is in front of it.
	const FVector Wide = Seen.Right * Outward[Side] * WideM;
	const double ArmLength = Segments()[UpperArms[Side]].Joint.Z - Segments()[Hands[Side]].Centre.Z;
	const FVector From = Shoulder(Side) - Where;
	const double Speed = FVector::DotProduct(CentreOfMassVelocity() - Other.CentreOfMassVelocity(), Seen.Forward) * SimUnits::MPerCm;
	const double Farthest = FVector::DotProduct(From, Seen.Forward) + FMath::Sqrt(FMath::Max(0.0, FMath::Square(ArmLength) - FVector::VectorPlaneProject(Wide - From, Seen.Forward).SizeSquared()));
	const double Turn = FMath::Clamp(Farthest + FMath::Max(0.0, Speed) * NoticeSeconds - 0.05, -0.3, -0.05);
	const FVector Hand = Parts[Hands[Side]]->GetComponentLocation() * SimUnits::MPerCm;
	const double Closing = FMath::SmoothStep(Turn - 0.2, Turn, FVector::DotProduct(Hand - Where, Seen.Forward));
	const FVector Goal = Where + Wide * (1 - Closing) + Seen.Forward * FMath::Lerp(0.05, 0.18, Closing);
	AimArm(Side, Goal, Seen.Right * Outward[Side] - Seen.Up * 0.4, 20 * Closing, 1, ReachDamping);
}

void AAthlete::PullIn(int32 Side)
{
	// Hug: bring the hand, and whatever it holds, to the own chest at the height it was caught.
	const FTransform Trunk = Parts[Chest]->GetComponentTransform();
	const FVector Hand = Trunk.InverseTransformPositionNoScale(Parts[Hands[Side]]->GetComponentLocation()) * SimUnits::MPerCm;
	const FVector Goal(0.22, 0.08 * Outward[Side], FMath::Clamp(Hand.Z, -0.5, 0.1));
	const FVector World = Trunk.TransformPositionNoScale(Goal * SimUnits::CmPerM) * SimUnits::MPerCm;
	AimArm(Side, World, Trunk.TransformVectorNoScale(FVector(-0.2, Outward[Side], -0.4)), 20, 1, ReachDamping);
}

void AAthlete::MeetContact(int32 Side, const AAthlete& Other)
{
	const FVector Where = Other.Parts[Chest]->GetComponentLocation();
	const FOpponent Seen = Face(Other, Where);
	const FVector Goal = Where * SimUnits::MPerCm - Seen.Forward * 0.2 + Seen.Right * Outward[Side] * 0.14;
	AimArm(Side, Goal, Seen.Right * Outward[Side] - Seen.Up, 0, CVarMeet.GetValueOnGameThread(), 0.1);
}

void AAthlete::CradleBall(double Strength)
{
	const double Out = Outward[BallSide];
	const FVector Rest(FMath::DegreesToRadians(CradleSide * Out), 0, FMath::DegreesToRadians(CradleTurn * Out));
	AimJoint(UpperArms[BallSide], FQuat(FVector::RightVector, FMath::DegreesToRadians(CradleBend)) * FQuat::MakeFromRotationVector(Rest), Strength);
	AimJoint(Forearms[BallSide], FQuat(FVector::RightVector, FMath::DegreesToRadians(CradleElbow)) * FQuat(FVector::UpVector, FMath::DegreesToRadians(CradleForearmTurn * Out)), Strength);
	AimJoint(Hands[BallSide], CradleHand, 0, Strength);
}

void AAthlete::CoverBall(int32 Side)
{
	const FTransform Trunk = Parts[Chest]->GetComponentTransform();
	const FVector Middle = Ball->GetBody()->GetComponentLocation();
	const FVector Goal = Middle * SimUnits::MPerCm + Trunk.TransformVectorNoScale(FVector(0.12, 0.03 * Outward[Side], 0.02));
	AimArm(Side, Goal, Trunk.TransformVectorNoScale(FVector(0, Outward[Side], -0.8)), 25, 1, ReachDamping);
}

void AAthlete::PoseArms(float DeltaSeconds)
{
	UpdateBall();
	UpdateGrips(DeltaSeconds);

	const bool bRising = Rising != ERise::Lying; // then getting up uses the arms
	const bool bLimp = !bUp && !bRising && FallTime > LimpAfterSeconds;
	// Hands come up for someone coming closer. A ball carrier keeps anyone near at arm's length.
	const AAthlete* Meeting = bUp && !WrapTarget.IsValid() ? FindInFront(MeetReach) : nullptr;
	if (Meeting && FVector::DotProduct(CentreOfMassVelocity() - Meeting->CentreOfMassVelocity(), Heading) > MeetSpeed)
	{
		MeetTime = MeetSeconds;
	}
	MeetTime = Meeting ? MeetTime - DeltaSeconds : 0.f;
	if (MeetTime <= 0.f && !Ball)
	{
		Meeting = nullptr;
	}
	// Arms go out to the sides, and swing against the way the body is tipping.
	ArmsOut = FMath::FInterpTo(ArmsOut, bAlert ? 1.f : 0.f, DeltaSeconds, bAlert ? 10.f : 2.f);
	const double SwingBack = 25 * FMath::Clamp(Balance.X / 0.15, -1.0, 1.0);
	const bool bStiff = Ball && bUp && Intent.bStiffArm && !Grips[1 - BallSide];
	const AAthlete* Fending = bStiff ? FindToFend(1 - BallSide) : nullptr;
	bArmOut &= Fending != nullptr;
	ArmTurn = WrapTarget.IsValid() && bUp && bRunning ? TurnToTackle() : 0;
	const bool bCover = Ball && !bLimp && !bRising && Intent.PadLevel >= CoverAt && !Grips[1 - BallSide] && !bStiff;
	if (Ball)
	{
		const double Reach = FVector::Dist(Parts[Hands[1 - BallSide]]->GetComponentLocation(), Ball->GetBody()->GetComponentLocation()) * SimUnits::MPerCm;
		const double HandsOnBall = bCover && Reach < CoverReach ? 2 : 1;
		BallLinks[0]->SetLinearBreakable(true, HandsOnBall * Profile.BallGripN * SimUnits::UEForcePerN);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side == BallSide)
		{
			CradleBall(bLimp ? 0.4 : 1.0);
		}
		else if (Fending)
		{
			StiffArm(Side, *Fending);
		}
		else if (bStiff)
		{
			HoldArmReady(Side);
		}
		else if (bCover)
		{
			CoverBall(Side);
		}
		else if (Grips[Side])
		{
			PullIn(Side);
		}
		else if (WrapTarget.IsValid() && !bLimp)
		{
			ReachAround(Side);
		}
		else if (!bUp)
		{
			PoseFallenArm(Side);
		}
		else if (bBlocking)
		{
			BlockArm(Side, DeltaSeconds);
		}
		else if (Meeting)
		{
			MeetContact(Side, *Meeting);
		}
		else if (bRunning)
		{
			SwingArm(Side);
		}
		else
		{
			const double InFront = Ball ? 0 : Readiness * (1 - ArmsOut); // of someone who waits for an opponent
			AimJoint(UpperArms[Side], SwingBack * ArmsOut - 28 * InFront, (35 * ArmsOut + 8 * InFront) * Outward[Side]);
			AimJoint(Forearms[Side], -20 - 40 * ArmsOut - 55 * InFront, 0);
			AimJoint(Hands[Side], FQuat::Identity);
		}
	}
}
