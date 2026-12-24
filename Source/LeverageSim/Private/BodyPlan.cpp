#include "BodyPlan.h"

TConstArrayView<FSegmentPlan> BodyPlan::Segments()
{
	static const FSegmentPlan Plan[] = {
		// Name          Parent     Mass    Box    Centre                Size                Joint               Bend         Side Turn  Bend Unbend Nm/rad
		{TEXT("Pelvis"),    INDEX_NONE, 0.1117, true,  {0, 0, 1.02},        {0.20, 0.32, 0.16}, {0, 0, 1.02},       0, 0,        0,  0,   0, 0,   0},
		{TEXT("Abdomen"),   Pelvis,     0.1633, true,  {0, 0, 1.19},        {0.20, 0.28, 0.18}, {0, 0, 1.10},       -15, 40,     20, 15,  250, 450, 1500},
		{TEXT("Chest"),     Abdomen,    0.1596, true,  {0, 0, 1.43},        {0.24, 0.36, 0.30}, {0, 0, 1.28},       -10, 30,     15, 25,  250, 450, 1200},
		{TEXT("Head"),      Chest,      0.0694, false, {0.02, 0, 1.74},     {0.26, 0.26, 0.28}, {0, 0, 1.60},       -45, 45,     35, 60,  50, 50,  120},
		{TEXT("UpperArmL"), Chest,      0.0271, false, {0, -0.24, 1.355},   {0.10, 0.10, 0.33}, {0, -0.24, 1.52},   -170, 50,    90, 70,  120, 120, 150},
		{TEXT("ForearmL"),  UpperArmL,  0.0162, false, {0, -0.24, 1.05},    {0.08, 0.08, 0.28}, {0, -0.24, 1.19},   -145, 0,     3,  70,  90, 90,  80},
		{TEXT("HandL"),     ForearmL,   0.0061, true,  {0, -0.24, 0.83},    {0.09, 0.04, 0.16}, {0, -0.24, 0.91},   -60, 60,     60, 5,   20, 20,  10},
		{TEXT("UpperArmR"), Chest,      0.0271, false, {0, 0.24, 1.355},    {0.10, 0.10, 0.33}, {0, 0.24, 1.52},    -170, 50,    90, 70,  120, 120, 150},
		{TEXT("ForearmR"),  UpperArmR,  0.0162, false, {0, 0.24, 1.05},     {0.08, 0.08, 0.28}, {0, 0.24, 1.19},    -145, 0,     3,  70,  90, 90,  80},
		{TEXT("HandR"),     ForearmR,   0.0061, true,  {0, 0.24, 0.83},     {0.09, 0.04, 0.16}, {0, 0.24, 0.91},    -60, 60,     60, 5,   20, 20,  10},
		{TEXT("ThighL"),    Pelvis,     0.1416, false, {0, -0.10, 0.75},    {0.15, 0.15, 0.46}, {0, -0.10, 0.98},   -120, 20,    35, 35,  450, 250, 1500},
		{TEXT("ShankL"),    ThighL,     0.0433, false, {0, -0.10, 0.30},    {0.11, 0.11, 0.44}, {0, -0.10, 0.52},   0, 140,      3,  5,   180, 300, 1500},
		{TEXT("FootL"),     ShankL,     0.0137, true,  {0.05, -0.10, 0.04}, {0.28, 0.10, 0.08}, {0, -0.10, 0.08},   -38, 50,     15, 10,  200, 65, 900},
		{TEXT("ThighR"),    Pelvis,     0.1416, false, {0, 0.10, 0.75},     {0.15, 0.15, 0.46}, {0, 0.10, 0.98},    -120, 20,    35, 35,  450, 250, 1500},
		{TEXT("ShankR"),    ThighR,     0.0433, false, {0, 0.10, 0.30},     {0.11, 0.11, 0.44}, {0, 0.10, 0.52},    0, 140,      3,  5,   180, 300, 1500},
		{TEXT("FootR"),     ShankR,     0.0137, true,  {0.05, 0.10, 0.04},  {0.28, 0.10, 0.08}, {0, 0.10, 0.08},    -38, 50,     15, 10,  200, 65, 900},
	};
	static_assert(UE_ARRAY_COUNT(Plan) == Count);
	return Plan;
}

double BodyPlan::NearestBendDeg(const FSegmentPlan& Segment, double WantedDeg)
{
	const double Bend = FMath::UnwindDegrees(WantedDeg);
	if (Bend >= Segment.BendMinDeg && Bend <= Segment.BendMaxDeg)
	{
		return Bend;
	}
	const bool bLow = FMath::Abs(FMath::FindDeltaAngleDegrees(Bend, Segment.BendMinDeg)) < FMath::Abs(FMath::FindDeltaAngleDegrees(Bend, Segment.BendMaxDeg));
	return bLow ? Segment.BendMinDeg : Segment.BendMaxDeg;
}
