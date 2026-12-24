#include "Look/AthleteShape.h"

using namespace BodyPlan;

namespace
{
	const FLinearColor White(0.82f, 0.82f, 0.8f);
	const FLinearColor Black(0.012f, 0.012f, 0.014f);

	const FPaintJob Jersey{EPaint::Jersey, FLinearColor::White, 0.8f};
	const FPaintJob JerseyFront{EPaint::Jersey, FLinearColor::White, 0.8f, true};
	const FPaintJob Trim{EPaint::Trim, FLinearColor::White, 0.8f};
	const FPaintJob Pants{EPaint::Pants, FLinearColor::White, 0.62f};
	const FPaintJob Skin{EPaint::Skin, FLinearColor::White, 0.52f};
	const FPaintJob Shell{EPaint::Helmet, FLinearColor::White, 0.22f};
	const FPaintJob Bars{EPaint::Own, FLinearColor(0.05f, 0.05f, 0.055f), 0.35f};
	const FPaintJob Padding{EPaint::Own, Black, 0.9f};
	const FPaintJob Visor{EPaint::Own, FLinearColor(0.004f, 0.004f, 0.006f), 0.06f};
	const FPaintJob Belt{EPaint::Own, FLinearColor(0.02f, 0.02f, 0.022f), 0.5f};
	const FPaintJob Glove{EPaint::Own, FLinearColor(0.035f, 0.035f, 0.04f), 0.55f};
	const FPaintJob Shoe{EPaint::Own, FLinearColor(0.022f, 0.022f, 0.025f), 0.35f};
	const FPaintJob Sole{EPaint::Own, FLinearColor(0.5f, 0.5f, 0.5f), 0.4f};
	const FPaintJob Lacing{EPaint::Own, White, 0.8f};
	const FPaintJob Tape{EPaint::Own, White, 0.9f};

	// Weights --------------------------------------------------------------------------------------------------------

	FHold On(int32 Bone)
	{
		FHold Hold;
		Hold.Bone[0] = Bone;
		return Hold;
	}

	/** Across a joint: -1 is all parent, 0 the halfway bone, 1 all child. */
	FHold Across(ESegment Child, double At)
	{
		FHold Hold;
		At = FMath::Clamp(At, -1.0, 1.0);
		Hold.Bone[0] = At < 0 ? Segments()[Child].Parent : Child;
		Hold.Bone[1] = AthleteShape::HalfwayBone(Child);
		Hold.Weight[0] = FMath::SmoothStep(0.0, 1.0, FMath::Abs(At));
		Hold.Weight[1] = 1 - Hold.Weight[0];
		return Hold;
	}

	FHold HoldTrunk(const FVector& P)
	{
		if (P.Z < 1.19)
		{
			return Across(Abdomen, (P.Z - 1.10) / 0.09);
		}
		FHold Hold = Across(Chest, (P.Z - 1.28) / 0.09);
		// The shoulder caps of the pads ride up with the arms.
		const double Cap = 0.65 * FMath::SmoothStep(0.15, 0.29, FMath::Abs(P.Y)) * FMath::SmoothStep(1.36, 1.46, P.Z);
		Hold.Weight[0] *= 1 - Cap;
		Hold.Weight[1] *= 1 - Cap;
		Hold.Bone[2] = AthleteShape::HalfwayBone(P.Y < 0 ? UpperArmL : UpperArmR);
		Hold.Weight[2] = Cap;
		return Hold;
	}

	FHold HoldArm(const FVector& P)
	{
		const bool bLeft = P.Y < 0;
		return P.Z > 1.36 ? Across(bLeft ? UpperArmL : UpperArmR, (1.50 - P.Z) / 0.08)
			: P.Z > 1.05 ? Across(bLeft ? ForearmL : ForearmR, (1.19 - P.Z) / 0.055)
			: Across(bLeft ? HandL : HandR, (0.91 - P.Z) / 0.03);
	}

	FHold HoldLeg(const FVector& P)
	{
		const bool bLeft = P.Y < 0;
		if (P.Z > 0.72)
		{
			// The seat and the crotch stay with the pelvis longer than the outside of the thigh does.
			const double Middle = 1 - FMath::SmoothStep(0.0, 0.08, FMath::Abs(P.Y));
			return Across(bLeft ? ThighL : ThighR, (0.965 - P.Z - 0.09 * Middle) / 0.11);
		}
		return P.Z > 0.25 ? Across(bLeft ? ShankL : ShankR, (0.52 - P.Z) / 0.065) : Across(bLeft ? FootL : FootR, (0.095 - P.Z) / 0.035);
	}

