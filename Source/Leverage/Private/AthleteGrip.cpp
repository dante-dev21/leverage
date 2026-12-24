// How hands take hold of someone, how much they can hold, and how they slip.
// A closed hand is a short spring between the hand and a spot on the other body. Along the skin it holds like friction: pulled harder than
// it can hold, the spot drags along, over one part and on to the next, and goes on resisting. Pulled straight off the skin, the hand comes loose.
#include "Athlete.h"
#include "AthleteParts.h"
#include "BodySurface.h"
#include "BrokenLink.h"
#include "SimUnits.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/PhysicsSettings.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	TAutoConsoleVariable<float> CVarWrapReach(TEXT("lev.WrapReach"), 1.1f, TEXT("How near someone in front has to be before the arms go out to wrap them, metres between the middles of the bodies."));

	// Fingers, flesh and jersey give a few centimetres before they slip, so a hold is a spring rather than a bolt.
	constexpr double GripStiffness = 30000;   // N/m
	constexpr double GripDamping = 600;       // N*s/m
	constexpr double SlipShare = 0.8;         // of what it can hold, a hand still holds while it slides
	constexpr double OpenAt = 0.05;           // how far fingers can be pulled off the skin before they let go, m
	constexpr double MostLedge = 0.05;        // the biggest step a sliding hand can take from one part to the next, m
	constexpr double SlideSpeed = 3;          // a hand that is dragged along faster than this comes off, m/s
	constexpr double ClaspReach = 0.35;       // how near each other hands have to be to clasp, m
	constexpr double ClaspGain = 1.25;        // how much more clasped hands hold
	constexpr double FingerReach = 0.03;      // how far from the hand something can be and still be grabbed, m
	constexpr float GripRestSeconds = 0.5f;   // before a hand that came off can close again
	constexpr float ArmGripSeconds = 0.12f;   // pressed against an arm before a hand closes on it

	/** How well a hand can hold on to a part, as a share of half the grip force. All of these are estimates, set so that the computer against itself still scores in more than a third of its carries. */
	double HoldShare(int32 Part)
	{
		switch (Part)
		{
		case Chest: return 0.55;               // broad and flat: a fistful of jersey
		case Abdomen: return 0.85;             // an arm goes around the waist, and fingers find the belt
		case Pelvis: return 0.8;
		case ThighL: case ThighR: return 0.8;  // too thick for a hand, but not for the crook of an arm
		case ShankL: case ShankR: return 0.95; // a hand hooks right around it
		case FootL: case FootR: return 0.65;   // a smooth shoe
		default: return 0.69;                  // an arm: a hand closes around it, but it is bare, round and never still
		}
	}

	bool IsArm(int32 Part) { return Part >= UpperArmL && Part <= HandR; }
	bool IsLeftArm(int32 Part) { return Part <= HandL; }
}

int32 AAthlete::HandsHolding() const
{
	// Someone who has left the field is not held any more, even before the hands have noticed.
	return WrapTarget.IsValid() ? (Grips[0] ? 1 : 0) + (Grips[1] ? 1 : 0) : 0;
}

FVector AAthlete::HoldForceN(int32 Side) const
{
	FVector Impulse = FVector::ZeroVector;
	if (Grips[Side])
	{
		FVector Twist;
		Grips[Side]->ConstraintInstance.GetConstraintForce(Impulse, Twist);
	}
	// What Chaos calls the force of a link is its impulse over the last physics step.
	const UPhysicsSettings* Settings = UPhysicsSettings::Get();
	const double Frame = GetWorld()->GetDeltaSeconds();
	const int32 PhysicsSteps = FMath::Clamp(FMath::CeilToInt32(Frame / Settings->MaxSubstepDeltaTime - 0.01), 1, Settings->MaxSubsteps);
	return Impulse * PhysicsSteps / FMath::Min(Frame, Settings->MaxSubsteps * static_cast<double>(Settings->MaxSubstepDeltaTime)) / SimUnits::UEForcePerN;
}

FTransform AAthlete::HoldSpot(int32 Side) const
{
	return Grips[Side] && WrapTarget.IsValid() ? Grips[Side]->ConstraintInstance.GetRefFrame(EConstraintFrame::Frame2) * WrapTarget->Parts[HeldParts[Side]]->GetComponentTransform() : FTransform::Identity;
}

double AAthlete::HoldLimitN(int32 Side) const
{
	return Grips[Side] ? 0.5 * Profile.GripForceN * HoldShare(HeldParts[Side]) * (AreHandsLocked() ? ClaspGain : 1) : 0;
}

