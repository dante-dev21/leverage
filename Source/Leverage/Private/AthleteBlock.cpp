// How the athlete blocks: square to an opponent with a wide base and low hips, both hands on the chest plate, short steps under load.
// All of it comes from his own joints and from what his feet get out of the ground. There is no help here, touching someone or not.
#include "Athlete.h"
#include "ArmReach.h"
#include "AthleteParts.h"
#include "Balance.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	struct FTune
	{
		TAutoConsoleVariable<float> Value;
		FTune(const TCHAR* Name, float Start) : Value(Name, Start, TEXT("")) {}
		operator double() const { return Value.GetValueOnGameThread(); }
	};
	FTune StepLasts_{TEXT("lev.b.StepLasts"), 0.2f};
#define StepLasts double(StepLasts_)
	FTune BaseM_{TEXT("lev.b.BaseM"), 0.42f};
#define BaseM double(BaseM_)
	FTune DriveMps_{TEXT("lev.b.DriveMps"), 1.8f};
#define DriveMps double(DriveMps_)
	FTune PushMps_{TEXT("lev.b.PushMps"), 0.7f};
#define PushMps double(PushMps_)
	FTune CentreRate_{TEXT("lev.b.CentreRate"), 4.f};
#define CentreRate double(CentreRate_)
	FTune SideLoad_{TEXT("lev.b.SideLoad"), 0.5f};
#define SideLoad double(SideLoad_)
	FTune LoadSeconds_{TEXT("lev.b.LoadSeconds"), 0.1f};
#define LoadSeconds double(LoadSeconds_)

	// Hands
	FTune FrameN_{TEXT("lev.b.FrameN"), 50.f};
#define FrameN double(FrameN_)
	FTune DriveN_{TEXT("lev.b.DriveN"), 260.f};
#define DriveN double(DriveN_)
	FTune SquareGain_{TEXT("lev.b.SquareGain"), 2.f};
#define SquareGain double(SquareGain_)
	FTune ShortM_{TEXT("lev.b.ShortM"), 0.38f};
#define ShortM double(ShortM_)
	FTune ArmNPerM_{TEXT("lev.b.ArmNPerM"), 800.f};
#define ArmNPerM double(ArmNPerM_)
	FTune CarryShare_{TEXT("lev.b.CarryShare"), 0.7f};
#define CarryShare double(CarryShare_)
	FTune LeanInM_{TEXT("lev.b.LeanInM"), 0.06f};
#define LeanInM double(LeanInM_)
	FTune BesideM_{TEXT("lev.b.BesideM"), 0.18f};
#define BesideM double(BesideM_)
	FTune LiftShare_{TEXT("lev.b.LiftShare"), 0.25f};
#define LiftShare double(LiftShare_)
	FTune ArmPose_{TEXT("lev.b.ArmPose"), 0.6f};
#define ArmPose double(ArmPose_)
	FTune ArmDamping_{TEXT("lev.b.ArmDamping"), 0.05f};
#define ArmDamping double(ArmDamping_)
	FTune InsideM_{TEXT("lev.b.InsideM"), 0.09f};
#define InsideM double(InsideM_)
	FTune PlateLowM_{TEXT("lev.b.PlateLowM"), 0.03f};
#define PlateLowM double(PlateLowM_)
	FTune ArmReachM_{TEXT("lev.b.ArmReachM"), 0.62f};
#define ArmReachM double(ArmReachM_)
	FTune Palm_{TEXT("lev.b.Palm"), 35.f};
#define Palm double(Palm_)
	FTune WristDeg_{TEXT("lev.b.WristDeg"), -45.f};
#define WristDeg double(WristDeg_)

	FTune ClearM_{TEXT("lev.b.ClearM"), 0.07f};
#define ClearM double(ClearM_)
	FTune LeanDeg0_{TEXT("lev.b.LeanDeg0"), 14.f};
#define LeanDeg0 double(LeanDeg0_)

	// When
	FTune SquareUpM_{TEXT("lev.b.SquareUpM"), 2.5f};
#define SquareUpM double(SquareUpM_)       // someone nearer than this is worth squaring up to
	FTune ShuffleMps_{TEXT("lev.b.ShuffleMps"), 2.4f};