	FHold HoldNeck(const FVector& P) { return Across(Head, (P.Z - 1.61) / 0.05); }
	FHold HoldHead(const FVector&) { return On(Head); }
	FHold HoldFoot(const FVector& P) { return On(P.Y < 0 ? FootL : FootR); }

	// Clay -----------------------------------------------------------------------------------------------------------

	double Folds(const FVector& P, double Scale)
	{
		// Soft creases that never repeat in an obvious way.
		return FMath::Sin(P.Z * 61 * Scale + 9 * P.Y + 2.1 * FMath::Sin(P.X * 23 + P.Y * 17)) * FMath::Sin(P.Y * 31 * Scale - P.Z * 19 + 1.7 * FMath::Sin(P.X * 31 - P.Z * 13));
	}

	FClay JerseyClay()
	{
		FClay Clay;
		Clay.Limb({0.004, 0, 1.04}, 0.150, {0.006, 0, 1.24}, 0.163, 0, {0.78, 1, 1}); // waist and belly
		Clay.Limb({0.004, 0, 1.30}, 0.178, {-0.002, 0, 1.44}, 0.186, 0.10, {0.76, 1, 1}); // ribs
		Clay.Both();
		Clay.Limb({-0.030, 0.085, 1.33}, 0.095, {-0.030, 0.105, 1.43}, 0.095, 0.05); // back muscles
		Clay.Limb({0.050, 0.040, 1.440}, 0.094, {0.044, 0.120, 1.465}, 0.082, 0.025, {1, 1, 1.15}); // chest plate of the pads
		Clay.Limb({-0.050, 0.045, 1.455}, 0.094, {-0.045, 0.125, 1.475}, 0.084, 0.025, {1, 1, 1.15}); // back plate
		Clay.Limb({-0.004, 0.06, 1.540}, 0.078, {0.0, 0.18, 1.532}, 0.074, 0.03, {1.4, 1, 1}); // arch over the shoulder
		Clay.Limb({0.0, 0.20, 1.530}, 0.066, {0.0, 0.272, 1.512}, 0.060, 0.012, {1.6, 1, 1}); // shoulder cap
		Clay.Both(false);
		Clay.Relief([](const FVector& P)
		{
			// The shirt hangs from the pads and gathers above the belt.
			const double Loose = FMath::SmoothStep(1.06, 1.11, P.Z) * (1 - FMath::SmoothStep(1.22, 1.38, P.Z));
			return 0.0030 * Loose * FMath::Sin(P.Z * 84 + 1.6 * FMath::Sin(P.Y * 13 + P.X * 9) + 1.1 * FMath::Sin(P.Y * 29 - P.X * 21)) * (0.6 + 0.4 * FMath::Sin(P.Y * 19 + P.Z * 11));
		});
		return Clay;
	}

	FClay SleeveClay()
	{
		FClay Clay;
		Clay.Limb({0.0, 0.262, 1.505}, 0.062, {0.0, 0.249, 1.37}, 0.067, 0, {1.5, 1, 1}); // falls straight down from the cap
		return Clay;
	}

