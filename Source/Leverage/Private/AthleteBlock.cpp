// How the athlete blocks: square to an opponent with a wide base and low hips, both hands on the chest plate, short steps under load.
// All of it comes from his own joints and from what his feet get out of the ground. There is no help here, touching someone or not.
#include "Athlete.h"
#include "ArmReach.h"
#include "AthleteParts.h"
#include "Balance.h"
#include "SimUnits.h"
#include "Components/PrimitiveComponent.h"

using namespace BodyPlan;
using namespace AthleteParts;

namespace
{
	// When
	constexpr double SquareUpM = 2.5;   // someone nearer than this is worth squaring up to
	constexpr double ShuffleMps = 2.4;  // faster than this he runs on: short steps cannot catch it
	constexpr double TurnRate = 5;      // rad/s
	constexpr double HeadingLead = 0.5; // of the heading over the hips, rad

	// Stance
	constexpr double StandHipM = 0.94;  // height of the pelvis
	constexpr double LowHipM = 0.84;    // with the pads all the way down
	constexpr double StandLeanDeg = 14; // of the trunk
	constexpr double LowLeanDeg = 16;   // more, with the pads all the way down
	constexpr double DriveHipM = 0.9;   // the same two for a carrier who drives on: he leans under the push, and keeps his knees straight enough to push back
	constexpr double DriveLeanDeg = 40;
	constexpr double SinkRate = 6;      // per second
	constexpr double BackGain = 1.4;    // how much harder the trunk works against being folded, degrees for a degree

	// Steps
	constexpr double StepLasts = 0.2;      // s
	constexpr double DoubleSeconds = 0.06; // both feet down between two steps
	constexpr double BaseM = 0.42;         // between the feet
	constexpr double NarrowestM = 0.24;    // so that they do not cross
	constexpr double WidestM = 0.85;
	constexpr double ForwardMps = 1.6;
	constexpr double SideMps = 0.8;        // any faster and he trips over his own feet when he turns back
	constexpr double BackMps = 1.5;
	constexpr double DriveMps = 1.2;       // with someone in front of him
	constexpr double PushMps = 0.7;        // faster than the other one gives way. That is what pushes
	constexpr double PaceRate = 5;         // m/s in a second
	constexpr double SidePaceRate = 3.5;   // a foot no further out than this can push him sideways no harder
	constexpr double FlatM = 0.3;          // how far out from the hip a foot may land. The ankle rolls only 15 degrees
	constexpr double CentreRate = 4;       // how fast he moves back in front of the man he drives, per second
	constexpr double LegM = 0.865;         // hip to ankle, a little bent
	constexpr double ClearM = 0.07;        // how high a foot is lifted
	constexpr double FootShare = 0.85;     // how much of the standing foot's help to count on when planning a landing
	constexpr double StepAhead = 0.12;     // the body steps once its balance is this far off the line between its feet, m
	constexpr double StepAside = 0.05;
	constexpr double OddStance = 0.16;     // further than this from a good base he puts his feet right, m
	constexpr double SwingDamping = 0.02;  // s

	// Driving on with the ball
	constexpr double DriveFromPads = 0.5;   // pad level
	constexpr double DriveBelowMps = 2.4;   // faster than this he runs, and so does someone who was running when he was hit
	constexpr double RunAgainMps = 3;       // once he drives, this much
	constexpr double DriveOnMps = 2.5;      // the most he steps for
	constexpr double DriveOnPushMps = 0.8;  // faster than he goes. That is what pushes

	// Pushing on the ground
	constexpr double PressureGain = 0.8;
	constexpr double HeightRate = 10;    // per second
	constexpr double TrunkRate = 9;      // per second
	constexpr double TrunkInertia = 12;  // kg m2
	constexpr double TurnInertia = 5;    // kg m2
	constexpr double TurnNmMost = 100;
	constexpr double FootTwistNm = 20;   // more than this and the foot spins
	constexpr double CoupleN = 150;      // of push back or forward to turn with
	constexpr double ToeReach = 0.13;    // how far the pressure under a foot can move from its middle, m
	constexpr double HeelReach = 0.1;
	constexpr double EdgeReach = 0.03;
	constexpr double HeelFrom = 0.22;    // with the hips this far ahead of a foot its heel comes up, m
	constexpr double PoseShare = 0.1;    // how firmly a pushing leg also keeps its shape
	constexpr double GripUse = 0.8;      // of how hard he presses down, how hard he may push along the ground

