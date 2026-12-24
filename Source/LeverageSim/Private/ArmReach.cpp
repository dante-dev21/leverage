#include "ArmReach.h"

ArmReach::FArmPose ArmReach::SolveArm(const FVector& Shoulder, const FVector& Hand, const FVector& ElbowSide, double UpperArmM, double ForearmM)
{
	const FVector Out = (Hand - Shoulder).GetSafeNormal(UE_SMALL_NUMBER, FVector::DownVector);
	const double Shortest = FMath::Abs(UpperArmM - ForearmM) + 0.2; // an elbow folds only so far
	const double Length = FMath::Clamp(FVector::Dist(Shoulder, Hand), Shortest, UpperArmM + ForearmM - 0.005);
	const FVector ToElbow = (ElbowSide - Out * FVector::DotProduct(ElbowSide, Out)).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);

	const double Cos = FMath::Clamp((UpperArmM * UpperArmM + Length * Length - ForearmM * ForearmM) / (2 * UpperArmM * Length), -1.0, 1.0);
	const FVector Elbow = Shoulder + Out * (UpperArmM * Cos) + ToElbow * (UpperArmM * FMath::Sqrt(1 - Cos * Cos));
	const FVector End = Shoulder + Out * Length;

	// Both bones share one sideways axis, so the elbow only has to bend like a hinge.
	const FVector Hinge = FVector::CrossProduct(Out, ToElbow);
	return {FRotationMatrix::MakeFromYZ(Hinge, Shoulder - Elbow).ToQuat(), FRotationMatrix::MakeFromYZ(Hinge, Elbow - End).ToQuat()};
}
