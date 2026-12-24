#include "FootballPlayer.h"
#include "BrokenLink.h"
#include "BodyMechanics.h"
#include "Football.h"
#include "HumanControl.h"
#include "SimUnits.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Centre of mass height above the turf, cm.
	constexpr float UprightHeight = 105.f;
	constexpr float LowHeight = 72.f;
	// How far the centre of mass can sit ahead of the feet when pushing, m.
	constexpr float UprightLeanM = 0.25f;
	constexpr float LowLeanM = 0.60f;

	constexpr float FallTiltDeg = 50.f;
	constexpr float MinDownTime = 1.2f;
	constexpr float GetUpTime = 0.9f;
	constexpr float LegFrequency = 18.f;     // rad/s
	constexpr float BalanceFrequency = 12.f; // rad/s
	constexpr float MaxTurnTorqueNm = 120.f;
	constexpr float WrapReachCm = 95.f;
	constexpr float BallReachCm = 80.f;
	constexpr float ArmStiffness = 15000.f; // N/m
	constexpr float ArmDamping = 1200.f;    // N*s/m
	constexpr float ArmSlipM = 0.45f;
	// A hold at the middle of the body leaves the legs free. This far below it, m, only a shuffle is left.
	constexpr double LegHoldM = 0.25;
	constexpr double Shuffle = 0.25;
}

AFootballPlayer::AFootballPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
	Body->InitCapsuleSize(26.f, 48.f);
	Body->SetCollisionProfileName(TEXT("PhysicsActor"));
	Body->SetSimulatePhysics(true);
	Body->SetNotifyRigidBodyCollision(true);
	Body->SetLinearDamping(0.f);
	Body->SetAngularDamping(0.5f);
	Body->BodyInstance.InertiaTensorScale = FVector(1.6); // the capsule is shorter than a person
	Body->SetCanEverAffectNavigation(false);
	SetRootComponent(Body);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto MakeVisual = [this](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Location, const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Body);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Paint.Object);
		Part->SetRelativeLocation(Location);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Part;
	};
	Torso = MakeVisual(TEXT("Torso"), Cylinder.Object, FVector::ZeroVector, FVector(0.42, 0.56, 0.96));
	Head = MakeVisual(TEXT("Head"), Sphere.Object, FVector(4, 0, 60), FVector(0.28));
	Legs = MakeVisual(TEXT("Legs"), Cylinder.Object, FVector(0, 0, -76), FVector(0.24, 0.36, 0.56)); // for looks only

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(Body);
	CameraArm->SetUsingAbsoluteRotation(true); // the camera must not tumble with the player
	CameraArm->SetRelativeRotation(FRotator(-22, 0, 0));
	CameraArm->TargetArmLength = 700.f;
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm);
}

void AFootballPlayer::BeginPlay()
{
	Super::BeginPlay();
	UPhysicalMaterial* Pads = NewObject<UPhysicalMaterial>(this);
	Pads->Friction = 0.5f;
	Pads->Restitution = 0.05f;
	Body->SetPhysMaterialOverride(Pads);
	Body->OnComponentHit.AddDynamic(this, &AFootballPlayer::OnBodyHit);
	SetProfile(Profile, JerseyColor);
}

void AFootballPlayer::SetProfile(const FAthleteProfile& InProfile, const FLinearColor& Jersey)
{
	Profile = InProfile;
	JerseyColor = Jersey;
	Body->SetMassOverrideInKg(NAME_None, Profile.MassKg);
	if (HasActorBegunPlay() || IsActorBeginningPlay())
	{
		if (UMaterialInstanceDynamic* Paint = Torso->CreateDynamicMaterialInstance(0))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), Jersey);
		}
	}
}

void AFootballPlayer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ReadHumanInput();
	UpdateStance(DeltaSeconds);
	UpdateWrap();
	UpdateLegFreedom();
	UpdateBall();
	ApplyLegs();
	ApplyBalance();
}

// Prototype input. Replace with Enhanced Input assets once the control scheme settles.
void AFootballPlayer::ReadHumanInput()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	Intent = HumanControl::Read(*PC, FRotator(0, CameraArm->GetRelativeRotation().Yaw, 0).RotateVector(HumanControl::Stick(*PC)), Ball != nullptr);
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
	{
		Throw(22.f, 28.f);
	}
}

