#pragma once

class AAthlete;
class FAthletePads;

/** Makes two athletes give a little where they hit each other. The ground and the ball stay as hard as they were. */
namespace Pads
{
	/** Pads for everyone who is on the field already. Each pair of athletes is looked after by the one who came later. */
	FAthletePads* PutOn(const AAthlete& Athlete);
	void TakeOff(FAthletePads*& Pads);
}
