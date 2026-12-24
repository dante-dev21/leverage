#include "Athlete.h"
#include "AthletePads.h"
#include "Football.h"
#include "SimUnits.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "HAL/IConsoleManager.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/PhysicsSettings.h"

using namespace BodyPlan;

namespace
{
	// Live tuning from the console while the game runs.
	TAutoConsoleVariable<float> CVarMuscle(TEXT("lev.Muscle"), 1.f, TEXT("Scales every muscle's strength and stiffness."));

	// Chaos multiplies angular drive stiffness and damping by this. Divide it out so our units stay honest.
	constexpr double ChaosDriveScale = 1.5;
	constexpr float ShoveSeconds = 0.15f; // a shove is spread over this long

	const FQuat JointAxes = FRotationMatrix::MakeFromXZ(FVector(0, 1, 0), FVector(0, 0, 1)).ToQuat();
	// A forearm turns about its own length however far the elbow is bent, so there the twist axis runs along the bone.
	const FQuat ElbowAxes = FRotationMatrix::MakeFromXZ(FVector(0, 0, 1), FVector(0, 1, 0)).ToQuat();

	bool IsElbow(int32 Index)
	{
		return Index == ForearmL || Index == ForearmR;
	}
}

AAthlete::AAthlete()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Profile.DriveForceN = 1100.f; // gets him to full speed in about 3 s. With more he falls more often
	Profile.BallGripN = 500.f;   // against the ribs, with the whole arm around it

	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FVector PelvisCentre = Plan[Pelvis].Centre;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FSegmentPlan& Segment = Plan[Index];
		const FVector SizeCm = Segment.Size * SimUnits::CmPerM;

		UPrimitiveComponent* Part;
		if (Segment.bBox)
		{
			UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Segment.Name);
			Box->InitBoxExtent(SizeCm * 0.5);
			Part = Box;
		}
		else
		{
			UCapsuleComponent* Capsule = CreateDefaultSubobject<UCapsuleComponent>(Segment.Name);
			Capsule->InitCapsuleSize(SizeCm.X * 0.5, SizeCm.Z * 0.5);
			Part = Capsule;
		}
		if (Index == Pelvis)
		{
			SetRootComponent(Part);
		}
		else
		{
			Part->SetupAttachment(Parts[Pelvis]);
			Part->SetRelativeLocation((Segment.Centre - PelvisCentre) * SimUnits::CmPerM);
		}
		Part->SetCollisionProfileName(TEXT("PhysicsActor"));
		Part->SetSimulatePhysics(true);
		Part->SetLinearDamping(0.f);
		Part->SetAngularDamping(0.05f);
		Part->SetCanEverAffectNavigation(false);
		Part->BodyInstance.SleepFamily = ESleepFamily::Custom;
		Part->BodyInstance.CustomSleepThresholdMultiplier = 0.f; // muscles never sleep
		Parts.Add(Part);

		UPhysicsConstraintComponent* Joint = nullptr;
		if (Index != Pelvis)
		{
			Joint = CreateDefaultSubobject<UPhysicsConstraintComponent>(*FString::Printf(TEXT("%sJoint"), Segment.Name));
			Joint->SetupAttachment(Parts[Pelvis]);
			Joint->SetRelativeLocation((Segment.Joint - PelvisCentre) * SimUnits::CmPerM);
			// The joint's X axis points across the body, so twisting about it is bending. In an elbow, Z does.
			Joint->SetRelativeRotation(IsElbow(Index) ? ElbowAxes : JointAxes);
		}
		Joints.Add(Joint);
	}
	CreateLook();
}

void AAthlete::BeginPlay()
{
	Super::BeginPlay();
	GEngine->SetMaxFPS(60); // the body thinks once a frame and is tuned at 60, so faster frames would make it run differently
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	Heading = GetActorForwardVector().GetSafeNormal2D();
	LastFacing = Heading.HeadingAngle();
	Profile.MassKg = MassKg;

	UPhysicalMaterial* Cleats = NewObject<UPhysicalMaterial>(this);
	Cleats->Friction = Profile.CleatFriction;
	Cleats->Restitution = 0.f;
	UPhysicalMaterial* Pads = NewObject<UPhysicalMaterial>(this);
	Pads->Friction = 0.5f;
	Pads->Restitution = 0.05f;

	for (int32 Index = 0; Index < Count; ++Index)
	{
		UPrimitiveComponent* Part = Parts[Index];
		Part->SetMassOverrideInKg(NAME_None, MassKg * Plan[Index].MassFraction);
		Part->SetPhysMaterialOverride(Index == FootL || Index == FootR ? Cleats : Pads);
		Part->SetNotifyRigidBodyCollision(true); // arms feel what they touch, and the referee sees what touches the ground
		Part->BodyInstance.SetPositionSolverIterationCount(24);
		Part->BodyInstance.SetVelocitySolverIterationCount(6);
	}
	PaintLook();
	for (int32 Index = 1; Index < Count; ++Index)
	{
		ConnectJoint(Index);
	}
	PlantFeet();
	Padding = Pads::PutOn(*this);
}

