#include "Athlete.h"
#include "SimUnits.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "UObject/ConstructorHelpers.h"

using namespace BodyPlan;

namespace
{
	// Live tuning from the console while the game runs.
	TAutoConsoleVariable<float> CVarMuscle(TEXT("lev.Muscle"), 1.f, TEXT("Scales every muscle's strength and stiffness."));
	TAutoConsoleVariable<float> CVarAnkleGain(TEXT("lev.AnkleGain"), 1.f, TEXT("Ankle response to lost balance, radians per metre."));
	TAutoConsoleVariable<float> CVarHipGain(TEXT("lev.HipGain"), 0.6f, TEXT("Hip response to lost balance, radians per metre."));

	// Chaos multiplies angular drive stiffness and damping by this. Divide it out so our units stay honest.
	constexpr double ChaosDriveScale = 1.5;
	constexpr double DampingTime = 0.1;    // damping = stiffness * this, seconds
	constexpr float ShoveSeconds = 0.15f;
	constexpr double LimpActivation = 0.12;

	// How far balance may stray from the middle of the feet before the body gives up standing, m.
	constexpr double MaxForward = 0.20;
	constexpr double MaxBackward = 0.12;
	constexpr double MaxSideways = 0.17;
	constexpr float GiveUpSeconds = 0.25f;
}

AAthlete::AAthlete()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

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

		const bool bHead = Index == Head;
		UStaticMeshComponent* Visual = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("%sVisual"), Segment.Name));
		Visual->SetupAttachment(Part);
		Visual->SetStaticMesh(bHead ? Sphere.Object : Segment.bBox ? Cube.Object : Cylinder.Object);
		Visual->SetMaterial(0, Paint.Object);
		Visual->SetRelativeScale3D(Segment.Size);
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);

		UPhysicsConstraintComponent* Joint = nullptr;
		if (Index != Pelvis)
		{
			Joint = CreateDefaultSubobject<UPhysicsConstraintComponent>(*FString::Printf(TEXT("%sJoint"), Segment.Name));
			Joint->SetupAttachment(Parts[Pelvis]);
			Joint->SetRelativeLocation((Segment.Joint - PelvisCentre) * SimUnits::CmPerM);
			// The joint's X axis points across the body, so twisting about it is bending.
			Joint->SetRelativeRotation(FRotationMatrix::MakeFromXZ(FVector::RightVector, FVector::UpVector).ToQuat());
		}
		Joints.Add(Joint);
	}
}

void AAthlete::BeginPlay()
{
	Super::BeginPlay();
	const TConstArrayView<FSegmentPlan> Plan = Segments();

	UPhysicalMaterial* Cleats = NewObject<UPhysicalMaterial>(this);
	Cleats->Friction = 1.f;
	Cleats->Restitution = 0.f;
	UPhysicalMaterial* Pads = NewObject<UPhysicalMaterial>(this);
	Pads->Friction = 0.5f;
	Pads->Restitution = 0.05f;

	const FLinearColor Teal(0.01f, 0.22f, 0.22f);
	const FLinearColor Orange(0.75f, 0.22f, 0.03f);
	const FLinearColor Cream(0.7f, 0.66f, 0.55f);
	const FLinearColor Grey(0.16f, 0.16f, 0.17f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UPrimitiveComponent* Part = Parts[Index];
		Part->SetMassOverrideInKg(NAME_None, MassKg * Plan[Index].MassFraction);
		Part->SetPhysMaterialOverride(Index == FootL || Index == FootR ? Cleats : Pads);
		Part->BodyInstance.SetPositionSolverIterationCount(24);
		Part->BodyInstance.SetVelocitySolverIterationCount(6);

		const bool bJersey = Index == Abdomen || Index == Chest || Index == UpperArmL || Index == UpperArmR;
		const bool bPants = Index == Pelvis || Index == ThighL || Index == ThighR;
		TArray<USceneComponent*> Attached;
		Part->GetChildrenComponents(false, Attached);
		for (USceneComponent* Child : Attached)
		{
			UStaticMeshComponent* Visual = Cast<UStaticMeshComponent>(Child);
			if (UMaterialInstanceDynamic* Material = Visual ? Visual->CreateDynamicMaterialInstance(0) : nullptr)
			{
				Material->SetVectorParameterValue(TEXT("Color"), Index == Head ? Orange : bJersey ? Teal : bPants ? Cream : Grey);
			}
		}
	}
	for (int32 Index = 1; Index < Count; ++Index)
	{
		ConnectJoint(Index);
	}
}