float AFootballPlayer::TiltDeg() const
{
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetUpVector().Z, -1.0, 1.0)));
}

void AFootballPlayer::UpdateStance(float DeltaSeconds)
{
	StanceTime += DeltaSeconds;
	auto Enter = [this](EStance Next) { Stance = Next; StanceTime = 0.f; };
	switch (Stance)
	{
	case EStance::OnFeet:
		if (TiltDeg() > FallTiltDeg)
		{
			Enter(EStance::Down);
		}
		break;
	case EStance::Down:
		if (StanceTime > MinDownTime && Body->GetPhysicsLinearVelocity().Size() < 100.0)
		{
			Enter(EStance::GettingUp);
		}
		break;
	case EStance::GettingUp:
		if (StanceTime > GetUpTime && TiltDeg() < 15.f)
		{
			Enter(EStance::OnFeet);
		}
		else if (StanceTime > GetUpTime * 3.f)
		{
			Enter(EStance::Down); // pinned: try again
		}
		break;
	}
}

void AFootballPlayer::ApplyLegs()
{
	bGrounded = false;
	FootForceN = FVector::ZeroVector;
	if (Stance == EStance::Down)
	{
		return;
	}

	const float Pad = FMath::Clamp(Intent.PadLevel, 0.f, 1.f);
	float Height = FMath::Lerp(UprightHeight, LowHeight, Pad);
	if (Stance == EStance::GettingUp)
	{
		Height = FMath::Lerp(35.f, Height, FMath::Clamp(StanceTime / GetUpTime, 0.f, 1.f));
	}

	const FVector Start = Body->GetComponentLocation();
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PlayerLegs), false, this);
	if (!GetWorld()->LineTraceSingleByObjectType(Ground, Start, Start - FVector(0, 0, Height + 20), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		return;
	}
	bGrounded = true;

	const double Mass = Profile.MassKg;
	const FVector Vel = Body->GetPhysicsLinearVelocity() * SimUnits::MPerCm;
	const double Weight = Mass * SimUnits::GravityMps2;
	const double Stretch = (Height - Ground.Distance) * SimUnits::MPerCm;
	const double Lift = FMath::Clamp(Weight + Mass * (LegFrequency * LegFrequency * Stretch - 2.0 * LegFrequency * Vel.Z), 0.0, 4.0 * Weight);
	Body->AddForce(FVector(0, 0, Lift * SimUnits::UEForcePerN));

	if (Stance != EStance::OnFeet)
	{
		return;
	}

	const FVector GroundVel(Vel.X, Vel.Y, 0);
	const double TopSpeed = Profile.TopSpeedMps * FMath::Lerp(1.0, 0.65, Pad);
	const FVector Wanted = FVector(Intent.Move.X, Intent.Move.Y, 0).GetClampedToMaxSize(1.0) * TopSpeed;
	FVector Push = (Wanted - GroundVel) * (Mass / 0.15);

	// Speeding up costs muscle. Slowing down is limited only by grip on the turf.
	double Limit = BodyMechanics::TractionLimitN(Lift, Profile.CleatFriction);
	const double Speed = GroundVel.Size();
	if (Speed < 0.1 || FVector::DotProduct(Push, GroundVel) > 0)
	{
		Limit = FMath::Min(Limit, BodyMechanics::DriveForceAtSpeedN(Profile.DriveForceN, Speed, Profile.TopSpeedMps) * LegFreedom);
	}
	if (WrapTarget || GetWorld()->GetTimeSeconds() < EngagedUntil)
	{
		const double Lean = FMath::Lerp(UprightLeanM, LowLeanM, Pad);
		const double ContactHeight = Height * SimUnits::MPerCm * 1.1;
		Limit = FMath::Min(Limit, BodyMechanics::MaxSustainedPushN(Mass, Lean, ContactHeight, Profile.CleatFriction));
	}
	FootForceN = Push.GetClampedToMaxSize(Limit);
	// Simplification: pushes through the centre of mass. Real feet arrive with the articulated body.
	Body->AddForce(FootForceN * SimUnits::UEForcePerN);
}