	// Leaning on someone
	constexpr double LoadSeconds = 0.1; // over which he feels a push
	constexpr double SideLoad = 0.5;    // share of a push from the side that he leans against
	constexpr double LoadShare = 0.85;  // of how far a leg reaches out behind him

	// Hands
	constexpr double FrameN = 50;       // a hand pushes at least this hard
	constexpr double DriveN = 260;      // and at most this hard
	constexpr double CarryShare = 0.7;  // of what his stance can hold against
	constexpr double LeanInM = 0.06;    // further ahead of his feet when he means to drive
	constexpr double LiftShare = 0.1;   // a little upwards
	constexpr double SquareGain = 2;    // how much more the hand pushes that squares him up, per rad
	constexpr double ShortM = 0.38;     // arms shorter than this push back like springs
	constexpr double ArmNPerM = 800;
	constexpr double ArmPose = 0.6;     // how firmly a pushing arm also keeps its shape
	constexpr double ArmDamping = 0.05; // s
	constexpr double InsideM = 0.09;    // from the middle of the chest plate
	constexpr double PlateLowM = 0.03;  // below its middle
	constexpr double BesideM = 0.18;    // a hand this far beside its place has slid off
	constexpr double ArmReachM = 0.62;
	constexpr double PalmDeg = 35;      // turned in
	constexpr double WristDeg = -45;    // bent back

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
	// With nobody in front of him any more, or only someone who lies there, he runs on.
	const AAthlete* Other = FindInFront(SquareUpM);
	return Intent.Move.Size2D() < 0.1 || (Other && Other->bUp);
}

bool AAthlete::WantsToDrive(const FSense& Body) const
{
	// Running needs a trunk that is helped to stay level, and there is no help in a hit. A blocker's stance needs none: he feels the
	// push and puts his feet that much further back. How far they reach back depends on how low his hips are.
	// Someone who runs into the hit does better to run on, though: the short steps throw away the speed he brings.
	const double Mps = Body.Velocity.Size2D();
	return Ball && Intent.PadLevel >= DriveFromPads && Intent.Move.Size2D() > 0.1 && InTouch > 0.f && (bDriving ? Mps < RunAgainMps : !bRunning && Mps < DriveBelowMps);
}

void AAthlete::StartBlock(const FSense& Body)
{
	if (bRunning)
	{
		StopRun(Body);
	}
	bBlocking = true;
	GatherSide = INDEX_NONE;
	Loaded = FVector2D::ZeroVector;
	Pace = Clamped(FVector2D(Body.Velocity), bDriving ? DriveOnMps : 1.5);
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
	Loaded = Clamped(FMath::Lerp(Loaded, Felt, 1 - FMath::Exp(-DeltaSeconds / LoadSeconds)), Reach * LoadShare);
	WasMoving = FVector2D(Body.Velocity);
	WasAt = FVector2D(Body.Mass);
	return Loaded;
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
	if (bDriving)
	{
		// He goes where he wants to, whoever is in the way, and up to a jog wants a little more speed than he has.
		const double Has = FMath::Max(0.0, (CentreOfMassVelocity() | Heading) * SimUnits::MPerCm);
		Pace += Clamped(Forward * (Ahead * FMath::Min(Has + DriveOnPushMps, DriveOnMps)) + Right * ((Wish | Right) * SideMps) - Pace, PaceRate * DeltaSeconds);
		return Pace;
	}
	// Against someone he leans in for more speed than he gets. That is what pushes.
	const double Gives = Other ? (Other->CentreOfMassVelocity() | Heading) * SimUnits::MPerCm : 0;
	const double Way = Ahead < 0 ? BackMps : InTouch > 0.f ? FMath::Min(FMath::Max(Gives, 0.0) + PushMps, DriveMps) : ForwardMps;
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
	const FVector2D Change = Forward * Ahead * Way + Right * Aside - Pace;
	Pace += Forward * FMath::Clamp(Change | Forward, -PaceRate * DeltaSeconds, PaceRate * DeltaSeconds) + Right * FMath::Clamp(Change | Right, -SidePaceRate * DeltaSeconds, SidePaceRate * DeltaSeconds);
	return Pace;
}