bool AAthlete::AreHandsLocked() const
{
	if (HandsHolding() < 2)
	{
		return false;
	}
	FVector Spots[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FTransform Spot = HoldSpot(Side);
		Spots[Side] = Spot.GetLocation();
		if (IsArm(HeldParts[Side]) || FVector::DotProduct(Spot.GetUnitAxis(EAxis::X), Spots[Side] - Parts[Chest]->GetComponentLocation()) < 0)
		{
			return false; // that hand is on the near side of him
		}
	}
	return FVector::Dist(Spots[0], Spots[1]) < ClaspReach * SimUnits::CmPerM;
}

void AAthlete::FeelTouch(UPrimitiveComponent* MyPart, const AActor* Touched, UPrimitiveComponent* TheirPart, const FVector& Location)
{
	const AAthlete* Other = WrapTarget.Get();
	if (!Other || Other != Touched)
	{
		return;
	}
	const int32 Part = Other->Parts.IndexOfByKey(TheirPart);
	if (Part == INDEX_NONE || Part == Head || Part == HandL || Part == HandR || Part == FootL || Part == FootR)
	{
		return; // too small to take hold of, or against the rules
	}
	const bool bArm = IsArm(Part);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Trunk and legs make the better hold, so an arm touched in the same frame does not replace them.
		if ((MyPart == Parts[Hands[Side]] || MyPart == Parts[Forearms[Side]]) && !(bArm && Touches[Side].Theirs.IsValid() && !Touches[Side].bArm))
		{
			Touches[Side] = {MyPart, TheirPart, TheirPart->GetComponentTransform().InverseTransformPositionNoScale(Location), bArm};
		}
	}
}

bool AAthlete::IsTouching(int32 Side) const
{
	const UPrimitiveComponent* Mine = Touches[Side].Mine.Get();
	const UPrimitiveComponent* Theirs = Touches[Side].Theirs.Get();
	if (!Mine || !Theirs || Theirs->GetOwner() != WrapTarget)
	{
		return false; // the arms may have turned to someone else since
	}
	// In a hard hit a hand can touch and be thrown off again within one frame.
	FVector Nearest;
	return Mine->GetClosestPointOnCollision(Theirs->GetComponentTransform().TransformPositionNoScale(Touches[Side].Spot), Nearest) < FingerReach * SimUnits::CmPerM;
}

void AAthlete::CloseGrip(int32 Side)
{
	const UPrimitiveComponent* Theirs = Touches[Side].Theirs.Get();
	const int32 Part = WrapTarget->Parts.IndexOfByKey(Theirs);
	const FVector Normal = NearestSkin(Segments()[Part], Touches[Side].Spot * SimUnits::MPerCm).Normal;
	bSlipping[Side] = false;
	HoldAt(Side, Touches[Side].Mine.Get(), Theirs->GetComponentTransform().TransformPositionNoScale(Touches[Side].Spot), Part, FTransform(FRotationMatrix::MakeFromX(Normal).ToQuat(), Touches[Side].Spot));
	LimitHold(Side);
}

void AAthlete::HoldAt(int32 Side, UPrimitiveComponent* Mine, const FVector& Hand, int32 Part, const FTransform& Frame)
{
	if (Grips[Side])
	{
		Grips[Side]->DestroyComponent();
	}
	UPhysicsConstraintComponent* Link = MakeLink(this, Mine, Hand);
	Link->SetLinearPositionDrive(true, true, true);
	Link->SetLinearVelocityDrive(true, true, true);
	Link->SetLinearDriveAccelerationMode(false);
	Link->SetConstrainedComponents(Mine, NAME_None, WrapTarget->Parts[Part], NAME_None);
	Link->SetConstraintReferenceFrame(EConstraintFrame::Frame2, Frame);
	Grips[Side] = Link;
	HeldParts[Side] = Part;
}

void AAthlete::ReleaseGrip(int32 Side)
{
	if (Grips[Side])
	{
		Grips[Side]->DestroyComponent();
		Grips[Side] = nullptr;
	}
	Touches[Side] = FTouch();
}