void AFootballPlayer::ApplyBalance()
{
	if (!bGrounded)
	{
		return;
	}
	const double InertiaKgM2 = Body->GetInertiaTensor().X * SimUnits::MPerCm * SimUnits::MPerCm;
	const FVector Spin = Body->GetPhysicsAngularVelocityInRadians();
	const FVector Up = Body->GetUpVector();

	// Lean into the push, as a runner does.
	const FVector Lean = FootForceN / (Profile.MassKg * SimUnits::GravityMps2) * 0.4;
	const FVector TargetUp = (FVector::UpVector + Lean).GetSafeNormal();
	const FVector TiltAxis = FVector::CrossProduct(Up, TargetUp);
	const FVector TiltError = TiltAxis.GetSafeNormal() * FMath::Atan2(TiltAxis.Size(), FVector::DotProduct(Up, TargetUp));
	const FVector TiltSpin(Spin.X, Spin.Y, 0);
	const FVector Torque = (TiltError * FMath::Square(BalanceFrequency) - TiltSpin * 2.0 * BalanceFrequency) * InertiaKgM2;
	const double Strength = Profile.BalanceTorqueNm * LegFreedom * (Stance == EStance::GettingUp ? 2.0 : 1.0);
	Body->AddTorqueInRadians(Torque.GetClampedToMaxSize(Strength) * SimUnits::UETorquePerNm);

	double Turn = -Spin.Z * 6.0;
	if (Stance == EStance::OnFeet && !Intent.Move.IsNearlyZero())
	{
		const double Error = FMath::FindDeltaAngleRadians(Body->GetForwardVector().HeadingAngle(), Intent.Move.HeadingAngle());
		Turn += Error * 40.0;
	}
	const double TurnTorque = FMath::Clamp(Turn * InertiaKgM2 * 0.3, -MaxTurnTorqueNm, MaxTurnTorqueNm);
	Body->AddTorqueInRadians(FVector(0, 0, TurnTorque * SimUnits::UETorquePerNm));
}

void AFootballPlayer::UpdateLegFreedom()
{
	// Arms around the legs stop them from stepping, and stepping is how a player drives and keeps their balance.
	LegFreedom = 1.f;
	for (TActorIterator<AFootballPlayer> It(GetWorld()); It; ++It)
	{
		if (It->WrapTarget == this)
		{
			const double Below = -WrapHeightOn(**It) * SimUnits::MPerCm;
			LegFreedom = FMath::Min(LegFreedom, FMath::Clamp(1.0 - Below / LegHoldM, Shuffle, 1.0));
		}
	}
}

double AFootballPlayer::WrapHeightOn(const AFootballPlayer& Tackler) const
{
	return Body->GetComponentTransform().TransformPosition(Tackler.WrapOnTarget).Z - Body->GetComponentLocation().Z;
}

void AFootballPlayer::ReleaseWrap()
{
	WrapTarget = nullptr;
	NextWrapTime = GetWorld()->GetTimeSeconds() + 0.5;
}

void AFootballPlayer::UpdateWrap()
{
	if (WrapTarget)
	{
		// Arms act as a damped spring that can pull no harder than the grip allows.
		const FTransform Mine = Body->GetComponentTransform();
		const FVector MyHands = Mine.TransformPosition(WrapOnSelf);
		const FVector Hold = WrapTarget->Body->GetComponentTransform().TransformPosition(WrapOnTarget);
		const FVector Stretch = (Hold - MyHands) * SimUnits::MPerCm;

		// A tackler who falls keeps holding on. Only letting go or being overpowered ends it.
		if (!Intent.bWrap || Stretch.Size() > ArmSlipM)
		{
			ReleaseWrap();
			return;
		}
		const FVector Closing = (WrapTarget->Body->GetPhysicsLinearVelocityAtPoint(Hold) - Body->GetPhysicsLinearVelocityAtPoint(MyHands)) * SimUnits::MPerCm;
		const FVector Pull = (Stretch * ArmStiffness + Closing * ArmDamping).GetClampedToMaxSize(Profile.GripForceN) * SimUnits::UEForcePerN;
		Body->AddForceAtLocation(Pull, MyHands);
		WrapTarget->Body->AddForceAtLocation(-Pull, Hold);
		return;
	}

	// One arm is holding the ball, so a carrier cannot wrap anyone up.
	if (!Intent.bWrap || Ball || Stance != EStance::OnFeet || GetWorld()->GetTimeSeconds() < NextWrapTime)
	{
		return;
	}
	double Best = WrapReachCm;
	for (TActorIterator<AFootballPlayer> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - GetActorLocation();
		if (*It != this && To.Size() < Best && FVector::DotProduct(To, Body->GetForwardVector()) > 0)
		{
			Best = To.Size();
			WrapTarget = *It;
		}
	}
	if (WrapTarget)
	{
		// Hands close at the tackler's own height. A low wrap pulls below the runner's weight and takes their legs away.
		FVector Where = (GetActorLocation() + WrapTarget->GetActorLocation()) * 0.5;
		Where.Z = GetActorLocation().Z;
		WrapOnSelf = Body->GetComponentTransform().InverseTransformPosition(Where);
		WrapOnTarget = WrapTarget->Body->GetComponentTransform().InverseTransformPosition(Where);
	}
}