#define ShuffleMps double(ShuffleMps_)      // faster than this he runs on: short steps cannot catch it
	FTune TurnRate_{TEXT("lev.b.TurnRate"), 5.f};
#define TurnRate double(TurnRate_)          // rad/s
	FTune HeadingLead_{TEXT("lev.b.HeadingLead"), 0.5f};
#define HeadingLead double(HeadingLead_)     // of the heading over the hips, rad

	// Stance
	FTune StandHipM_{TEXT("lev.b.StandHipM"), 0.94f};
#define StandHipM double(StandHipM_)      // height of the pelvis
	FTune LowHipM_{TEXT("lev.b.LowHipM"), 0.84f};
#define LowHipM double(LowHipM_)        // with the pads all the way down
	FTune LowLeanDeg_{TEXT("lev.b.LowLeanDeg"), 16.f};
#define LowLeanDeg double(LowLeanDeg_)       // more, with the pads all the way down
	FTune SinkRate_{TEXT("lev.b.SinkRate"), 6.f};
#define SinkRate double(SinkRate_)          // per second

	// Steps
	FTune ForwardMps_{TEXT("lev.b.ForwardMps"), 1.6f};
#define ForwardMps double(ForwardMps_)
	FTune SideMps_{TEXT("lev.b.SideMps"), 1.7f};
#define SideMps double(SideMps_)
	FTune BackMps_{TEXT("lev.b.BackMps"), 1.5f};
#define BackMps double(BackMps_)
	FTune PaceRate_{TEXT("lev.b.PaceRate"), 8.f};
#define PaceRate double(PaceRate_)
	FTune DoubleSeconds_{TEXT("lev.b.DoubleSeconds"), 0.06f};
#define DoubleSeconds double(DoubleSeconds_)  // both feet down between two steps
	FTune NarrowestM_{TEXT("lev.b.NarrowestM"), 0.24f};
#define NarrowestM double(NarrowestM_)     // between the feet, so that they never cross
	FTune WidestM_{TEXT("lev.b.WidestM"), 0.85f};
#define WidestM double(WidestM_)
	FTune LegM_{TEXT("lev.b.LegM"), 0.865f};
#define LegM double(LegM_)          // hip to ankle, a little bent
	FTune FootShare_{TEXT("lev.b.FootShare"), 0.85f};
#define FootShare double(FootShare_)      // how much of the standing foot's help to count on when planning a landing
	FTune StepAhead_{TEXT("lev.b.StepAhead"), 0.12f};
#define StepAhead double(StepAhead_)      // the body steps once its balance is this far off the line between its feet, m
	FTune StepAside_{TEXT("lev.b.StepAside"), 0.05f};
#define StepAside double(StepAside_)
	FTune OddStance_{TEXT("lev.b.OddStance"), 0.16f};
#define OddStance double(OddStance_)

	// Pushing on the ground
	FTune PressureGain_{TEXT("lev.b.PressureGain"), 0.8f};
#define PressureGain double(PressureGain_)
	FTune HeightRate_{TEXT("lev.b.HeightRate"), 10.f};
#define HeightRate double(HeightRate_)
	FTune TrunkRate_{TEXT("lev.b.TrunkRate"), 9.f};
#define TrunkRate double(TrunkRate_)
	FTune TrunkInertia_{TEXT("lev.b.TrunkInertia"), 12.f};
#define TrunkInertia double(TrunkInertia_)
	FTune HeelFrom_{TEXT("lev.b.HeelFrom"), 0.22f};
#define HeelFrom double(HeelFrom_)
	FTune FootTwistNm_{TEXT("lev.b.FootTwistNm"), 20.f};
#define FootTwistNm double(FootTwistNm_)
	FTune CoupleN_{TEXT("lev.b.CoupleN"), 150.f};
#define CoupleN double(CoupleN_)
	FTune TurnInertia_{TEXT("lev.b.TurnInertia"), 5.f};
#define TurnInertia double(TurnInertia_)
	FTune TurnNmMost_{TEXT("lev.b.TurnNmMost"), 100.f};
#define TurnNmMost double(TurnNmMost_)
	FTune ToeReach_{TEXT("lev.b.ToeReach"), 0.13f};
#define ToeReach double(ToeReach_)       // how far the pressure under a foot can move from its middle, m
	FTune HeelReach_{TEXT("lev.b.HeelReach"), 0.10f};
