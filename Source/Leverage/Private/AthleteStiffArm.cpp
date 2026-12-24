// How a ball carrier keeps a tackler away with his free arm. The arm only aims and pushes with its own muscles.
// Whether the tackler stays away, slides off or runs through it is up to the contact between the two bodies.
#include "Athlete.h"
#include "ArmReach.h"
#include "AthleteParts.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// Whom he keeps away.
	constexpr double NearM = 1.6;            // from his shoulder to their chest
	constexpr double NoticeSeconds = 0.3;    // how far ahead he gets ready for someone coming closer
	constexpr double FreeSideDeg = 120;      // how far round from straight ahead the arm goes on its own side
	constexpr double BallSideDeg = 60;       // and across the body

	// How he does it.
	const FVector OnChest(0.12, 0, 0);       // where the hand goes, from the middle of their chest, m
	constexpr double AimAheadSeconds = 0.06; // about how far the arm lags behind
	constexpr double DrawnBackM = 0.35;      // from shoulder to hand before the thrust
	constexpr double ThrustSeconds = 0.1;    // before he comes within reach
	constexpr double LetGoM = 0.25;          // out of reach again before the arm is drawn back
	constexpr double Tension = 6;            // of a locked arm: stiffer than a loose one, but no stronger
	constexpr double ArmDamping = 0.05;      // seconds of stiffness
	constexpr double WristDeg = 60;          // bent back, so that the palm meets him

	// The free shoulder goes ahead of the rest of the body: that is a longer arm, and less to get hold of. On the run it would cost him his balance.
	constexpr double WaistTurnDeg = 15;
	constexpr double ChestTurnDeg = 25;
	constexpr double SquareMps = 2;          // from this speed on he keeps his shoulders square
}

AAthlete* AAthlete::FindToFend(int32 Side) const
{
	const FVector From = Shoulder(Side) * SimUnits::CmPerM;
	const FVector Moving = CentreOfMassVelocity();
	AAthlete* Nearest = nullptr;
	double Best = NearM * SimUnits::CmPerM;
	for (TActorIterator<AAthlete> It(GetWorld()); It; ++It)
	{
		if (*It == this)
		{
			continue;
		}
		const FVector To = It->Parts[Chest]->GetComponentLocation() - From;
		const FVector Way = To.GetSafeNormal2D();
		const double Closing = FMath::Max(0.0, FVector::DotProduct(Moving - It->CentreOfMassVelocity(), Way));
		const double Distance = To.Size() - Closing * NoticeSeconds;
		const double Round = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(Heading, Way).Z, FVector::DotProduct(Heading, Way))) * Outward[Side];
		if (Distance < Best && Round < FreeSideDeg && Round > -BallSideDeg)
		{
			Best = Distance;
			Nearest = *It;
		}
	}
	return Nearest;
}

void AAthlete::StiffArm(int32 Side, const AAthlete& Other)
{
	const FSegmentPlan& Upper = Segments()[UpperArms[Side]];
	const FSegmentPlan& Lower = Segments()[Forearms[Side]];
	const double Length = Upper.Joint.Z - Segments()[Hands[Side]].Centre.Z;
	const FVector From = Shoulder(Side);
	const FVector Coming = (Other.CentreOfMassVelocity() - CentreOfMassVelocity()) * SimUnits::MPerCm;
	const FVector To = Other.Parts[Chest]->GetComponentTransform().TransformPositionNoScale(OnChest * SimUnits::CmPerM) * SimUnits::MPerCm + Coming * AimAheadSeconds - From;
	const FVector Way = To.GetSafeNormal();

	// Drawn back until he comes within reach, so that the arm still has some way to push when it meets him. Then straight at him with the
	// elbow locked, so that his weight runs down the bones. The elbow points out and the palm forward.
	bArmOut = bArmOut ? To.Size() < Length + LetGoM : To.Size() + FVector::DotProduct(Coming, Way) * ThrustSeconds < Length;
	const FVector ElbowSide = Parts[Chest]->GetRightVector() * Outward[Side] - FVector(0, 0, 0.3);
	const ArmReach::FArmPose Arm = ArmReach::SolveArm(From, From + Way * (bArmOut ? 2 * Length : DrawnBackM), ElbowSide, Upper.Joint.Z - Lower.Joint.Z, Lower.Joint.Z - Segments()[Hands[Side]].Centre.Z);
	AimJoint(UpperArms[Side], Parts[Chest]->GetComponentQuat().Inverse() * Arm.UpperArm, 1, ArmDamping, Tension);
	AimJoint(Forearms[Side], Arm.UpperArm.Inverse() * Arm.Forearm, 1, ArmDamping, Tension);
	AimJoint(Hands[Side], FQuat(FVector::ForwardVector, FMath::DegreesToRadians(WristDeg * Outward[Side])), 1, ArmDamping, Tension);

	const double Turn = 1 - FMath::Clamp(CentreOfMassVelocity().Size2D() * SimUnits::MPerCm / SquareMps, 0.0, 1.0);
	if (Turn > 0)
	{
		const FVector Hips = Parts[Pelvis]->GetComponentQuat().UnrotateVector(To);
		const double Short = 90 - FMath::RadiansToDegrees(FMath::Atan2(Hips.Y * Outward[Side], Hips.X)); // of having him straight out from the shoulder
		const double Share = -Outward[Side] * Turn * FMath::Clamp(Short / (WaistTurnDeg + ChestTurnDeg), -1.0, 1.0);
		AimJoint(Abdomen, FQuat(FVector::UpVector, FMath::DegreesToRadians(WaistTurnDeg * Share)));
		AimJoint(Chest, FQuat(FVector::UpVector, FMath::DegreesToRadians(ChestTurnDeg * Share)));
	}
}