	FClay PantsClay()
	{
		FClay Clay;
		Clay.Limb({-0.004, 0, 1.09}, 0.150, {-0.010, 0, 0.985}, 0.160, 0, {0.74, 1, 1}); // hips
		Clay.Both();
		Clay.Limb({0.000, 0.110, 0.97}, 0.103, {0.000, 0.100, 0.55}, 0.061, 0.05); // thigh
		Clay.Limb({0.036, 0.112, 0.88}, 0.078, {0.030, 0.102, 0.56}, 0.046, 0.05); // front
		Clay.Limb({0.002, 0.153, 0.86}, 0.058, {0.010, 0.124, 0.58}, 0.040, 0.05); // outside
		Clay.Limb({0.024, 0.076, 0.69}, 0.044, {0.024, 0.086, 0.57}, 0.036, 0.05); // above the knee, inside
		Clay.Limb({-0.046, 0.104, 0.85}, 0.071, {-0.028, 0.100, 0.63}, 0.044, 0.04); // hamstrings
		Clay.Ball({-0.062, 0.080, 0.940}, {0.090, 0.090, 0.098}, 0.04); // seat
		Clay.Limb({0.000, 0.100, 0.56}, 0.057, {-0.006, 0.100, 0.40}, 0.060, 0.03); // knee
		Clay.Limb({-0.026, 0.100, 0.46}, 0.044, {-0.030, 0.100, 0.39}, 0.054, 0.03); // top of the calf
		Clay.Ball({0.040, 0.100, 0.525}, {0.030, 0.040, 0.045}, 0.02);
		Clay.Ball({0.088, 0.114, 0.765}, {0.024, 0.058, 0.100}, 0.040); // thigh pad
		Clay.Ball({0.054, 0.100, 0.512}, {0.022, 0.045, 0.068}, 0.035); // knee pad
		Clay.Both(false);
		Clay.Relief([](const FVector& P)
		{
			const double Knee = FMath::Exp(-FMath::Square((P.Z - 0.52) / 0.05)) * (1 - FMath::SmoothStep(-0.03, 0.02, P.X));
			const double Hip = FMath::Exp(-FMath::Square((P.Z - 0.93) / 0.05)) * (0.3 + 0.7 * FMath::SmoothStep(-0.03, 0.03, P.X));
			return 0.0016 * (Knee + Hip) * Folds(P, 1.6);
		});
		return Clay;
	}

	FClay SockClay()
	{
		FClay Clay;
		Clay.Limb({-0.002, 0.100, 0.52}, 0.049, {0.000, 0.100, 0.09}, 0.034);
		Clay.Limb({-0.026, 0.083, 0.405}, 0.043, {-0.020, 0.093, 0.24}, 0.024, 0.035); // calf, inside
		Clay.Limb({-0.022, 0.117, 0.410}, 0.043, {-0.016, 0.107, 0.27}, 0.024, 0.035); // calf, outside
		Clay.Limb({0.012, 0.100, 0.46}, 0.042, {0.008, 0.100, 0.14}, 0.028, 0.02); // shin
		Clay.Limb({-0.026, 0.100, 0.20}, 0.018, {-0.034, 0.100, 0.09}, 0.017, 0.02); // tendon
		return Clay;
	}

	FClay ShoeClay(bool bCollar)
	{
		FClay Clay;
		Clay.Ball({-0.044, 0.100, 0.046}, {0.050, 0.037, 0.046}); // heel
		Clay.Limb({-0.030, 0.100, 0.048}, 0.037, {0.080, 0.103, 0.040}, 0.037, 0.03);
		Clay.Limb({0.000, 0.100, 0.088}, 0.036, {0.090, 0.101, 0.046}, 0.028, 0.03); // instep
		Clay.Ball({0.100, 0.104, 0.036}, {0.076, 0.050, 0.034}, 0.03);
		Clay.Ball({0.152, 0.098, 0.032}, {0.044, 0.041, 0.027}, 0.02); // toes
		if (bCollar)
		{
			Clay.Limb({-0.014, 0.100, 0.07}, 0.043, {-0.010, 0.100, 0.135}, 0.044, 0.02, {1.1, 1, 1});
		}
		Clay.Floor(0.012);
		return Clay;
	}

	FClay ArmClay()
	{
		FClay Clay;
		Clay.Limb({0.000, 0.241, 1.52}, 0.052, {0.000, 0.240, 1.20}, 0.043);
		Clay.Limb({0.027, 0.236, 1.375}, 0.047, {0.018, 0.238, 1.275}, 0.038, 0.015); // biceps
		Clay.Limb({-0.029, 0.245, 1.41}, 0.050, {-0.022, 0.243, 1.29}, 0.036, 0.015); // triceps
		Clay.Limb({0.000, 0.264, 1.45}, 0.045, {0.002, 0.256, 1.36}, 0.026, 0.02);
		Clay.Ball({-0.030, 0.240, 1.190}, {0.017, 0.019, 0.024}, 0.02); // elbow
		Clay.Limb({0.012, 0.258, 1.165}, 0.038, {0.008, 0.248, 1.02}, 0.025, 0.025); // forearm, outside
		Clay.Limb({-0.002, 0.224, 1.150}, 0.041, {0.000, 0.236, 1.01}, 0.025, 0.025); // forearm, inside
		Clay.Limb({0.002, 0.240, 1.10}, 0.040, {0.002, 0.240, 0.90}, 0.0265, 0.03, {1.12, 0.92, 1});
		return Clay;
	}