#define HeelReach double(HeelReach_)
	FTune EdgeReach_{TEXT("lev.b.EdgeReach"), 0.03f};
#define EdgeReach double(EdgeReach_)
	FTune PoseShare_{TEXT("lev.b.PoseShare"), 0.1f};
#define PoseShare double(PoseShare_)
	FTune SwingDamping_{TEXT("lev.b.SwingDamping"), 0.02f};
#define SwingDamping double(SwingDamping_)
	FTune GripUse_{TEXT("lev.b.GripUse"), 0.8f};
#define GripUse double(GripUse_)         // of how hard he presses down, how hard he may push along the ground
	FTune LoadShare_{TEXT("lev.b.LoadShare"), 0.85f};
#define LoadShare double(LoadShare_)

	FVector2D Clamped(const FVector2D& Vector, double Length)
	{
		return Vector.GetSafeNormal() * FMath::Min(Vector.Size(), Length);
	}
}

bool AAthlete::WantsToBlock(const FSense& Body) const
{
	if (!Intent.bBlock || Ball)
	{
		return false;
	}
	if (bRunning && Body.Velocity.Size2D() > ShuffleMps && InTouch <= 0.f)
	{
		return false;
	}
	return Intent.Move.Size2D() < 0.1 || InTouch > 0.f || FindInFront(SquareUpM);
}

void AAthlete::StartBlock(const FSense& Body)
{
	if (bRunning)
	{
		StopRun(Body);
	}
	bBlocking = true;
	GatherSide = INDEX_NONE;
	Leaning = FVector2D::ZeroVector;
	Pace = Clamped(FVector2D(Body.Velocity), 1.5);
	WasMoving = FVector2D(Body.Velocity);
	WasAt = FVector2D(Body.Mass);
	Pressing = FVector2D(Body.Mass);
	PressingN = 0;
	Crouch = static_cast<float>(FMath::Clamp(Segments()[Pelvis].Centre.Z - (Body.Pelvis.Z - Body.Ground), 0.0, 0.3));
}

FVector2D AAthlete::FeelLoad(const FSense& Body, float DeltaSeconds)
{
	// Whatever the push of the legs should have done to the body and did not, somebody else took. A push on the body acts
	// as if his feet stood somewhere else: that far he has to put them the other way.
	FVector2D Felt = FVector2D::ZeroVector;
	if (InTouch > 0.f && PressingN > 1)
	{
		const FVector2D Gained = (FVector2D(Body.Velocity) - WasMoving) / FMath::Max(DeltaSeconds, 0.001f);
		Felt = (FVector2D(Body.Mass) + WasAt) * 0.5 - Pressing - Gained * (Body.Height * MassKg / PressingN);
		const FVector2D Forward(Heading);
		Felt = Forward * (Felt | Forward) + (Felt - Forward * (Felt | Forward)) * SideLoad;
	}
	// He can lean on someone as far as a leg reaches out behind him, and that is further with the hips low.
	const double Drop = Body.Pelvis.Z - Body.Ground - 0.12;
	const double Reach = FMath::Sqrt(FMath::Max(0.01, LegM * LegM - Drop * Drop));
	Leaning = Clamped(FMath::Lerp(Leaning, Felt, 1 - FMath::Exp(-DeltaSeconds / LoadSeconds)), Reach * LoadShare);
	WasMoving = FVector2D(Body.Velocity);
	WasAt = FVector2D(Body.Mass);
	return Leaning;
}

