#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Balance.h"
#include "BodyPlan.h"
#include "PlayerIntent.h"
#include "Athlete.generated.h"

class AFootball;
class FAthletePads;
class UAthleteSkin;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPhysicsConstraintComponent;
class UPrimitiveComponent;

/**
 * An athlete made of 16 rigid parts and 15 joints driven by muscles with limited strength.
 * Standing, stepping and falling, nothing holds the body up except its own legs pushing on the ground. When its weight is about
 * to leave its feet, it swings a leg to where it can catch itself. On the run it still needs a limited push and turn on its trunk
 * that do not come from its legs: see "The help" in docs/PHYSICS.md. There is none of it while two athletes touch.
 * The code is in eleven files: Athlete.cpp (parts, joints, muscles), AthleteLegs.cpp (standing and stepping), AthleteRun.cpp, AthletePosture.cpp (head, trunk, arm swing), AthleteArms.cpp, AthleteGrip.cpp, AthletePads.cpp (pads and flesh that give), AthleteStiffArm.cpp, AthleteBlock.cpp, AthleteRise.cpp (falling and getting up) and AthleteLook.cpp.
 */
UCLASS()
class LEVERAGE_API AAthlete : public APawn
{
	GENERATED_BODY()

public:
	AAthlete();

	virtual void Tick(float DeltaSeconds) override;

	/** Pushes the chest the way hands would: spread over a fraction of a second. */
	void Shove(const FVector& Direction, float ImpulseNs);

	/** False once balance is lost, until the body is back on its feet. */
	bool IsUp() const { return bUp; }
	/** True from the first fall on, also when the athlete is back on his feet. */
	bool HasFallen() const { return bFallen; }
	/** What a referee calls down: something other than a hand or a foot has touched the ground, or the body has lain on someone for a while. */
	bool IsDown() const { return bTouchedDown || (!bUp && FallTime > LimpAfterSeconds * 0.5f); }
	/** The ground this body has touched so far, with hands and feet too: from corner to corner, cm. */
	const FBox2D& GetTrodden() const { return Trodden; }
	bool IsStepping() const { return SwingSide != INDEX_NONE; }
	/** Steps taken to catch a fall. Tidying up the stance afterwards does not count. */
	int32 StepsTaken() const { return Steps; }

	FVector CentreOfMass() const;
	FVector CentreOfMassVelocity() const;
	/** Where the feet would have to be to come to rest, relative to where they are. Body axes, metres. */
	FVector2D BalanceError() const { return Balance; }
	double BendDeg(BodyPlan::ESegment Segment) const;
	UPrimitiveComponent* GetPart(BodyPlan::ESegment Segment) const { return Parts[Segment]; }
	/** How far he has come with getting up: 0 when he does not try, then 1 to 5 for the parts of it. */
	int32 RisePart() const { return static_cast<int32>(Rising); }
	/** What a joint pushes its bone with while he gets up, besides holding a pose. N·m, and zero at any other time. */
	const FVector& WorkingNm(BodyPlan::ESegment Segment) const { return Working[Segment]; }

	/** Tucks the ball under the nearer free arm. It stays there until something pulls it away harder than the ball grip. */
	bool TakeBall(AFootball* InBall);
	void DropBall();
	AFootball* GetBall() const { return Ball; }

	/** Hands that have closed on another athlete. Only a hand or forearm that touched them can hold on. */
	int32 HandsHolding() const;
	bool IsWrapping() const { return HandsHolding() > 0; }
	bool IsBlocking() const { return bBlocking; }
	bool IsInTouch() const { return InTouch > 0.f; }
	FVector2D BlockLoad() const { return Loaded; }
	AAthlete* GetHeld() const { return IsWrapping() ? WrapTarget.Get() : nullptr; }
	/** The part of the other athlete that a hand holds, or INDEX_NONE for an empty hand. */
	int32 HeldPart(int32 Side) const { return Grips[Side] ? HeldParts[Side] : INDEX_NONE; }
	/** The most a hand can hold on to what it has hold of. Pulled harder, it slips. */
	double HoldLimitN(int32 Side) const;
	/** How hard a hand really pulls on what it holds, as the physics felt it in its last step. */
	FVector HoldForceN(int32 Side) const;
	/** Whether a closed hand is being dragged along what it holds. */
	bool IsSlipping(int32 Side) const { return Grips[Side] && bSlipping[Side]; }
	/** The spot a hand holds, and the way straight off the skin there. */
	FTransform HoldSpot(int32 Side) const;