bool AFootballPlayer::TakeBall(AFootball* InBall)
{
	if (Ball || !InBall || InBall->IsHeld() || Stance != EStance::OnFeet)
	{
		return false;
	}
	const FVector Carry = Body->GetComponentTransform().TransformPosition(FVector(18, 30, 8));
	InBall->SetActorLocationAndRotation(Carry, GetActorRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	InBall->GetBody()->SetPhysicsLinearVelocity(Body->GetPhysicsLinearVelocity());
	InBall->SetHeld(true);
	Ball = InBall;

	BallHold = NewObject<UPhysicsConstraintComponent>(this);
	BallHold->SetupAttachment(Body);
	BallHold->RegisterComponent();
	BallHold->SetWorldLocation(Carry);
	BallHold->SetLinearXLimit(LCM_Locked, 0);
	BallHold->SetLinearYLimit(LCM_Locked, 0);
	BallHold->SetLinearZLimit(LCM_Locked, 0);
	BallHold->SetLinearBreakable(true, Profile.BallGripN * SimUnits::UEForcePerN);
	BallHold->SetDisableCollision(true);
	BallHold->SetConstrainedComponents(Body, NAME_None, InBall->GetBody(), NAME_None);
	return true;
}

void AFootballPlayer::DropBall()
{
	if (BallHold)
	{
		BallHold->BreakConstraint();
		BallHold->DestroyComponent();
		BallHold = nullptr;
	}
	if (Ball)
	{
		Ball->SetHeld(false);
		Ball = nullptr;
	}
}

void AFootballPlayer::Throw(float SpeedMps, float LoftDeg)
{
	if (!Ball || Stance != EStance::OnFeet)
	{
		return;
	}
	AFootball* Thrown = Ball;
	DropBall();
	const FRotator Aim(LoftDeg, Body->GetComponentRotation().Yaw, 0);
	Thrown->SetActorLocation(GetActorLocation() + Aim.Vector() * 55 + FVector(0, 0, 65), false, nullptr, ETeleportType::TeleportPhysics);
	Thrown->Launch(Aim.Vector() * SpeedMps * SimUnits::CmPerM + Body->GetPhysicsLinearVelocity(), 10.f);
}

void AFootballPlayer::UpdateBall()
{
	if (Ball)
	{
		if (BallHold && HasBroken(*BallHold))
		{
			DropBall(); // fumble
		}
		return;
	}
	if (Stance != EStance::OnFeet)
	{
		return;
	}
	// Placeholder catch: any loose ball within reach. Hands and catch difficulty come later.
	for (TActorIterator<AFootball> It(GetWorld()); It; ++It)
	{
		if (!It->IsHeld() && It->TimeLoose() > 0.5f && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < BallReachCm)
		{
			TakeBall(*It);
			return;
		}
	}
}

void AFootballPlayer::OnBodyHit(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, FVector, const FHitResult&)
{
	if (Cast<AFootballPlayer>(Other))
	{
		EngagedUntil = GetWorld()->GetTimeSeconds() + 0.15;
	}
}