void AAthlete::ConnectJoint(int32 Index)
{
	const FSegmentPlan& Segment = Segments()[Index];
	UPhysicsConstraintComponent* Joint = Joints[Index];
	Joint->SetLinearXLimit(LCM_Locked, 0);
	Joint->SetLinearYLimit(LCM_Locked, 0);
	Joint->SetLinearZLimit(LCM_Locked, 0);
	const double HalfBend = (Segment.BendMaxDeg - Segment.BendMinDeg) * 0.5;
	Joint->SetAngularTwistLimit(ACM_Limited, IsElbow(Index) ? Segment.TurnDeg : HalfBend);
	Joint->SetAngularSwing1Limit(ACM_Limited, IsElbow(Index) ? HalfBend : Segment.TurnDeg);
	Joint->SetAngularSwing2Limit(ACM_Limited, Segment.SideDeg);
	Joint->SetDisableCollision(true);
	Joint->SetAngularDriveMode(EAngularDriveMode::SLERP);
	Joint->SetOrientationDriveSLERP(true);
	Joint->SetAngularVelocityDriveSLERP(true);
	Joint->SetAngularDriveAccelerationMode(false); // real torques, not accelerations
	Joint->SetConstrainedComponents(Parts[Index], NAME_None, Parts[Segment.Parent], NAME_None);

	// Limits are symmetric about the frame, so turn the parent's frame to the middle of the real range.
	const double Middle = FMath::DegreesToRadians((Segment.BendMaxDeg + Segment.BendMinDeg) * 0.5);
	const FTransform ParentFrame = Joint->ConstraintInstance.GetRefFrame(EConstraintFrame::Frame2);
	Joint->SetConstraintReferenceFrame(EConstraintFrame::Frame2, FTransform(FQuat(IsElbow(Index) ? FVector::UpVector : FVector::ForwardVector, Middle)) * ParentFrame);
	AimJoint(Index, FQuat::Identity);
}

double AAthlete::StrengthNm(int32 Index, bool bBending) const
{
	const FSegmentPlan& Segment = Segments()[Index];
	return (bBending ? Segment.BendNm : Segment.UnbendNm) * FMath::Max(0.f, CVarMuscle.GetValueOnGameThread());
}

void AAthlete::AimJoint(int32 Index, const FQuat& Relative, double Activation, double Damping, double Tension, double MostNm)
{
	const FSegmentPlan& Segment = Segments()[Index];
	const double Middle = (Segment.BendMaxDeg + Segment.BendMinDeg) * 0.5;

	// Split the rotation into bending, then leaning sideways and turning, and keep each inside the joint's range.
	FQuat Swing;
	FQuat Twist;
	Relative.ToSwingTwist(FVector::RightVector, Swing, Twist);
	const FVector Rest = (Twist.Inverse() * Swing * Twist).ToRotationVector();
	const double BendAim = FMath::DegreesToRadians(NearestBendDeg(Segment, FMath::RadiansToDegrees(Twist.GetTwistAngle(FVector::RightVector))) - Middle);
	const double SideLimit = FMath::DegreesToRadians(Segment.SideDeg);
	const double TurnLimit = FMath::DegreesToRadians(Segment.TurnDeg);
	const double SideAim = FMath::Clamp(Rest.X, -SideLimit, SideLimit);
	const double TurnAim = FMath::Clamp(Rest.Z, -TurnLimit, TurnLimit);
	const FQuat Target = IsElbow(Index)
		? FQuat(FVector::UpVector, BendAim) * FQuat::MakeFromRotationVector(FVector(TurnAim, SideAim, 0))
		: FQuat(FVector::ForwardVector, BendAim) * FQuat::MakeFromRotationVector(FVector(0, -SideAim, TurnAim));

	// Muscles are not equally strong both ways: an ankle pushes the toes down about three times harder than it lifts them.
	const FQuat Now = Parts[Segment.Parent]->GetComponentQuat().Inverse() * Parts[Index]->GetComponentQuat();
	const FVector Spin = Parts[Index]->GetPhysicsAngularVelocityInRadians() - Parts[Segment.Parent]->GetPhysicsAngularVelocityInRadians();
	const double Error = FMath::UnwindRadians(BendAim + FMath::DegreesToRadians(Middle) - Now.GetTwistAngle(FVector::RightVector));
	const double Pull = Error - Damping * FVector::DotProduct(Spin, Parts[Segment.Parent]->GetRightVector());

	const double Scale = FMath::Max(0.0, Activation * CVarMuscle.GetValueOnGameThread()) * SimUnits::UETorquePerNm;
	UPhysicsConstraintComponent* Joint = Joints[Index];
	Joint->ConstraintInstance.SetAngularOrientationTarget(Target);
	const double Limit = FMath::Min((Pull < 0 ? Segment.UnbendNm : Segment.BendNm) * Scale, MostNm * SimUnits::UETorquePerNm);
	const double Stiffness = Limit > 0 ? Segment.StiffnessNm * Tension * Scale / ChaosDriveScale : 0; // Chaos reads a limit of 0 as no limit at all
	Joint->SetAngularDriveParams(Stiffness, Stiffness * Damping, FMath::Max(0.0, Limit));
}