	/** Any push on the body that did not come through its joints or from touching something, averaged over the last frame. Zero means every step is real. */
	FVector HelpForceN() const { return HelpN; }
	FVector HelpTorqueNm() const { return HelpNm; }
	/** The push of lev.Push, on all of the body, over the last frame. It comes from nowhere, and is not in HelpForceN. */
	FVector PushForceN() const { return PushedN; }
	/** What the leg on the ground works to push the body with on the run. Zero in the air and once he falls. */
	FVector LegPushN() const { return LegN; }

	/** What the body weighs. Profile.MassKg follows this. */
	UPROPERTY(EditAnywhere) float MassKg = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FAthleteProfile Profile;
	UPROPERTY(EditAnywhere) FLinearColor JerseyColor = FLinearColor(0.01f, 0.22f, 0.22f);
	UPROPERTY(EditAnywhere) FLinearColor TrimColor = FLinearColor(0.75f, 0.7f, 0.58f); // number, stripes, cuffs
	UPROPERTY(EditAnywhere) FLinearColor PantsColor = FLinearColor(0.46f, 0.36f, 0.22f);
	UPROPERTY(EditAnywhere) FLinearColor HelmetColor = FLinearColor(0.10f, 0.008f, 0.022f);
	UPROPERTY(EditAnywhere) FLinearColor SkinColor = FLinearColor(0.24f, 0.115f, 0.065f);
	UPROPERTY(EditAnywhere, meta = (ClampMin = 0, ClampMax = 99)) int32 JerseyNumber = 27;
	/** Call after changing colours or the number of an athlete that is already on the field. */
	void PaintLook();
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FPlayerIntent Intent;

	virtual void NotifyHit(UPrimitiveComponent* MyPart, AActor* Touched, UPrimitiveComponent* TheirPart, bool bSelfMoved, FVector Location, FVector Normal, FVector Impulse, const FHitResult& Hit) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FShove
	{
		FVector ForceN;
		float SecondsLeft;
	};

	static constexpr double DampingTime = 0.1; // of a joint holding a pose, seconds
	static constexpr float LimpAfterSeconds = 2.f; // of falling
	static constexpr float InTouchSeconds = 0.25f; // a contact counts this long, because bodies bounce

	/** What the body can feel, in metres. Sides are 0 for left and 1 for right. */
	struct FSense
	{
		FVector Mass;
		FVector Velocity;
		FVector Pelvis;
		FVector2D Capture;
		FVector2D Foot[2];
		FVector Ankle[2];
		double Sole[2];
		double Ground;
		double Height;
	};

	void CreateLook();
	void ConnectJoint(int32 Index);
	/** The most a joint can turn its bone with, one way or the other. */
	double StrengthNm(int32 Index, bool bBending) const;
	void PlantFeet();
	/** On the run, legs brush past each other and arms past the hips. The body does not steer finely enough to avoid it. */
	void LetLimbsPass();
	/** Undoes that for every two limbs that have come clear of each other. */
	void LetLimbsTouch();
	/**
	 * Aims the muscles of one joint at a rotation relative to its parent, kept inside the joint's range.
	 * Activation scales strength and stiffness. Damping is how strongly the joint resists moving, in seconds of stiffness.
	 * Tension scales only the stiffness: a joint held with the muscles on both sides gives less, but is no stronger.
	 * Most is what the pose may take at most, for muscles that have other work as well.
	 */
	void AimJoint(int32 Index, const FQuat& Relative, double Activation = 1, double Damping = DampingTime, double Tension = 1, double MostNm = UE_BIG_NUMBER);
	void AimJoint(int32 Index, double BendDeg, double SideDeg, double Activation = 1);
	::Balance::FLegPose SolveLeg(const FVector& Hip, const FVector& Ankle) const;
	/** Poses a leg in the air so its ankle reaches a place. */
	void AimLeg(int32 Side, const FQuat& PelvisRotation, const FVector& Hip, const FVector& Ankle, const FQuat& FootRotation);
	/** Pushes on the ground with a planted leg so that it answers with a force at a point, and with a turn if one is asked for. Hold pose, 0 to 1, is how firmly it also keeps its shape. */
	void PushLeg(int32 Side, const FQuat& PelvisRotation, const FVector& Hip, const FVector& Ankle, const FVector& PressureM, const FVector& ForceN, double HoldPose, float DeltaSeconds, const FQuat& FootRotation, const FVector& TurnNm = FVector::ZeroVector);