FVector2D AAthlete::BlockSpeed(const AAthlete* Other, float DeltaSeconds)
{
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	FVector2D Wish = Clamped(FVector2D(Intent.Move), 1);
	if (Wish.Size() < 0.1)
	{
		Wish = FVector2D::ZeroVector;
	}
	const double Ahead = Wish | Forward;
	// Against someone he leans in for more speed than he gets. That is what pushes.
	const double Gives = Other ? (Other->CentreOfMassVelocity() | Heading) * SimUnits::MPerCm : 0;
	const double Way = Ahead < 0 ? BackMps : InTouch > 0.f ? FMath::Clamp(Gives + PushMps, 0.0, DriveMps) : ForwardMps;
	double Aside = (Wish | Right) * SideMps;
	if (Other && InTouch > 0.f && Ahead > 0.3)
	{
		// He keeps the man he drives in the middle, or the two slide off each other.
		const FVector2D Along = Wish.GetSafeNormal();
		const FVector2D To = FVector2D(Other->CentreOfMass() - CentreOfMass()) * SimUnits::MPerCm;
		const FVector2D Beside = To - Along * (To | Along);
		Aside = FMath::Clamp(Aside + (Beside | Right) * CentreRate, -SideMps, SideMps);
	}
	// Feet that stand in front of him cannot at once push him back, so he changes his mind over a step or two.
	Pace += Clamped(Forward * Ahead * Way + Right * Aside - Pace, PaceRate * DeltaSeconds);
	return Pace;
}

FVector2D AAthlete::ChooseBlockStep(const FSense& Body, const FVector2D& Speed, int32 Swing, double SecondsLeft, double& Miss) const
{
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Stance = Body.Foot[1 - Swing];
	const FVector2D Capture = Body.Capture - Leaning;
	const FVector2D Off = Capture - Speed / FMath::Sqrt(SimUnits::GravityMps2 / Body.Height) - Stance;
	const FVector2D Pressure = Stance + (Forward * FMath::Clamp(Off | Forward, -HeelReach, ToeReach) + Right * FMath::Clamp(Off | Right, -EdgeReach, EdgeReach)) * FootShare;

	// A walk repeats itself when each foot lands this far from where the body is about to go: behind it by the way he wants to
	// move, and out to its own side for a wide base.
	const double Whole = StepLasts + DoubleSeconds;
	const double Grows = FMath::Exp(FMath::Sqrt(SimUnits::GravityMps2 / Body.Height) * Whole);
	const FVector2D Then = ::Balance::PredictCapture(Capture, Pressure, Body.Height, SecondsLeft + DoubleSeconds);
	const FVector2D Wanted = Then - Speed * (Whole / (Grows - 1)) + Right * (Outward[Swing] * BaseM / (Grows + 1));

	FVector2D Place = Wanted;
	const double Width = ((Place - Stance) | Right) * Outward[Swing];
	Place += Right * Outward[Swing] * (FMath::Clamp(Width, NarrowestM, WidestM) - Width);
	// A leg reaches further out the lower the hip is.
	const FVector2D HipThen = ::Balance::PredictMass(FVector2D(Body.Mass), FVector2D(Body.Velocity), Pressure + Leaning, Body.Height, SecondsLeft)
		+ FVector2D(Body.Pelvis) - FVector2D(Body.Mass) + Right * (0.1 * Outward[Swing]) + Forward * 0.05;
	const double Drop = Body.Pelvis.Z - Body.Ground - 0.12;
	Place = HipThen + Clamped(Place - HipThen, FMath::Sqrt(FMath::Max(0.04, LegM * LegM - Drop * Drop)));
	Miss = FVector2D::Distance(Place, Wanted);
	return Place;
}

void AAthlete::StartBlockStep(const FSense& Body, const FVector2D& Speed)
{
	StepSeconds = StepLasts;
	double Best = TNumericLimits<double>::Max();
	for (int32 Side = 0; Side < 2; ++Side)
	{
		double Miss = 0;
		const FVector2D Place = ChooseBlockStep(Body, Speed, Side, StepSeconds, Miss);
		// In a walk the feet take turns. Between equally good landings, move the foot that is further from where it belongs.
		const double Cost = Miss + (PlantedTime < 0.15f && Side == LastSwing ? 0.3 : 0) - 0.1 * FVector2D::Distance(Body.Foot[Side], Place);
		if (Cost < Best)
		{
			Best = Cost;
			SwingSide = Side;
			Landing = Place;
		}
	}
	LastSwing = SwingSide;
	SwingStart = Body.Ankle[SwingSide];
	StepTime = 0.f;
}