	FClay PalmClay()
	{
		FClay Clay;
		Clay.Limb({0.002, 0.240, 0.945}, 0.0285, {0.003, 0.240, 0.895}, 0.026, 0, {1.15, 0.95, 1});
		Clay.Ball({0.005, 0.239, 0.858}, {0.046, 0.0185, 0.050}, 0.02);
		Clay.Limb({-0.026, 0.238, 0.826}, 0.013, {0.034, 0.238, 0.830}, 0.0135, 0.012); // knuckles
		Clay.Limb({0.024, 0.231, 0.890}, 0.018, {0.048, 0.224, 0.856}, 0.014, 0.015); // ball of the thumb
		return Clay;
	}

	FClay NeckClay()
	{
		FClay Clay;
		Clay.Limb({-0.014, 0, 1.50}, 0.076, {0.004, 0, 1.70}, 0.064);
		Clay.Both();
		Clay.Limb({-0.020, 0.030, 1.62}, 0.046, {-0.022, 0.110, 1.545}, 0.050, 0.04); // shoulder muscle
		Clay.Limb({-0.018, 0.045, 1.66}, 0.016, {0.045, 0.014, 1.56}, 0.012, 0.015);
		return Clay;
	}

	FClay HeadClay()
	{
		FClay Clay;
		Clay.Ball({0.005, 0, 1.775}, {0.100, 0.078, 0.100});
		Clay.Ball({0.045, 0, 1.722}, {0.068, 0.061, 0.085}, 0.03);
		Clay.Ball({0.064, 0, 1.668}, {0.044, 0.044, 0.032}, 0.025); // jaw
		Clay.Limb({0.110, 0, 1.745}, 0.009, {0.121, 0, 1.714}, 0.014, 0.012); // nose
		Clay.Ball({0.101, 0, 1.766}, {0.016, 0.050, 0.012}, 0.015); // brow
		Clay.Ball({0.107, 0, 1.690}, {0.010, 0.024, 0.006}, 0.006); // lips
		Clay.Ball({0.105, 0, 1.678}, {0.010, 0.020, 0.006}, 0.004);
		Clay.Both();
		Clay.Ball({0.078, 0.040, 1.724}, {0.024, 0.020, 0.020}, 0.02); // cheek
		return Clay;
	}

	FClay HelmetClay()
	{
		FClay Clay;
		Clay.Ball({0.004, 0, 1.768}, {0.148, 0.125, 0.128});
		Clay.Ball({-0.052, 0, 1.738}, {0.102, 0.112, 0.112}, 0.04); // back of the head
		Clay.Both();
		Clay.Limb({0.000, 0.054, 1.70}, 0.070, {0.044, 0.050, 1.672}, 0.062, 0.04); // jaw flaps
		Clay.Limb({0.085, 0.036, 1.860}, 0.010, {-0.120, 0.040, 1.828}, 0.010, 0.03); // ridges over the crown
		return Clay;
	}

	// Skin -----------------------------------------------------------------------------------------------------------

	void AddTrunk(FSculptor& S, const FClay& Clay)
	{
		S.Holder = HoldTrunk;
		FLoft Shape;
		Shape.Columns = 38;
		Shape.Widen = 1.35;
		Shape.Max = 0.42;
		const FVector Heart(-0.004, 0, 1.42);
		S.Loft(Clay, Shape, {{0, 0, 1.055}, 0, -0.012}, {
			{{{0, 0, 1.085}, 0, 0.001}, 1, Jersey},
			{{{0, 0, 1.105}, 0, 0.007}, 1, Jersey}, // the shirt puffs out over the belt
			{{{0, 0, 1.15}, 0, 0.002}, 2, Jersey},
			{{{0, 0, 1.22}, 0, 0}, 3, Jersey},
			{{{0, 0, 1.40}, 0, 0}, 8, JerseyFront},
			{{Heart, 4, 0}, 1, JerseyFront},
			{{Heart, 26, 0}, 5, JerseyFront},
			{{Heart, 61, 0}, 7, JerseyFront},
			{{Heart, 66.5, 0.002}, 1, Trim},
			{{Heart, 67.5, -0.012}, 1, Trim, true}});
		S.bMirror = true;
		S.Holder = HoldArm;
		const FClay SleeveBody = SleeveClay();
		FLoft Sleeve;
		Sleeve.Along = FVector::DownVector;
		Sleeve.Columns = 20;
		S.Loft(SleeveBody, Sleeve, {{0, 0.236, 1.50}, -35, -0.006}, { // starts well inside the cap
			{{{0, 0.243, 1.405}}, 3, Jersey},
			{{{0, 0.244, 1.391}, 0, 0.0005}, 1, Trim},
			{{{0, 0.244, 1.382}}, 1, Jersey},
			{{{0, 0.244, 1.368}, 0, 0.0005}, 1, Trim},
			{{{0, 0.244, 1.358}}, 1, Jersey},
			{{{0, 0.244, 1.358}, 0, -0.005}, 1, Jersey, true},
			{{{0, 0.243, 1.40}, 0, -0.008}, 1, Padding, true}});
		S.bMirror = false;
	}