	FSense Sense() const;
	/** Height of the turf under the body, which may be in the air. */
	double GroundHeight(const FSense& Body) const;
	FQuat FlatFoot() const;
	void Think(float DeltaSeconds);
	/** Picks where the swinging foot should land. Miss is how far that is from where the body needs it. */
	FVector2D ChooseLanding(const FSense& Body, int32 Swing, double SecondsLeft, double& Miss) const;
	void StartStep(const FSense& Body);
	/** Once steady in an awkward stance, shifts the weight onto one foot and brings the other beside it. */
	void Gather(const FSense& Body, float DeltaSeconds);
	void PoseUpright(const FSense& Body, float DeltaSeconds);
	void PoseFall(const FSense& Body, float DeltaSeconds);
	void PoseFallenArm(int32 Side);
	void PoseArms(float DeltaSeconds);

	/** Where another athlete is as a pair of arms sees it: distances along the ground, or along their body if they are lying down. */
	struct FOpponent
	{
		FVector Forward; // from this body to theirs
		FVector Right;
		FVector Up;
	};
	FOpponent Face(const AAthlete& Other, const FVector& Where) const;
	/** The nearest other athlete roughly in front, or while falling only the one already reached for. The faster they come closer, the earlier the arms notice. */
	AAthlete* FindInFront(double ReachM) const;
	/** Remembers where a hand or forearm touched the athlete it is reaching for. */
	void FeelTouch(UPrimitiveComponent* MyPart, const AActor* Touched, UPrimitiveComponent* TheirPart, const FVector& Location);
	void UpdateBall();
	void UpdateGrips(float DeltaSeconds);
	/** Whether a hand or forearm is still where it touched the athlete it is reaching for. */
	bool IsTouching(int32 Side) const;
	void CloseGrip(int32 Side);
	void ReleaseGrip(int32 Side);
	/** Links a hand to a spot on the other body, given in the space of that part. Its X axis points straight off the skin. */
	void HoldAt(int32 Side, UPrimitiveComponent* Mine, const FVector& Hand, int32 Part, const FTransform& Spot);
	/** Lets the hand slip as far as it was pulled too hard. False when it has come off. */
	bool KeepHold(int32 Side, float DeltaSeconds);
	/** Sets how hard the link of a closed hand may pull. */
	void LimitHold(int32 Side);
	/** Whether both hands meet on the far side of the other one. */
	bool AreHandsLocked() const;
	/** Moves a spot to the nearest skin a hand could slide to from a part, and says which part that is on. Returns the way straight off the skin. */
	FVector FindSkin(FVector& Spot, int32& Part) const;
	FVector Shoulder(int32 Side) const; // metres
	/** Aims an arm so that its hand goes to a place, in metres. */
	void AimArm(int32 Side, const FVector& Hand, const FVector& ElbowSide, double HandBendDeg, double Strength, double Damping);
	void ReachAround(int32 Side);
	/** How far to turn the shoulders to face the one he wants to wrap, rad. */
	double TurnToTackle() const;
	void PullIn(int32 Side);
	void MeetContact(int32 Side, const AAthlete& Other);
	/** The nearest other athlete that the free arm could keep away. */
	AAthlete* FindToFend(int32 Side) const;
	/** Holds the free arm up in front, bent, while nobody is near enough to push away. */
	void HoldArmReady(int32 Side);
	/** Aims an arm so that its hand goes to a place, given from the shoulder in metres, with the palm to the front. How tense scales the stiffness, not the strength. */
	void AimPalm(int32 Side, const FVector& ToHand, const FVector& ElbowSide, double HowTense);
	/** Thrusts the arm out straight at an opponent's chest and locks the elbow. */
	void StiffArm(int32 Side, const AAthlete& Other);
	void CradleBall(double Strength);
	/** Lays the free hand over the ball. While it is there, both hands hold on. */
	void CoverBall(int32 Side);

