#include "Football.h"
#include "SimUnits.h"
#include "Look/BallShape.h"
#include "Look/LookMesh.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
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

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kit(TEXT("/Game/Look/M_Kit.M_Kit"));
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Body);
	Visual->SetMaterial(0, Kit.Object);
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

	if (FApp::CanEverRender())
	{
		static UStaticMesh* Shape = nullptr; // shared by every ball for as long as the game runs
		if (!Shape)
		{
			Shape = LookMesh::Solid(BallShape::Build(Params.LengthM, Params.DiameterM), Visual->GetMaterial(0));
			Shape->AddToRoot();
		}
		Visual->SetStaticMesh(Shape);
	}
}

void AFootball::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHeld)
	{
		ApplyAir();
	}
}

void AFootball::ApplyAir()
{
	const FBallAero Aero = BallFlight::ComputeAero(Params, Body->GetPhysicsLinearVelocity() * SimUnits::MPerCm, Body->GetForwardVector());
	Body->AddForce(Aero.ForceN * SimUnits::UEForcePerN);
	Body->AddTorqueInRadians(Aero.TorqueNm * SimUnits::UETorquePerNm);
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