	void AddPants(FSculptor& S, const FClay& Clay)
	{
		S.Holder = HoldLeg;
		FLoft Hips;
		Hips.Along = FVector::DownVector;
		Hips.Columns = 28;
		Hips.Widen = 1.3;
		Hips.Max = 0.23;
		const FVector Seat(-0.008, 0, 0.965);
		S.Loft(Clay, Hips, {{-0.004, 0, 1.078}, 0, -0.006}, {
			{{{-0.004, 0, 1.078}, 0, 0.005}, 1, Belt, true},
			{{{-0.004, 0, 1.045}, 0, 0.005}, 1, Belt},
			{{{-0.004, 0, 1.044}, 0, 0.001}, 1, Belt},
			{{Seat}, 4, Pants},
			{{Seat, 90}, 7, Pants}});
		// Buckle.
		S.Tube({FVector(0.116, -0.022, 1.0615), FVector(0.118, 0, 1.0615), FVector(0.116, 0.022, 1.0615)}, {0.013}, 8, 1, {EPaint::Own, FLinearColor(0.35f, 0.35f, 0.36f), 0.3f}, 0.35, FVector::UpVector);

		S.bMirror = true;
		FLoft Leg;
		Leg.Along = FVector::DownVector;
		Leg.Columns = 22;
		Leg.Max = 0.17;
		Leg.bKeepSide = true;
		const FVector Hem(-0.004, 0.100, 0.425);
		S.Loft(Clay, Leg, {{0, 0.104, 1.0}}, {
			{{{0, 0.104, 0.86}}, 4, Pants},
			{{{0, 0.101, 0.62}}, 7, Pants},
			{{{0, 0.100, 0.455}}, 7, Pants},
			{{Hem}, 1, Pants},
			{{Hem, 0, -0.007}, 1, Pants, true}});
		S.bMirror = false;
	}

	void AddShins(FSculptor& S, const FClay& Clay)
	{
		S.Holder = HoldLeg;
		S.bMirror = true;
		FLoft Shape;
		Shape.Along = FVector::DownVector;
		Shape.Columns = 16;
		S.Loft(Clay, Shape, {{-0.004, 0.100, 0.47}}, {
			{{{-0.004, 0.100, 0.27}}, 5, {EPaint::Jersey, FLinearColor::White, 0.85f}},
			{{{-0.003, 0.100, 0.262}, 0, 0.0008}, 1, Trim},
			{{{-0.003, 0.100, 0.245}, 0, 0.0008}, 1, Trim},
			{{{-0.002, 0.100, 0.085}}, 4, {EPaint::Own, White, 0.9f}}});
		S.bMirror = false;
	}