	// Running, in AthleteRun.cpp.
	bool WantsToRun(const FSense& Body) const;
	/** Has the ball and gets low, to run through somebody. */
	bool IsDucking() const;
	/** Has met the one he means to wrap, and goes on pushing with his legs. */
	bool IsDrivingThrough() const;
	void StartRun(const FSense& Body);
	void StopRun(const FSense& Body);
	void Run(const FSense& Body, float DeltaSeconds);
	/** Remembers where the parts of a foot below a height are, for the referee. */
	void Tread(int32 Foot, double BelowCm);
	/** How fast the player wants to go, and which way. m/s */
	FVector2D WantedVelocity() const;
	/** Works out how much he is turning or braking, and how much he is speeding up. */
	void Judge(const FVector2D& Velocity, float DeltaSeconds);
	void TurnHeading(const FVector2D& Velocity, float DeltaSeconds);
	/** The change of speed the player wants, no more than muscle and grip allow. m/s^2 */
	FVector2D WantedAcceleration(const FVector2D& Velocity) const;
	/** The push of lev.Push, which comes on top of what the legs do. Works out how hard it is now, and does it. */
	void PushOn(const FSense& Body, float DeltaSeconds);
	/** Until another athlete could touch him, if both go on as they do, and which way that one is. */
	double SecondsToMeeting(FVector2D& Towards) const;
	/** Moves the gait on: which foot is down, which is in the air, and when that changes. */
	void Stride(const FSense& Body, const FVector2D& Acceleration, float DeltaSeconds);
	double SecondsToLanding(int32 Side) const;
	/** Pushes off the ground with the planted leg. What the leg cannot do of the push, the lift and the turning, the help does within its limits. */
	void Drive(const FSense& Body, const FVector2D& Acceleration, const FVector& SwingNm, float DeltaSeconds);
	/** Turns a joint with a torque instead of towards a pose. The caller keeps that within its strength, but AimJoint on the same joint comes on top. */
	void TurnJoint(int32 Index, const FVector& TorqueNm);
	FVector DriveLeg(int32 Side, const FVector& PressureM, const FVector& WantedN, const FQuat& FootRotation, bool bApply, float DeltaSeconds);
	FVector SwingLeg(int32 Side, const FSense& Body, const FVector2D& Acceleration, float DeltaSeconds);

	// Head, trunk and free arms, in AthletePosture.cpp.
	/** The nearest other athlete he can see, whichever way he faces. */
	const AAthlete* FindOpponent() const;
	/** Turns the head to where he wants to go, or to the opponent, and keeps the gaze level while the body moves under it. BracedDeg is how he bends the neck when he braces it. */
	void LookAround(float DeltaSeconds, double BracedDeg);
	/** Feels how far apart the legs are, and works out how far that turns the shoulders one way and the hips the other. */
	void FeelStride(float DeltaSeconds);
	void PoseTrunk();
	void SwingArm(int32 Side);

	/** How someone holds himself who waits for an opponent. */
	struct FReadyStance
	{
		double Low;   // 0 to 1, as with the pads
		double Tilt;  // of the hips, rad
		double Aside; // of the weight, m
	};
	FReadyStance GetReady(float DeltaSeconds);

	// Falling and getting up, in AthleteRise.cpp.
	enum class ERise : uint8 { Lying, Planting, Rolling, Pushing, Stepping, Standing };
	/** Wants to get up, and has his arms free for it. */
	bool WantsUp() const;
	/** More than one hand holds him. */
	bool IsHeldFast() const;
	void SetRise(ERise Next);
	/** Works through the parts of getting up. The first two are TurnOver, from the back or the side onto the front. */
	void Rise(const FSense& Body, float DeltaSeconds);
	void TurnOver(const FSense& Body, float DeltaSeconds);
	/** Turns a joint and holds it near a pose at the same time, both together within its strength. */
	void Work(int32 Index, const FVector& TorqueNm, const FQuat& Relative, double Firmness, double Damping);