void AAthlete::AimJoint(int32 Index, double BendDeg, double SideDeg, double Activation)
{
	AimJoint(Index, FQuat(FVector::RightVector, FMath::DegreesToRadians(BendDeg)) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(SideDeg)), Activation);
}

FVector AAthlete::CentreOfMass() const
{
	FVector Sum = FVector::ZeroVector;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Sum += Parts[Index]->GetCenterOfMass() * Segments()[Index].MassFraction;
	}
	return Sum;
}

FVector AAthlete::CentreOfMassVelocity() const
{
	FVector Sum = FVector::ZeroVector;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Sum += Parts[Index]->GetPhysicsLinearVelocity() * Segments()[Index].MassFraction;
	}
	return Sum;
}

double AAthlete::BendDeg(ESegment Segment) const
{
	const int32 Parent = Segments()[Segment].Parent;
	if (Parent == INDEX_NONE)
	{
		return 0;
	}
	const FQuat Relative = Parts[Parent]->GetComponentQuat().Inverse() * Parts[Segment]->GetComponentQuat();
	return FMath::RadiansToDegrees(Relative.GetTwistAngle(FVector::RightVector));
}

void AAthlete::Shove(const FVector& Direction, float ImpulseNs)
{
	Shoves.Add({Direction.GetSafeNormal() * (ImpulseNs / ShoveSeconds), ShoveSeconds});
}

void AAthlete::NotifyHit(UPrimitiveComponent* MyPart, AActor* Touched, UPrimitiveComponent* TheirPart, bool bSelfMoved, FVector Location, FVector Normal, FVector Impulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyPart, Touched, TheirPart, bSelfMoved, Location, Normal, Impulse, Hit);
	const int32 Part = Parts.IndexOfByKey(MyPart);
	const bool bGround = TheirPart && !TheirPart->IsSimulatingPhysics();
	const bool bFoot = Part == FootL || Part == FootR;
	if (bGround)
	{
		Trodden += FVector2D(Location);
	}
	if (bGround && bFoot)
	{
		// Physics names one point of the sole. All of it that lies on the grass counts.
		Tread(Part, Location.Z + 1);
	}
	if (bGround && !bFoot && Part != HandL && Part != HandR)
	{
		// The ankle end of a shin comes close to the grass in every step. The knee end does not.
		const bool bShin = Part == ShankL || Part == ShankR;
		bTouchedDown |= !bShin || MyPart->GetComponentTransform().InverseTransformPosition(Location).Z > 0;
	}
	// Both know, whichever of them felt it. Hitting the ball in someone's arms is hitting them.
	AAthlete* Other = Cast<AAthlete>(Touched && Touched->IsA<AFootball>() ? Touched->GetOwner() : Touched);
	if (Other && Other != this)
	{
		InTouch = Other->InTouch = InTouchSeconds;
	}
	FeelTouch(MyPart, Touched, TheirPart, Location);
}

void AAthlete::Tread(int32 Foot, double BelowCm)
{
	const FVector Half = Segments()[Foot].Size * SimUnits::CmPerM * 0.5;
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector Spot = Parts[Foot]->GetComponentTransform().TransformPositionNoScale(FVector(Corner & 1 ? Half.X : -Half.X, Corner & 2 ? Half.Y : -Half.Y, Corner & 4 ? Half.Z : -Half.Z));
		if (Spot.Z < BelowCm)
		{
			Trodden += FVector2D(Spot);
		}
	}
}

void AAthlete::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Below 30 fps physics covers less time than the frame did, so count the time physics will really simulate.
	const UPhysicsSettings* Settings = UPhysicsSettings::Get();
	const float Simulated = FMath::Min(DeltaSeconds, Settings->MaxSubstepDeltaTime * Settings->MaxSubsteps);
	for (FShove& Push : Shoves)
	{
		const float Share = FMath::Min(1.f, Push.SecondsLeft / FMath::Max(Simulated, UE_SMALL_NUMBER));
		Parts[Chest]->AddForce(Push.ForceN * Share * SimUnits::UEForcePerN);
		Push.SecondsLeft -= Simulated;
	}
	Shoves.RemoveAll([](const FShove& Push) { return Push.SecondsLeft <= 0.f; });
	InTouch = FMath::Max(0.f, InTouch - Simulated);
	if (AAthlete* Held = GetHeld())
	{
		InTouch = Held->InTouch = InTouchSeconds;
	}
	TouchTime = InTouch > 0.f ? TouchTime + Simulated : 0.f;
	Think(Simulated);
	PoseArms(Simulated);
}