	void AddShoes(FSculptor& S, const FClay& Clay, const FClay& Ankle)
	{
		S.Holder = HoldFoot;
		S.bMirror = true;
		FLoft Upper;
		Upper.Ahead = FVector::UpVector;
		Upper.Along = FVector::ForwardVector;
		Upper.Columns = 18;
		const FVector Heel(-0.042, 0.100, 0.046);
		const FVector Toe(0.150, 0.099, 0.032);
		S.Loft(Clay, Upper, {Heel, -90}, {
			{{Heel}, 3, Shoe},
			{{{0.04, 0.101, 0.046}}, 3, Shoe},
			{{Toe}, 5, Shoe},
			{{Toe, 90}, 4, Shoe}});
		FLoft Collar;
		Collar.Columns = 16;
		S.Loft(Ankle, Collar, {{-0.010, 0.100, 0.070}}, {
			{{{-0.010, 0.100, 0.118}}, 2, Shoe},
			{{{-0.010, 0.100, 0.128}, 0, 0.001}, 1, Trim},
			{{{-0.010, 0.100, 0.129}, 0, -0.010}, 1, Trim, true}});
		FLoft Plate;
		Plate.Along = FVector::DownVector;
		Plate.Columns = 22;
		Plate.Widen = 0.55;
		S.Loft(Clay, Plate, {{0.050, 0.100, 0.029}, 0, -0.002}, {
			{{{0.050, 0.100, 0.028}, 0, 0.003}, 1, Sole, true},
			{{{0.050, 0.100, 0.014}, 0, 0.002}, 1, Sole},
			{{{0.050, 0.100, 0.0125}, 0, -0.2}, 1, Sole, true}});
		if (S.IsFine())
		{
			for (const FVector2D& Stud : {FVector2D(-0.062, 0.082), FVector2D(-0.062, 0.118), FVector2D(-0.02, 0.080), FVector2D(-0.02, 0.120), FVector2D(0.075, 0.066), FVector2D(0.075, 0.138), FVector2D(0.115, 0.066), FVector2D(0.115, 0.138), FVector2D(0.158, 0.084), FVector2D(0.158, 0.118)})
			{
				S.Tube({FVector(Stud, 0.015), FVector(Stud, 0.003)}, {0.0075, 0.0055}, 5, 1, Sole, 0.8);
			}
			for (double X = 0.030; X < 0.10; X += 0.017)
			{
				TArray<FVector> Lace;
				for (int32 Step = -2; Step <= 2; ++Step)
				{
					const FVector Centre(X, 0.101, 0.045);
					const double Turn = FMath::DegreesToRadians(Step * 17.0);
					const FVector Ray(0, FMath::Sin(Turn), FMath::Cos(Turn));
					Lace.Add(Centre + Ray * (Clay.Reach(Centre, Ray, 0.2) + 0.001));
				}
				S.Tube(Lace, {0.0035}, 4, 1, Lacing, 0.5, FVector::ForwardVector);
			}
		}
		// A flash of trim on the outside of the shoe.
		S.Fan(Clay, {0.05, 0.10, 0.045}, {0, 1, 0.12}, {FVector(0.10, 0.15, 0.040), FVector(0.05, 0.15, 0.062), FVector(0.0, 0.15, 0.085), FVector(0.03, 0.15, 0.046), FVector(0.06, 0.15, 0.034)}, 16, 0.001, {{{FVector::ZeroVector, 1, 0.001}, 2, Trim}});
		S.bMirror = false;
	}

	void AddArms(FSculptor& S, const FClay& Clay)
	{
		S.Holder = HoldArm;
		S.bMirror = true;
		FLoft Shape;
		Shape.Along = FVector::DownVector;
		Shape.Columns = 16;
		S.Loft(Clay, Shape, {{0, 0.241, 1.40}}, {
			{{{0, 0.240, 1.24}}, 6, Skin},
			{{{0, 0.241, 1.13}}, 6, Skin},
			{{{0.002, 0.240, 0.990}}, 5, Skin},
			{{{0.002, 0.240, 0.988}, 0, 0.0018}, 1, Tape},
			{{{0.002, 0.240, 0.956}, 0, 0.0018}, 1, Tape},
			{{{0.002, 0.240, 0.920}}, 1, Skin}});

		const FClay Palm = PalmClay();
		Shape.Columns = 14;
		const FVector Knuckles(0.004, 0.238, 0.835);
		S.Loft(Palm, Shape, {{0.002, 0.240, 0.952}, 0, -0.001}, {
			{{{0.002, 0.240, 0.951}, 0, 0.0035}, 1, Glove, true},
			{{{0.002, 0.240, 0.926}, 0, 0.003}, 1, Trim},
			{{{0.003, 0.240, 0.920}, 0, 0.0008}, 1, Glove},
			{{Knuckles}, 5, Glove},
			{{Knuckles, 90}, 3, Glove}});
		// Four fingers, a little curled, and the thumb.
		const double Reach[4] = {0.90, 1.0, 0.95, 0.78};
		for (int32 Finger = 0; Finger < 4; ++Finger)
		{
			const double X = 0.0345 - 0.0205 * Finger;
			const double Fan = (1.2 - Finger) * 0.004;
			const double Long = Reach[Finger];
			S.Tube({FVector(X, 0.2385, 0.838), FVector(X + Fan * 0.5, 0.2375, 0.822 - 0.022 * Long), FVector(X + Fan, 0.229, 0.822 - 0.047 * Long), FVector(X + Fan, 0.214, 0.822 - 0.064 * Long)}, {0.0108, 0.0105, 0.0098, 0.0085}, 7, 1, Glove, 1, FVector::ZeroVector, 2);
		}
		S.Tube({FVector(0.030, 0.230, 0.886), FVector(0.052, 0.223, 0.858), FVector(0.063, 0.217, 0.832), FVector(0.064, 0.211, 0.808)}, {0.0165, 0.0135, 0.0118, 0.0098}, 7, 1, Glove, 1, FVector::ZeroVector, 2);
		S.bMirror = false;
	}