	// Blocking, in AthleteBlock.cpp.
	bool WantsToBlock(const FSense& Body) const;
	/** With the ball, the pads down and someone against him, he drives on with a blocker's stance and short steps. */
	bool WantsToDrive(const FSense& Body) const;
	void StartBlock(const FSense& Body);
	void Block(const FSense& Body, float DeltaSeconds);
	/** How far a push on the body shifts its balance, m. Felt from what the legs did and what came of it. */
	FVector2D FeelLoad(const FSense& Body, float DeltaSeconds);
	/** The speed he plans his steps for, m/s. */
	FVector2D BlockSpeed(const AAthlete* Other, float DeltaSeconds);
	FVector2D ChooseBlockStep(const FSense& Body, const FVector2D& Speed, int32 Swing, double SecondsLeft, double& Miss) const;
	void StartBlockStep(const FSense& Body, const FVector2D& Speed);
	void PoseBlock(const FSense& Body, const FVector2D& Speed, float DeltaSeconds);
	void BlockArm(int32 Side, float DeltaSeconds);
	/** Presses with a hand: the shoulder and elbow hold against what it pushes, no harder than they can. Hold pose is how firmly the arm also keeps its shape. */
	void PushArm(int32 Side, const FVector& Hand, const FVector& ElbowSide, const FVector& ForceN, double HoldPose, float DeltaSeconds);

	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPrimitiveComponent>> Parts;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UPhysicsConstraintComponent>> Joints;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAthleteSkin> Skin;
	UPROPERTY() TObjectPtr<UMaterialInterface> KitMaterial;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Paint;

	FVector2D Balance = FVector2D::ZeroVector;
	TArray<FShove> Shoves;
	bool bUp = true;
	bool bFallen = false;
	bool bFellForward = false;
	bool bTouchedDown = false;
	FBox2D Trodden = FBox2D(ForceInit);
	bool bAlert = false; // busy keeping its balance
	FVector HelpN = FVector::ZeroVector;
	FVector HelpNm = FVector::ZeroVector;
	FVector LegN = FVector::ZeroVector;
	FVector PushedN = FVector::ZeroVector;

	FVector Heading = FVector::ForwardVector;
	int32 Steps = 0;
	int32 SwingSide = INDEX_NONE;  // the foot in the air
	int32 GatherSide = INDEX_NONE; // the foot being brought back to a resting stance
	FVector SwingStart = FVector::ZeroVector;
	FVector2D Landing = FVector2D::ZeroVector;
	FVector2D StandingSpot[2] = {FVector2D::ZeroVector, FVector2D::ZeroVector}; // where each ankle stands
	FVector2D Trim = FVector2D::ZeroVector; // correction learned while standing still, m
	float StepTime = 0.f;
	float StepSeconds = 0.2f;
	float GatherTime = 0.f;
	float PlantedTime = 1.f; // since the last step
	float OutsideTime = 0.f;
	float FallTime = 0.f;
	float Crouch = 0.f;
	float Lowered = 0.f; // how much lower than usual the legs hold the pelvis on purpose, m
	float ArmsOut = 0.f;

	/** Where a hand or forearm last touched the athlete it is reaching for. */
	struct FTouch
	{
		TWeakObjectPtr<UPrimitiveComponent> Mine;
		TWeakObjectPtr<UPrimitiveComponent> Theirs;
		FVector Spot = FVector::ZeroVector; // in their part's own space
		bool bArm = false;
	};
	UPROPERTY() TObjectPtr<AFootball> Ball;
	UPROPERTY() TArray<TObjectPtr<UPhysicsConstraintComponent>> BallLinks; // the first one holds the ball, the others only let it through the body
	UPROPERTY() TObjectPtr<UPhysicsConstraintComponent> Grips[2];
	int32 HeldParts[2] = {INDEX_NONE, INDEX_NONE};
	bool bSlipping[2] = {false, false};
	FAthletePads* Padding = nullptr;
	TWeakObjectPtr<AAthlete> WrapTarget;
	FTouch Touches[2];
	float GripRest[2] = {0.f, 0.f}; // before a hand that came off can close again, seconds
	float OnArm[2] = {0.f, 0.f};    // spent pressed against an arm of theirs, seconds
	int32 BallSide = INDEX_NONE;
	float MeetTime = 0.f; // left with the hands up, seconds
	bool bArmOut = false; // the stiff arm has been thrust out
	float InTouch = 0.f;  // left of being in contact with another athlete, seconds
	float TouchTime = 0.f; // since that began, seconds
	float Shaky = 0.f;     // left of finding his feet after getting up, seconds