bool AAthlete::KeepHold(int32 Side, float DeltaSeconds)
{
	UPhysicsConstraintComponent* Link = Grips[Side];
	UPrimitiveComponent* Mine = CastChecked<UPrimitiveComponent>(Link->GetAttachParent());
	const FVector Hand = Mine->GetComponentTransform().TransformPositionNoScale(Link->ConstraintInstance.GetRefFrame(EConstraintFrame::Frame1).GetLocation());

	// How far the hand has been pulled from the spot it holds, along the skin and straight off it.
	const FTransform Held = HoldSpot(Side);
	const FVector Pulled = (Hand - Held.GetLocation()) * SimUnits::MPerCm;
	const FVector Out = Held.GetUnitAxis(EAxis::X);
	const FVector Along = FVector::VectorPlaneProject(Pulled, Out);
	const double LimitN = HoldLimitN(Side);
	if (FVector::DotProduct(Pulled, Out) > OpenAt)
	{
		return false;
	}

	// Once it slips it holds a little less, until it comes to rest.
	const double SlipN = SlipShare * LimitN;
	bSlipping[Side] = Along.Size() * GripStiffness > (bSlipping[Side] ? SlipN : LimitN);
	if (bSlipping[Side])
	{
		const double Slid = Along.Size() - SlipN / GripStiffness;
		if (Slid > SlideSpeed * DeltaSeconds)
		{
			return false;
		}
		int32 Part = HeldParts[Side];
		FVector Spot = Held.GetLocation() + Along.GetSafeNormal() * Slid * SimUnits::CmPerM;
		const FVector Dragged = Spot;
		const FVector Normal = WrapTarget->FindSkin(Spot, Part);
		if (FVector::Dist(Spot, Dragged) > MostLedge * SimUnits::CmPerM)
		{
			return false; // no skin near enough to slide on to
		}
		const FTransform Frame = FTransform(FRotationMatrix::MakeFromXY(Normal, Hand - Spot).ToQuat(), Spot).GetRelativeTransform(WrapTarget->Parts[Part]->GetComponentTransform());
		if (Part != HeldParts[Side])
		{
			HoldAt(Side, Mine, Hand, Part, Frame);
		}
		else
		{
			Link->SetConstraintReferenceFrame(EConstraintFrame::Frame2, Frame);
		}
	}
	LimitHold(Side);
	return true;
}

void AAthlete::LimitHold(int32 Side)
{
	const double LimitN = HoldLimitN(Side);
	const double AlongN = LimitN * (bSlipping[Side] ? SlipShare : 1);
	Grips[Side]->ConstraintInstance.SetLinearDriveParams(FVector(GripStiffness), FVector(GripDamping), FVector(LimitN, AlongN, AlongN) * SimUnits::UEForcePerN);
}

FVector AAthlete::FindSkin(FVector& Spot, int32& Part) const
{
	// Where parts overlap, the skin is the outermost of them, so step out of one after the other.
	const int32 From = Part;
	// The open end of a part is skin only where no other part goes on. The hips are a little wider than the thigh, so without this
	// their rim would be nearer than the thigh to a hand that has just slid past it, and would catch it.
	auto Far = [](const FSkinSpot& Skin) { return Skin.DistanceM + (Skin.bPastEnd ? MostLedge : 0); };
	FVector Normal = FVector::UpVector;
	for (int32 Try = 0; Try < 3; ++Try)
	{
		FSkinSpot Nearest{FVector::ZeroVector, FVector::UpVector, UE_BIG_NUMBER, false};
		for (int32 Index = 0; Index < Count; ++Index)
		{
			// A hand slides along an arm or over trunk and legs, but never on to a head or a hand, or from an arm to the ribs beside it.
			if (Index == Head || Index == HandL || Index == HandR || IsArm(Index) != IsArm(From) || (IsArm(From) && IsLeftArm(Index) != IsLeftArm(From)))
			{
				continue;
			}
			const FSkinSpot Here = NearestSkin(Segments()[Index], Parts[Index]->GetComponentTransform().InverseTransformPositionNoScale(Spot) * SimUnits::MPerCm);
			if (Far(Here) < Far(Nearest))
			{
				Nearest = Here;
				Part = Index;
			}
		}
		const FTransform Place = Parts[Part]->GetComponentTransform();
		Normal = Place.TransformVectorNoScale(Nearest.Normal);
		Spot = Place.TransformPositionNoScale(Nearest.Spot * SimUnits::CmPerM);
		if (Nearest.DistanceM > -0.001)
		{
			break;
		}
	}
	return Normal;
}

void AAthlete::UpdateGrips(float DeltaSeconds)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		GripRest[Side] = FMath::Max(0.f, GripRest[Side] - DeltaSeconds);
		const bool bPulledOff = Grips[Side] && WrapTarget.IsValid() && !KeepHold(Side, DeltaSeconds);
		if (bPulledOff)
		{
			GripRest[Side] = GripRestSeconds;
		}
		if (bPulledOff || !Intent.bWrap || !WrapTarget.IsValid())
		{
			ReleaseGrip(Side);
		}
	}
	// A body that has gone limp keeps the hold it has, but does not grab again.
	const bool bReach = Intent.bWrap && (bUp || FallTime < LimpAfterSeconds);
	if (!IsWrapping())
	{
		WrapTarget = bReach ? FindInFront(CVarWrapReach.GetValueOnGameThread()) : nullptr;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// A hand closes on what it touched during the last frame, and only then. It slides past an arm unless the arm stops it.
		const bool bTouching = IsTouching(Side);
		OnArm[Side] = bTouching && Touches[Side].bArm ? OnArm[Side] + DeltaSeconds : 0.f;
		if (bReach && bTouching && !Grips[Side] && Side != BallSide && GripRest[Side] <= 0.f && (!Touches[Side].bArm || OnArm[Side] > ArmGripSeconds))
		{
			CloseGrip(Side);
		}
		Touches[Side] = FTouch();
	}
}