FVector2D AAthlete::ChooseBlockStep(const FSense& Body, const FVector2D& Speed, int32 Swing, double SecondsLeft, double& Miss) const
{
	const FVector2D Forward(Heading);
	const FVector2D Right(-Heading.Y, Heading.X);
	const FVector2D Stance = Body.Foot[1 - Swing];
	const FVector2D Capture = Body.Capture - Loaded;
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
	const FVector2D HipThen = ::Balance::PredictMass(FVector2D(Body.Mass), FVector2D(Body.Velocity), Pressure + Loaded, Body.Height, SecondsLeft)
		+ FVector2D(Body.Pelvis) - FVector2D(Body.Mass) + Right * (0.1 * Outward[Swing]) + Forward * 0.05;
	const double Drop = Body.Pelvis.Z - Body.Ground - 0.12;
	Place = HipThen + Clamped(Place - HipThen, FMath::Sqrt(FMath::Max(0.04, LegM * LegM - Drop * Drop)));
	// An ankle rolls only so far. With the foot much further out than that it stands on its edge and spins.
	const double Out = ((Place - HipThen) | Right) * Outward[Swing];
	Place -= Right * Outward[Swing] * FMath::Max(0.0, Out - FlatM);
	Miss = FVector2D::Distance(Place, Wanted);
	return Place;
}

void AAthlete::StartBlockStep(const FSense& Body, const FVector2D& Speed)
{
	StepSeconds = static_cast<float>(StepLasts);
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
	const FVector To = bDriving ? Intent.Move.GetSafeNormal2D() : Other ? (Other->CentreOfMass() - CentreOfMass()).GetSafeNormal2D() : Heading;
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
	const double Hips = FMath::Lerp(StandHipM, bDriving ? DriveHipM : LowHipM, Low);
	Crouch = FMath::FInterpTo(Crouch, static_cast<float>(Plan[Pelvis].Centre.Z - Hips), DeltaSeconds, SinkRate);
	Lowered = Plan[Pelvis].Centre.Z - Hips;
	const double LeanDeg = StandLeanDeg + (bDriving ? DriveLeanDeg : LowLeanDeg) * Low;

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
	const FVector2D Capture = Body.Capture - Loaded;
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
	const FVector2D Tip = (FVector2D(Body.Mass) - Pressure - Loaded) * (Up / Body.Height) + Loaded * (Up / HandHeight);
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
	// The lighter foot sets how much: it can only push along the ground while it is pressed down.
	const double MostCouple = FMath::Min(CoupleN, GripUse * Up * FMath::Min(Share[0], Share[1]));
	const double Couple = bStepping ? 0 : FMath::Clamp(Missing / FMath::Max(0.2, Span | Right), -MostCouple, MostCouple);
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
	// He keeps his back firm: the more a push folds him forward, the harder the trunk works against it.
	const FVector Spine = Parts[Chest]->GetUpVector();
	const double Folded = FMath::RadiansToDegrees(FMath::Atan2(Spine | Heading, Spine.Z)) - LeanDeg;
	const double Hold = FMath::Clamp(Folded * BackGain, -40.0, 40.0);
	AimJoint(Abdomen, LeanDeg * 0.3 - Hold, 0);
	AimJoint(Chest, LeanDeg * 0.2 - Hold, 0);
	AimJoint(Head, -LeanDeg, 0);
}

void AAthlete::PushArm(int32 Side, const FVector& Hand, const FVector& ElbowSide, const FVector& ForceN, double HoldPose, float DeltaSeconds)
{
	const TConstArrayView<FSegmentPlan> Plan = Segments();
	const FSegmentPlan& Upper = Plan[UpperArms[Side]];
	const FSegmentPlan& Lower = Plan[Forearms[Side]];
	const ArmReach::FArmPose Arm = ArmReach::SolveArm(Shoulder(Side), Hand, ElbowSide, Upper.Joint.Z - Lower.Joint.Z, Lower.Joint.Z - Plan[Hands[Side]].Centre.Z);
	const ESegment Chain[2] = {UpperArms[Side], Forearms[Side]};
	const FQuat Poses[2] = {Parts[Chest]->GetComponentQuat().Inverse() * Arm.UpperArm, Arm.UpperArm.Inverse() * Arm.Forearm * FQuat(FVector::UpVector, FMath::DegreesToRadians(PalmDeg * Outward[Side]))};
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
	// An arm that straightens pushes along itself. From below that lifts the other one off his feet, from above it only leans on him.
	const FVector Straight = FVector::VectorPlaneProject(Plate - From, Seen.Right).GetSafeNormal(UE_SMALL_NUMBER, Seen.Forward);
	const FVector ForceN = (Straight + FVector(0, 0, LiftShare)) * ((HandsN * 0.5 * FMath::Clamp(1 + SquareGain * Round, 0.2, 1.8) + Bent) * On);
	PushArm(Side, Plate, Seen.Right * Outward[Side] * 0.35 - Seen.Up, ForceN, FMath::Lerp(1.0, ArmPose, On), DeltaSeconds);
}