	void AddHead(FSculptor& S, const FClay& Face, const FClay& Helmet)
	{
		S.Holder = HoldNeck;
		const FClay Neck = NeckClay();
		FLoft Shape;
		Shape.Columns = 16;
		Shape.Max = 0.16;
		S.Loft(Neck, Shape, {{-0.012, 0, 1.55}}, {{{{0.002, 0, 1.70}}, 5, Skin}});

		S.Holder = HoldHead;
		FLoft Front;
		Front.Ahead = FVector::UpVector;
		Front.Along = FVector::ForwardVector;
		Front.Columns = 22;
		const FVector Mouth(0.035, 0, 1.72);
		S.Loft(Face, Front, {Mouth, -15}, {{{Mouth, 48}, 6, Skin}, {{Mouth, 90}, 8, Skin}});

		// Shell: from the crown down to an edge that runs over the brow, down the cheeks and round the neck.
		const FVector Centre(0.004, 0, 1.752);
		const FVector Side(1, -1, 1);
		TArray<FVector> Edge = {{0.140, 0, 1.806}, {0.126, 0.055, 1.803}, {0.098, 0.096, 1.788}, {0.070, 0.112, 1.752}, {0.066, 0.110, 1.715}, {0.082, 0.098, 1.684}, {0.078, 0.088, 1.652}, {0.040, 0.098, 1.638}, {-0.010, 0.104, 1.642}, {-0.060, 0.098, 1.652}, {-0.105, 0.060, 1.656}, {-0.125, 0, 1.656}};
		for (int32 Index = 10; Index > 0; --Index)
		{
			Edge.Add(Edge[Index] * Side);
		}
		const FVector Crown(-0.35, 0, 1);
		S.Fan(Helmet, Centre, Crown, Edge, 48, 0, {
			{{FVector::ZeroVector, 0.90, 0}, 9, Shell},
			{{FVector::ZeroVector, 0.985, 0.0015}, 1, Shell},
			{{FVector::ZeroVector, 1.0, 0}, 1, Shell},
			{{FVector::ZeroVector, 1.0, -0.014}, 1, Padding, true},
			{{FVector::ZeroVector, 0.72, -0.020}, 2, Padding, true}}, 0.02);
		// Ear holes and vents.
		S.bMirror = true;
		TArray<FVector> Hole;
		for (int32 Way = 0; Way < 8; ++Way) { const double A = Way * UE_DOUBLE_PI / 4; Hole.Add({-0.006 + 0.014 * FMath::Cos(A), 0.12, 1.722 + 0.015 * FMath::Sin(A)}); }
		S.Fan(Helmet, {-0.006, 0, 1.722}, {0, 1, 0}, Hole, 14, 0.001, {{{FVector::ZeroVector, 0.72, 0.001}, 1, Padding}, {{FVector::ZeroVector, 1, 0.0025}, 1, Shell}, {{FVector::ZeroVector, 1.12, 0}, 1, Shell}});
		if (S.IsFine())
		{
			for (const FVector& Vent : {FVector(0.055, 0.075, 1.853), FVector(-0.030, 0.082, 1.852), FVector(-0.105, 0.070, 1.810)})
			{
				const FVector Away = (Vent - Centre).GetSafeNormal();
				const FVector Long = (FVector::ForwardVector - Away * Away.X).GetSafeNormal() * 0.017;
				const FVector Across = (Away ^ Long).GetSafeNormal() * 0.0045;
				S.Fan(Helmet, Centre, Away, {Vent + Long, Vent + Long * 0.7 + Across, Vent - Long * 0.7 + Across, Vent - Long, Vent - Long * 0.7 - Across, Vent + Long * 0.7 - Across}, 12, 0.0008, {{{FVector::ZeroVector, 1, 0.0008}, 1, Padding}});
			}
		}
		S.bMirror = false;

		// Dark visor inside the opening.
		FClay Glass;
		Glass.Ball({0.006, 0, 1.762}, {0.136, 0.112, 0.120});
		TArray<FVector> Window = {{0.135, 0, 1.812}, {0.120, 0.060, 1.808}, {0.085, 0.100, 1.785}, {0.070, 0.108, 1.750}, {0.080, 0.098, 1.722}, {0.112, 0.060, 1.720}, {0.130, 0, 1.722}};
		for (int32 Index = 5; Index > 0; --Index) { Window.Add(Window[Index] * Side); }
		S.Fan(Glass, Centre, FVector::ForwardVector, Window, 22, 0, {{{FVector::ZeroVector, 1, 0}, 5, Visor}, {{FVector::ZeroVector, 1, -0.003}, 1, Visor, true}});

		// Facemask.
		const double Bar = 0.0046;
		auto Across = [&](TConstArrayView<FVector> Half)
		{
			TArray<FVector> Whole(Half);
			for (int32 Index = Half.Num() - 2; Index >= 0; --Index) { Whole.Add(Half[Index] * Side); }
			S.Tube(Whole, {Bar}, 5, 2, Bars);
		};
		Across({{0.052, 0.119, 1.728}, {0.105, 0.108, 1.722}, {0.152, 0.068, 1.716}, {0.172, 0, 1.713}});
		Across({{0.058, 0.115, 1.700}, {0.108, 0.103, 1.694}, {0.154, 0.064, 1.688}, {0.174, 0, 1.685}});
		Across({{0.064, 0.106, 1.672}, {0.105, 0.092, 1.662}, {0.146, 0.054, 1.655}, {0.163, 0, 1.652}});
		S.bMirror = true;
		S.Tube({FVector(0.169, 0.030, 1.714), FVector(0.171, 0.030, 1.686), FVector(0.160, 0.026, 1.653)}, {Bar}, 5, 2, Bars);
		S.Tube({FVector(0.120, 0.098, 1.721), FVector(0.121, 0.095, 1.692), FVector(0.112, 0.087, 1.661)}, {Bar}, 5, 2, Bars);
		// Chin strap.
		S.Tube({FVector(0.098, 0.022, 1.652), FVector(0.076, 0.066, 1.664), FVector(0.050, 0.108, 1.690)}, {0.0095}, 6, 2, Tape, 0.25, FVector::UpVector);
		S.Tube({FVector(0.050, 0.110, 1.690), FVector(0.040, 0.117, 1.697)}, {0.008}, 8, 1, Bars, 0.5, FVector::UpVector);
		S.bMirror = false;
		S.Fan(Face, {0.050, 0, 1.675}, {1, 0, -0.45}, {FVector(0.10, 0, 1.676), FVector(0.10, 0.030, 1.668), FVector(0.095, 0.034, 1.650), FVector(0.085, 0, 1.636), FVector(0.095, -0.034, 1.650), FVector(0.10, -0.030, 1.668)}, 16, 0.006, {{{FVector::ZeroVector, 0.9, 0.005}, 2, Tape}, {{FVector::ZeroVector, 1, 0}, 1, Tape}});
	}
}

FLookMesh AthleteShape::Build(double Detail)
{
	FSculptor Sculptor(Detail);
	const FClay JerseyBody = JerseyClay();
	const FClay PantsBody = PantsClay();
	const FClay Sock = SockClay();
	const FClay Cleat = ShoeClay(false);
	const FClay Ankle = ShoeClay(true);
	const FClay Arm = ArmClay();
	const FClay Face = HeadClay();
	const FClay Helmet = HelmetClay();
	AddTrunk(Sculptor, JerseyBody);
	AddPants(Sculptor, PantsBody);
	AddHead(Sculptor, Face, Helmet);
	// Arms are left out of the shading because they never stay where they hang.
	Sculptor.Shade({&JerseyBody, &PantsBody});
	AddShins(Sculptor, Sock);
	AddShoes(Sculptor, Cleat, Ankle);
	AddArms(Sculptor, Arm);
	return MoveTemp(Sculptor.Mesh);
}