void AAthlete::Block(const FSense& Body, float DeltaSeconds)
{
	const AAthlete* Other = FindInFront(SquareUpM);
	const FVector To = Other ? (Other->CentreOfMass() - CentreOfMass()).GetSafeNormal2D() : Heading;
	{
		const double Turn = FMath::FindDeltaAngleRadians(Heading.HeadingAngle(), To.HeadingAngle());
		double Step = FMath::Clamp(Turn, -TurnRate * DeltaSeconds, TurnRate * DeltaSeconds);
		const double Ahead = FMath::FindDeltaAngleRadians(Parts[Pelvis]->GetForwardVector().HeadingAngle(), Heading.HeadingAngle());
		Step = FMath::Clamp(Step, FMath::Min(0.0, -HeadingLead - Ahead), FMath::Max(0.0, HeadingLead - Ahead));
		Heading = Heading.RotateAngleAxisRad(Step, FVector::UpVector);
	}
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Load = FeelLoad(Body, DeltaSeconds);
	const FVector2D Speed = BlockSpeed(Other, DeltaSeconds);
	const bool bMoving = Speed.Size() > 0.1;
	const FVector2D Capture = Body.Capture - Load;

	if (SwingSide != INDEX_NONE)
	{
		StepTime += DeltaSeconds;
		const bool bTouching = Body.Sole[SwingSide] - Body.Ground < 0.015;
		if ((StepTime > StepSeconds * 0.6 && bTouching) || StepTime > StepSeconds * 1.6)
		{
			SwingSide = INDEX_NONE;
			PlantedTime = 0.f;
		}
		else if (StepTime < StepSeconds * 0.8)
		{
			double Miss = 0;
			Landing = ChooseBlockStep(Body, Speed, SwingSide, StepSeconds - StepTime, Miss);
		}
	}
	else
	{
		PlantedTime += DeltaSeconds;
		const FVector2D Off = Capture - FMath::ClosestPointOnSegment2D(Capture, Body.Foot[0], Body.Foot[1]);
		const FVector2D Stance = Body.Foot[1] - Body.Foot[0];
		const bool bOutside = FMath::Abs(Off | Forward) > StepAhead || FMath::Abs(Off | Right) > StepAside;
		const bool bOdd = FVector2D(Stance | Forward, (Stance | Right) - BaseM).Size() > OddStance && PlantedTime > 0.4f;
		if (PlantedTime > DoubleSeconds && (bMoving || bOutside || bOdd))
		{
			StartBlockStep(Body, Speed);
		}
	}
	PoseBlock(Body, Speed, DeltaSeconds);
}

