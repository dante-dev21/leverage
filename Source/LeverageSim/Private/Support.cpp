#include "Support.h"

namespace
{
	constexpr double TurnArmM = 0.4;  // a turn missed by this many newton metres is as bad as a push missed by one newton
	constexpr double Evenness = 0.03; // how much it prefers to spread the load
	constexpr int32 Rounds = 40;
}

void Support::Share(TArrayView<FContact> Contacts, const FVector& ForceN, const FVector& TorqueNm)
{
	constexpr double Turning = 1 / (TurnArmM * TurnArmM);
	FVector PushLeft = ForceN;
	FVector TurnLeft = TorqueNm;
	for (FContact& Contact : Contacts)
	{
		Contact.ForceN = FVector::ZeroVector;
	}
	// Each place in turn takes on what the others have left undone, within what it can do.
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		for (FContact& Contact : Contacts)
		{
			const FVector Before = Contact.ForceN;
			const double Size = 1 + Contact.Arm.SizeSquared() * Turning + Evenness;
			FVector Now = Before + (PushLeft + FVector::CrossProduct(TurnLeft, Contact.Arm) * Turning - Before * Evenness) / Size;
			Now.Z = FMath::Clamp(Now.Z, 0.0, Contact.MostN);
			const FVector Along = FVector(Now.X, Now.Y, 0).GetClampedToMaxSize(Contact.Grip * Now.Z);
			Contact.ForceN = FVector(Along.X, Along.Y, Now.Z);
			PushLeft -= Contact.ForceN - Before;
			TurnLeft -= FVector::CrossProduct(Contact.Arm, Contact.ForceN - Before);
		}
	}
}