void AAthlete::ConnectJoint(int32 Index)
{
	const FSegmentPlan& Segment = Segments()[Index];
	UPhysicsConstraintComponent* Joint = Joints[Index];
	Joint->SetLinearXLimit(LCM_Locked, 0);
	Joint->SetLinearYLimit(LCM_Locked, 0);
	Joint->SetLinearZLimit(LCM_Locked, 0);
	Joint->SetAngularTwistLimit(ACM_Limited, (Segment.BendMaxDeg - Segment.BendMinDeg) * 0.5);
	Joint->SetAngularSwing1Limit(ACM_Limited, Segment.TurnDeg);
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
	Joint->SetConstraintReferenceFrame(EConstraintFrame::Frame2, FTransform(FQuat(FVector::ForwardVector, Middle)) * ParentFrame);
	SetMuscle(Index, 0, 0, 1);
}

void AAthlete::SetMuscle(int32 Index, double BendDeg, double SideDeg, double Activation)
{
	const FSegmentPlan& Segment = Segments()[Index];
	const double Middle = (Segment.BendMaxDeg + Segment.BendMinDeg) * 0.5;
	const double Bend = FMath::Clamp(BendDeg, Segment.BendMinDeg, Segment.BendMaxDeg) - Middle;
	const double Side = FMath::Clamp(SideDeg, -Segment.SideDeg, Segment.SideDeg);
	const FQuat Target = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Bend)) * FQuat(FVector::RightVector, FMath::DegreesToRadians(Side));

	const double Scale = FMath::Max(0.0, Activation * CVarMuscle.GetValueOnGameThread()) * SimUnits::UETorquePerNm;
	UPhysicsConstraintComponent* Joint = Joints[Index];
	Joint->ConstraintInstance.SetAngularOrientationTarget(Target);
	Joint->SetAngularDriveParams(Segment.StiffnessNm * Scale / ChaosDriveScale, Segment.StiffnessNm * DampingTime * Scale / ChaosDriveScale, Segment.StrengthNm * Scale);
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
	ShoveForceN = Direction.GetSafeNormal() * (ImpulseNs / ShoveSeconds);
	ShoveTimeLeft = ShoveSeconds;
}

void AAthlete::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ShoveTimeLeft > 0.f)
	{
		// Below 30 fps physics covers less time than the frame did, so count the time physics will really simulate.
		const UPhysicsSettings* Settings = UPhysicsSettings::Get();
		const float Simulated = FMath::Min(DeltaSeconds, Settings->MaxSubstepDeltaTime * Settings->MaxSubsteps);
		const float Share = FMath::Min(1.f, ShoveTimeLeft / FMath::Max(Simulated, UE_SMALL_NUMBER));
		Parts[Chest]->AddForce(ShoveForceN * Share * SimUnits::UEForcePerN);
		ShoveTimeLeft -= Simulated;
	}
	UpdateBalance(DeltaSeconds);
}

void AAthlete::UpdateBalance(float DeltaSeconds)
{
	const FVector Mass = CentreOfMass() * SimUnits::MPerCm;
	const FVector Velocity = CentreOfMassVelocity() * SimUnits::MPerCm;
	const FVector Feet = (Parts[FootL]->GetComponentLocation() + Parts[FootR]->GetComponentLocation()) * 0.5 * SimUnits::MPerCm;
	const double Height = FMath::Max(0.3, Mass.Z - Feet.Z);

	// The capture point: where the feet would need to be for the body to coast to a stop above them.
	const FVector Capture = Mass + Velocity * FMath::Sqrt(Height / SimUnits::GravityMps2) - Feet;
	const FVector Forward = Parts[Pelvis]->GetForwardVector().GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	Balance = FVector2D(FVector::DotProduct(Capture, Forward), FVector::DotProduct(Capture, Right));

	const bool bOff = Balance.X > MaxForward || Balance.X < -MaxBackward || FMath::Abs(Balance.Y) > MaxSideways;
	OffBalanceTime = bOff ? OffBalanceTime + DeltaSeconds : 0.f;
	if (OffBalanceTime > GiveUpSeconds)
	{
		bUp = false; // getting back up comes in a later step
	}

	const double Activation = bUp ? 1.0 : LimpActivation;
	const double AnkleDeg = bUp ? FMath::RadiansToDegrees(Balance.X * CVarAnkleGain.GetValueOnGameThread()) : 0.0;
	const double HipDeg = bUp ? FMath::RadiansToDegrees(Balance.X * CVarHipGain.GetValueOnGameThread()) : 0.0;
	for (int32 Index = 1; Index < Count; ++Index)
	{
		double Bend = 0;
		switch (Index)
		{
		case FootL: case FootR: Bend = AnkleDeg; break;   // press the toes down to push back
		case ThighL: case ThighR: Bend = -HipDeg; break;  // fold at the hips as the last reserve
		case ForearmL: case ForearmR: Bend = -20; break;  // relaxed elbows
		default: break;
		}
		SetMuscle(Index, Bend, 0, Activation);
	}
}