void AAthlete::PoseBlock(const FSense& Body, const FVector2D& Speed, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const bool bStepping = SwingSide != INDEX_NONE;
	const double Low = FMath::Clamp(Intent.PadLevel, 0.f, 1.f);
	bAlert = false;
	const double Hips = FMath::Lerp(StandHipM, LowHipM, Low);
	Crouch = FMath::FInterpTo(Crouch, static_cast<float>(Plan[Pelvis].Centre.Z - Hips), DeltaSeconds, SinkRate);
	Lowered = Plan[Pelvis].Centre.Z - Hips;
	const double LeanDeg = LeanDeg0 + LowLeanDeg * Low;

	const FQuat PelvisAim = FRotationMatrix::MakeFromXZ(Heading, FVector::UpVector).ToQuat() * FQuat(FVector::RightVector, FMath::DegreesToRadians(LeanDeg * 0.5));
	const FQuat PelvisNow = Parts[Pelvis]->GetComponentQuat();
	const FVector2D Ride(Body.Pelvis);
	FVector PelvisSpot(Ride, Body.Ground + Plan[Pelvis].Centre.Z - Crouch);
	const double AnkleHeight = Body.Ground + Plan[FootL].Joint.Z;
	const FVector2D ToAnkle = Forward * (Plan[FootL].Joint.X - Plan[FootL].Centre.X);
	const double SecondsLeft = bStepping ? FMath::Max(0.0f, StepSeconds - StepTime) : 0.0;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Sink as far as the legs need to reach the ground.
		const bool bSwing = Side == SwingSide;
		const FVector HipOffset = PelvisAim.RotateVector(Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre);
		const FVector2D HipThen = (bSwing ? Ride + FVector2D(Body.Velocity) * SecondsLeft : Ride) + FVector2D(HipOffset);
		const double Across = FVector2D::Distance(HipThen, bSwing ? Landing + ToAnkle : FVector2D(Body.Ankle[Side]));
		const double Tallest = AnkleHeight + FMath::Sqrt(FMath::Max(0.0, FMath::Square(LegM + 0.02) - Across * Across)) - HipOffset.Z;
		PelvisSpot.Z = FMath::Max(Body.Ground + LowHipM - 0.12, FMath::Min(PelvisSpot.Z, Tallest));
	}

	// Press on the ground where it moves the body the wanted way, or back to the middle of the stance.
	const FVector2D Capture = Body.Capture - Leaning;
	const double Tips = FMath::Sqrt(SimUnits::GravityMps2 / Body.Height);
	const FVector2D Support = bStepping ? Body.Foot[1 - SwingSide] : (Body.Foot[0] + Body.Foot[1]) * 0.5;
	const FVector2D Press = Capture + (Speed.Size() < 0.1 ? (Capture - Support) * PressureGain : -Speed / Tips);
	const FVector2D Span = Body.Foot[1] - Body.Foot[0];
	const double OnRight = bStepping ? 1 - SwingSide : FMath::Clamp(((Press - Body.Foot[0]) | Span) / FMath::Max(Span.SizeSquared(), 0.01), 0.0, 1.0);
	const double Share[2] = {1 - OnRight, OnRight};
	const FVector2D Off = Press - (Body.Foot[0] + Span * OnRight);
	const FVector2D UnderFoot = Forward * FMath::Clamp(Off | Forward, -HeelReach, ToeReach) + Right * FMath::Clamp(Off | Right, -EdgeReach, EdgeReach);

	// With the hips far ahead of a foot its heel comes up, and it pushes with the toes.
	double Heel[2];
	FVector2D Spot[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const double Past = ((Ride - FVector2D(Body.Ankle[Side])) | Forward) + 0.02;
		Heel[Side] = FMath::Clamp((Past - HeelFrom) / 0.35, 0.0, 1.0);
		const FVector2D OnToes = Forward * FMath::Max(UnderFoot | Forward, FMath::Lerp(-HeelReach, 0.12, FMath::Min(1.0, Heel[Side] * 3))) + Right * (UnderFoot | Right);
		Spot[Side] = Body.Foot[Side] + OnToes;
	}
	const FVector2D Pressure = Spot[0] * Share[0] + Spot[1] * Share[1];

	const double Weight = MassKg * SimUnits::GravityMps2;
	const double Up = FMath::Clamp(MassKg * (SimUnits::GravityMps2 + HeightRate * HeightRate * (PelvisSpot.Z - Body.Pelvis.Z) - 2 * HeightRate * Body.Velocity.Z), 0.3 * Weight, 2.2 * Weight);
	FQuat ToAim = PelvisAim * PelvisNow.Inverse();
	ToAim.EnforceShortestArcWith(FQuat::Identity);
	const FVector Level = (ToAim.ToRotationVector() * TrunkRate * TrunkRate - Parts[Pelvis]->GetPhysicsAngularVelocityInRadians() * 2 * TrunkRate) * TrunkInertia;
	// What tips the body about its feet, less what the other one's push takes off that, higher up.
	const double HandHeight = FMath::Max(0.6, (Parts[HandL]->GetComponentLocation().Z + Parts[HandR]->GetComponentLocation().Z) * 0.5 * SimUnits::MPerCm - Body.Ground);
	const FVector2D Tip = (FVector2D(Body.Mass) - Pressure - Leaning) * (Up / Body.Height) + Leaning * (Up / HandHeight);
	const FVector2D Along = Clamped(Tip + FVector2D(-Level.Y, Level.X) / Body.Height, Up * GripUse);
	// To face the man in front he needs this much turning, and a push that does not go through his middle already turns him.
	const double Round = FMath::FindDeltaAngleRadians(Parts[Pelvis]->GetForwardVector().HeadingAngle(), Heading.HeadingAngle());
	const double Wanted = FMath::Clamp((Round * TrunkRate * TrunkRate - Parts[Pelvis]->GetPhysicsAngularVelocityInRadians().Z * 2 * TrunkRate) * TurnInertia, -TurnNmMost, TurnNmMost);
	const FVector2D Arm = Pressure - FVector2D(Body.Mass);
	// One foot can hardly twist on the grass, or it spins. But it stands to one side of him, so pushing it back or forward turns him.
	// Two feet do the same with one push each way.
	const double Twist = bStepping ? FMath::Clamp(Wanted, -FootTwistNm, FootTwistNm) : 0;
	const double Missing = Wanted - Twist - FVector2D::CrossProduct(Arm, Along);
	const double Beside = bStepping ? Outward[1 - SwingSide] * FMath::Max(0.12, FMath::Abs(Arm | Right)) : 0;
	const double Couple = bStepping ? 0 : FMath::Clamp(Missing / FMath::Max(0.2, Span | Right), -CoupleN, CoupleN);
	const FVector2D Turned = bStepping ? Forward * FMath::Clamp(-Missing / Beside, -CoupleN, CoupleN) : FVector2D::ZeroVector;
	const FVector Push(Clamped(Along + Turned, Up * GripUse), Up);
	Pressing = Pressure;
	PressingN = Up;
	// His hands push as hard as his weight ahead of his feet can hold against. Pushed back over them, he pushes less and gets time to step.
	const double Ahead = (FVector2D(Body.Mass) - (Body.Foot[0] + Body.Foot[1]) * 0.5) | Forward;
	const double Into = FMath::Clamp(FVector2D(Intent.Move) | Forward, 0.0, 1.0);
	HandsN = 2 * FMath::Clamp((Ahead + LeanInM * Into) * CarryShare * Weight / HandHeight * 0.5, FrameN, DriveN);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Side == SwingSide || Share[Side] > 0.2 || PlantedTime == 0.f)
		{
			StandingSpot[Side] = FVector2D(Body.Ankle[Side]);
		}
		const FVector HipOffset = Plan[Thighs[Side]].Joint - Plan[Pelvis].Centre;
		if (Side != SwingSide)
		{
			const double Pitch = FMath::DegreesToRadians(40) * Heel[Side];
			const FVector Hip = PelvisSpot + PelvisAim.RotateVector(HipOffset);
			const double HoldPose = FMath::Max(PoseShare, 1 - 3 * Share[Side]);
			PushLeg(Side, PelvisAim, Hip, FVector(StandingSpot[Side], FMath::Max(AnkleHeight, Body.Ankle[Side].Z)), FVector(Spot[Side], Body.Ground), Push * Share[Side] - Heading * (Couple * Outward[Side]), HoldPose, DeltaSeconds, FlatFoot() * FQuat(FVector::RightVector, Pitch), FVector(0, 0, Twist));
			continue;
		}
		const double Progress = (StepTime + SwingDamping) / StepSeconds;
		const FVector2D Across = FMath::Lerp(FVector2D(SwingStart), Landing + ToAnkle, FMath::SmoothStep(0.0, 0.9, Progress));
		const double Lift = Progress < 0.95 ? ClearM * FMath::Sin(PI * Progress / 0.95) : -0.03;
		const FVector Hip = Body.Pelvis + PelvisNow.RotateVector(HipOffset) + Body.Velocity * SwingDamping;
		AimLeg(Side, PelvisNow, Hip, FVector(Across, AnkleHeight + Lift), FlatFoot());
	}
	AimJoint(Abdomen, LeanDeg * 0.3, 0);
	AimJoint(Chest, LeanDeg * 0.2, 0);
	AimJoint(Head, -LeanDeg, 0);
}