	// Running.
	bool bRunning = false;
	double Cutting = 0;    // turning or braking, 0 to 1
	double SpeedingUp = 0; // 0 to 1, and none while cutting
	double JustTurned = 0; // 1 in a cut, and back to 0 when he has run straight for a moment
	double Finely = 1;     // how finely the frame rate lets him steer his legs, 0 at 30 fps and 1 from 60
	double Able = 1;       // to take the long steps of a hard push: not at 30 fps, not with the pads down, not against someone and not when he just got up
	double Hard = 0;       // how hard he pushes to speed up or to cut, 0 to 1
	double SwingNeeds[2] = {0, 0}; // until each leg could land, seconds
	UPROPERTY() TArray<TObjectPtr<UPhysicsConstraintComponent>> PassLinks;
	int32 StanceSide = INDEX_NONE; // the foot on the ground, if any
	int32 LandSide = 0;            // the foot that lands next
	float StanceTime = 0.f;
	float StanceSeconds = 0.2f;
	float StanceNext = 0.2f;
	float FlightTime = 0.f;
	float FlightSeconds = 0.1f;
	float SwingTime[2] = {0.f, 0.f};
	FVector2D Drift = FVector2D::ZeroVector;   // acceleration that the place of the planted foot gives by itself, m/s^2
	double Lifted = 0; // how hard the ground holds the body up, m/s^2
	FVector2D Placing = FVector2D::ZeroVector; // acceleration to put the next foot down for, m/s^2
	FVector2D RunLean = FVector2D::ZeroVector;
	FVector2D Pushing = FVector2D::ZeroVector; // see PushOn, m/s^2
	float RideHeight = 1.f; // of the pelvis, m

	// Posture.
	double LastFacing = 0;    // where he faced a frame ago, rad
	double GazeAside = 0;     // where he looks, from where he faces, rad
	double GazeLow = 0;       // and how far down
	double LeftAhead = 0;     // of the left thigh ahead of the right one, rad
	double LeftAheadRate = 0; // rad/s
	double Vigour = 1;        // of the arms and shoulders. Less when he jogs or is thrown off balance
	double TwistShare = 1;    // of the usual twist
	double ShoulderLead = 0;  // of the shoulders ahead of the hips into a turn, rad
	double ArmTurn = 0;       // of the shoulders, to bring a stiff arm further ahead, or both arms round to someone he runs past, rad
	double TrunkTurn[3] = {0, 0, 0}; // how far pelvis, abdomen and chest should be turned from where he faces, rad
	float Readiness = 0.f;    // 0 to 1, of someone who waits for an opponent
	float WaitTime = 0.f;

	// Getting up.
	ERise Rising = ERise::Lying;
	float RiseTime = 0.f;    // in this part of it
	float Unasked = 0.f;     // without a direction while he is down, seconds
	FVector Working[BodyPlan::Count]; // see WorkingNm
	int32 RiseSide = 0;      // the side that leads: the shoulder that rolls over, the foot that comes under first
	double RiseHeight = 0;   // of the pelvis, that the limbs work towards, m
	double RiseTilt = 0;     // of the pelvis, rad
	double RiseSpine = 0;    // how far the back is rounded, rad
	FVector2D HandSpot[2] = {FVector2D::ZeroVector, FVector2D::ZeroVector};
	bool bHandDown[2] = {false, false};

	// Blocking.
	bool bBlocking = false;
	bool bDriving = false; // with the ball, see WantsToDrive. Then bBlocking is true as well
	int32 LastSwing = 0;
	FVector2D Pace = FVector2D::ZeroVector; // see BlockSpeed
	FVector2D Loaded = FVector2D::ZeroVector; // see FeelLoad
	FVector2D WasMoving = FVector2D::ZeroVector;
	FVector2D WasAt = FVector2D::ZeroVector;
	FVector2D Pressing = FVector2D::ZeroVector; // where on the ground, m
	double PressingN = 0;
	/** How hard both hands together push: what his stance can carry just now, N. */
	double HandsN = 0;
};
