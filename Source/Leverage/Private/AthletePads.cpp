// Pads and flesh. Chaos lets rigid parts stop each other within one physics step, which feels like posts colliding. Its own soft contacts
// are unfinished in 5.9: they let parts sink in without pushing back. So in every physics step this works out how far a damped spring
// of the stiffness of pads and flesh would let two parts sink into each other, and asks the contact solver for that instead of for no overlap at all.
// The solver still does the pushing, with a contact that can only push, never pull, and the friction that belongs to it.
#include "AthletePads.h"
#include "Athlete.h"
#include "Chaos/ContactModification.h"
#include "Chaos/ParticleHandle.h"
#include "Chaos/SimCallbackObject.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PBDRigidsSolver.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"

namespace
{
	// Estimates, set so that a hit takes some tens of milliseconds.
	constexpr double PadStiffness = 90000; // N/m
	constexpr double PadDamping = 0.5;     // of what would keep it from bouncing at all
	constexpr double MostGive = 5;         // cm
}

class FAthletePads : public Chaos::TSimCallbackObject<Chaos::FSimCallbackNoInput, Chaos::FSimCallbackNoOutput, Chaos::ESimCallbackOptions::ContactModification>
{
public:
	FAthletePads(TArray<const IPhysicsProxyBase*>&& InMine, TArray<const IPhysicsProxyBase*>&& InOthers) : Mine(MoveTemp(InMine)), Others(MoveTemp(InOthers)) {}

	virtual FName GetFNameForStatId() const override
	{
		static const FLazyName Name("FAthletePads");
		return Name;
	}

private:
	virtual void OnContactModification_Internal(Chaos::FCollisionContactModifier& Contacts) override
	{
		const double Step = GetSolver()->GetLastDt(); // the time a callback is told is not set yet at this point
		if (Step <= 0)
		{
			return;
		}
		for (Chaos::FContactPairModifier& Pair : Contacts)
		{
			const Chaos::TVec2<Chaos::FGeometryParticleHandle*> Parts = Pair.GetParticlePair();
			const Chaos::FPBDRigidParticleHandle* A = Parts[0] ? Parts[0]->CastToRigidParticle() : nullptr;
			const Chaos::FPBDRigidParticleHandle* B = Parts[1] ? Parts[1]->CastToRigidParticle() : nullptr;
			if (!A || !B || !(IsBetween(*A, *B) || IsBetween(*B, *A)))
			{
				continue; // the ground, the ball, or two parts of one body
			}
			const double Rate = PadStiffness * (A->InvM() + B->InvM()) * Step * Step; // how much of the overlap the spring takes back in one step
			const double Drag = 2 * PadDamping * FMath::Sqrt(Rate);
			for (int32 Point = 0; Point < Pair.GetNumContacts(); ++Point)
			{
				const double Gap = Pair.GetSeparation(Point); // at the end of this step if nothing stopped them, cm. Negative when they overlap
				if (Gap >= 0)
				{
					continue;
				}
				const Chaos::FVec3 Place = Pair.GetWorldContactLocation(Point);
				auto Moves = [&](const Chaos::FPBDRigidParticleHandle& Part) { return Part.GetV() + Chaos::FVec3::CrossProduct(Part.GetW(), Place - Part.GetP()); };
				const double Opening = FVector::DotProduct(Moves(*A) - Moves(*B), Pair.GetWorldNormal(Point)) * Step;
				// An implicit step of a damped spring, which is stable however stiff it is.
				const double Push = FMath::Max(0.0, (-Rate * Gap - Drag * Opening) / (1 + Rate + Drag));
				Pair.ModifyTargetSeparation(FMath::Clamp<double>(Gap + Push, -MostGive, 0), Point);
				Pair.ModifyEnableVelocitySolve(false, Point); // or the solver would still stop them dead
			}
		}
	}

	bool IsBetween(const Chaos::FPBDRigidParticleHandle& A, const Chaos::FPBDRigidParticleHandle& B) const
	{
		return Mine.Contains(A.PhysicsProxy()) && Others.Contains(B.PhysicsProxy());
	}

	const TArray<const IPhysicsProxyBase*> Mine;
	const TArray<const IPhysicsProxyBase*> Others;
};

FAthletePads* Pads::PutOn(const AAthlete& Athlete)
{
	TArray<const IPhysicsProxyBase*> Mine, Others;
	for (const AAthlete* Each : TActorRange<AAthlete>(Athlete.GetWorld()))
	{
		for (int32 Part = 0; Part < BodyPlan::Count; ++Part)
		{
			// Hands and forearms stay hard. They weigh little, and a hand has to feel what it touches at once.
			if (Part == BodyPlan::ForearmL || Part == BodyPlan::HandL || Part == BodyPlan::ForearmR || Part == BodyPlan::HandR)
			{
				continue;
			}
			(Each == &Athlete ? Mine : Others).Add(Each->GetPart(static_cast<BodyPlan::ESegment>(Part))->BodyInstance.GetPhysicsActor());
		}
	}
	return Athlete.GetWorld()->GetPhysicsScene()->GetSolver()->CreateAndRegisterSimCallbackObject_External<FAthletePads>(MoveTemp(Mine), MoveTemp(Others));
}

void Pads::TakeOff(FAthletePads*& Pads)
{
	if (Pads)
	{
		Pads->GetSolver()->UnregisterAndFreeSimCallbackObject_External(Pads);
		Pads = nullptr;
	}
}