void AAthlete::PushArm(int32 Side, const FVector& Hand, const FVector& ElbowSide, const FVector& ForceN, double HoldPose, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FSegmentPlan& Upper = Plan[UpperArms[Side]];
	const FSegmentPlan& Lower = Plan[Forearms[Side]];
	const ArmReach::FArmPose Arm = ArmReach::SolveArm(Shoulder(Side), Hand, ElbowSide, Upper.Joint.Z - Lower.Joint.Z, Lower.Joint.Z - Plan[Hands[Side]].Centre.Z);
	const ESegment Chain[2] = {UpperArms[Side], Forearms[Side]};
	const FQuat Poses[2] = {Parts[Chest]->GetComponentQuat().Inverse() * Arm.UpperArm, Arm.UpperArm.Inverse() * Arm.Forearm * FQuat(FVector::UpVector, FMath::DegreesToRadians(Palm * Outward[Side]))};
	const FVector Pressed = Parts[Hands[Side]]->GetComponentLocation() * SimUnits::MPerCm;
	for (int32 Link = 0; Link < 2; ++Link)
	{
		const FSegmentPlan& Segment = Plan[Chain[Link]];
		const FTransform Bone = Parts[Chain[Link]]->GetComponentTransform();
		const FQuat Parent = Parts[Segment.Parent]->GetComponentQuat();
		const FVector JointSpot = Bone.GetLocation() * SimUnits::MPerCm + Bone.GetRotation().RotateVector(Segment.Joint - Segment.Centre);
		const FVector TorqueNm = FVector::CrossProduct(Pressed - JointSpot, ForceN);
		// As in PushLeg, aim from where the joint will be halfway through the frame.
		const FVector Spin = Parts[Chain[Link]]->GetPhysicsAngularVelocityInRadians() - Parts[Segment.Parent]->GetPhysicsAngularVelocityInRadians();
		const FQuat Now = FQuat::MakeFromRotationVector(Parent.UnrotateVector(Spin) * (0.5 * DeltaSeconds)) * Parent.Inverse() * Bone.GetRotation();
		FQuat ToPose = Poses[Link] * Now.Inverse();
		ToPose.EnforceShortestArcWith(FQuat::Identity);
		AimJoint(Chain[Link], FQuat::MakeFromRotationVector(Parent.UnrotateVector(TorqueNm) / Segment.StiffnessNm + ToPose.ToRotationVector() * HoldPose) * Now, 1, ArmDamping);
	}
	AimJoint(Hands[Side], WristDeg, 0);
}

