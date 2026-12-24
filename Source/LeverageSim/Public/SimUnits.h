#pragma once

// LeverageSim works in SI (m, kg, s, N). Unreal works in cm, kg, s.
// Convert only at the actor boundary, and only with these.
namespace SimUnits
{
	inline constexpr double CmPerM = 100.0;
	inline constexpr double MPerCm = 0.01;
	inline constexpr double UEForcePerN = 100.0;      // kg*cm/s^2 per newton
	inline constexpr double UETorquePerNm = 10000.0;  // kg*cm^2/s^2 per newton metre
	inline constexpr double GravityMps2 = 9.81;
}
