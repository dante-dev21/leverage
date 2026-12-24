#include "Football.h"
#include "SimUnits.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "UObject/ConstructorHelpers.h"

AFootball::AFootball()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	// Three welded spheres approximate the pointed shape, so it bounces like a football.
	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	Body->InitSphereRadius(8.5f);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetSimulatePhysics(true);
	Body->SetLinearDamping(0.f); // drag comes from LeverageSim
	Body->SetAngularDamping(0.05f);
	Body->SetUseCCD(true);
	Body->BodyInstance.bOverrideMaxAngularVelocity = true;
	Body->BodyInstance.MaxAngularVelocity = 7200.f; // the engine default is exactly one tight spiral
	Body->SetCanEverAffectNavigation(false);
	SetRootComponent(Body);

	auto MakeNose = [this](const TCHAR* Name, float X)
	{
		USphereComponent* Nose = CreateDefaultSubobject<USphereComponent>(Name);
		Nose->SetupAttachment(Body);
		Nose->InitSphereRadius(4.5f);
		Nose->SetRelativeLocation(FVector(X, 0, 0));
		Nose->SetCollisionProfileName(TEXT("PhysicsActor"));
		Nose->SetCanEverAffectNavigation(false);
		return Nose;
	};
	NoseFront = MakeNose(TEXT("NoseFront"), 9.5f);
	NoseBack = MakeNose(TEXT("NoseBack"), -9.5f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Body);
	Visual->SetStaticMesh(Sphere.Object);
	Visual->SetMaterial(0, Paint.Object);
	Visual->SetRelativeScale3D(FVector(0.28, 0.17, 0.17));
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFootball::BeginPlay()
{
	Super::BeginPlay();

	UPhysicalMaterial* Leather = NewObject<UPhysicalMaterial>(this);
	Leather->Friction = 0.6f;
	Leather->Restitution = 0.6f;
	for (USphereComponent* Part : {Body.Get(), NoseFront.Get(), NoseBack.Get()})
	{
		Part->SetPhysMaterialOverride(Leather);
	}
	Body->SetMassOverrideInKg(NAME_None, Params.MassKg);
	// The real ball is a hollow shell, not three solid spheres.
	const double Radius = Params.DiameterM * 0.5;
	const double HalfLength = Params.LengthM * 0.5;
	const double Along = Params.MassKg * 2.0 / 3.0 * Radius * Radius;
	const double Across = Params.MassKg / 3.0 * (Radius * Radius + HalfLength * HalfLength);
	const FVector Wanted = FVector(Along, Across, Across) * SimUnits::UETorquePerNm;
	FPhysicsCommand::ExecuteWrite(Body->BodyInstance.GetPhysicsActor(), [&Wanted](const FPhysicsActorHandle& Actor)
	{
		FPhysicsInterface::SetMassSpaceInertiaTensor_AssumesLocked(Actor, Wanted);
	});

	Body->SetGyroscopicTorqueEnabled(true); // without this a spiral is no more stable than a duck

	if (UMaterialInstanceDynamic* Paint = Visual->CreateDynamicMaterialInstance(0))
	{
		Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.08f, 0.03f));
	}
}

void AFootball::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHeld)
	{
		FCalculateCustomPhysics Air;
		Air.BindUObject(this, &AFootball::ApplyAir);
		Body->BodyInstance.AddCustomPhysics(Air);
	}
}

void AFootball::ApplyAir(float, FBodyInstance* BodyInstance)
{
	const FVector Velocity = BodyInstance->GetUnrealWorldVelocity_AssumesLocked() * SimUnits::MPerCm;
	const FVector Axis = BodyInstance->GetUnrealWorldTransform_AssumesLocked().GetUnitAxis(EAxis::X);
	const FBallAero Aero = BallFlight::ComputeAero(Params, Velocity, Axis);
	BodyInstance->AddForce(Aero.ForceN * SimUnits::UEForcePerN, false);
	BodyInstance->AddTorqueInRadians(Aero.TorqueNm * SimUnits::UETorquePerNm, false);
}

void AFootball::Launch(const FVector& Velocity, float SpinRps)
{
	const FVector Dir = Velocity.GetSafeNormal();
	SetActorRotation(Dir.Rotation(), ETeleportType::TeleportPhysics);
	Body->SetPhysicsLinearVelocity(Velocity);
	Body->SetPhysicsAngularVelocityInRadians(Dir * SpinRps * UE_TWO_PI);
}

void AFootball::SetHeld(bool bInHeld)
{
	if (bHeld && !bInHeld)
	{
		LooseSince = GetWorld()->GetTimeSeconds();
	}
	bHeld = bInHeld;
}

float AFootball::TimeLoose() const
{
	return bHeld ? 0.f : GetWorld()->GetTimeSeconds() - LooseSince;
}