void AAthlete::BlockArm(int32 Side, float DeltaSeconds)
{
	const AAthlete* Other = FindInFront(SquareUpM);
	const FTransform Trunk = Parts[Chest]->GetComponentTransform();
	const FVector Ready = Trunk.TransformPositionNoScale(FVector(38, 13 * Outward[Side], 6)) * SimUnits::MPerCm;
	const FVector From = Shoulder(Side);
	const FVector Down = Trunk.TransformVectorNoScale(FVector(0, 0.35 * Outward[Side], -1));
	if (!Other)
	{
		PushArm(Side, Ready, Down, FVector::ZeroVector, 1, DeltaSeconds);
		return;
	}
	// Both hands go inside, on the chest plate. There they push, and up a little. The elbows stay low and bent.
	const FVector Where = Other->Parts[Chest]->GetComponentLocation();
	const FOpponent Seen = Face(*Other, Where);
	const FVector Plate = Where * SimUnits::MPerCm - Seen.Forward * 0.15 + Seen.Right * Outward[Side] * InsideM - FVector(0, 0, PlateLowM);
	if (FVector::DotProduct(Plate - From, Seen.Forward) > ArmReachM)
	{
		PushArm(Side, Ready, Down, FVector::ZeroVector, 1, DeltaSeconds);
		return;
	}
	const FVector Hand = Parts[Hands[Side]]->GetComponentLocation() * SimUnits::MPerCm;
	if (FMath::Abs(FVector::DotProduct(Hand - Plate, Seen.Right)) > BesideM)
	{
		// It slid off him. It comes back before it goes in again.
		PushArm(Side, Ready, Down, FVector::ZeroVector, 1, DeltaSeconds);
		return;
	}
	const double On = 1 - FMath::SmoothStep(0.04, 0.12, FVector::DotProduct(Plate - Hand, Seen.Forward));
	// A push with the right hand turns him to the right, so he squares himself up with the hand that turns him back.
	const double Round = FMath::FindDeltaAngleRadians(Trunk.GetRotation().GetForwardVector().HeadingAngle(), Heading.HeadingAngle()) * Outward[Side];
	// Arms that are pressed together push back harder, like springs.
	const double Bent = FMath::Clamp(ShortM - FVector::DotProduct(Plate - From, Seen.Forward), 0.0, 0.2) * ArmNPerM;
	const FVector ForceN = (Seen.Forward + FVector(0, 0, LiftShare)) * ((HandsN * 0.5 * FMath::Clamp(1 + SquareGain * Round, 0.2, 1.8) + Bent) * On);
	PushArm(Side, Plate, Seen.Right * Outward[Side] * 0.35 - Seen.Up, ForceN, FMath::Lerp(1.0, ArmPose, On), DeltaSeconds);
}
