#include "Vehicle/VehicleTuningData.h"

UVehicleTuningData::UVehicleTuningData()
{
	// Four corners on the underside of the default 400 x 200 x 100 body.
	HoverPoints = {
		FVector(150.0, -80.0, -50.0),
		FVector(150.0, 80.0, -50.0),
		FVector(-150.0, -80.0, -50.0),
		FVector(-150.0, 80.0, -50.0),
	};

	// Default steering curve: weak at standstill, full at low speed, about half at top speed.
	FRichCurve* Curve = SteeringBySpeed.GetRichCurve();
	Curve->AddKey(0.0f, 0.35f);
	Curve->AddKey(0.15f, 1.0f);
	Curve->AddKey(1.0f, 0.55f);

	// Default acceleration curve (developer decision: reach top speed more slowly): a strong pull up to
	// about 80% of top speed, then a long, gentle tail, so 85% takes ~3 s, 95% ~7 s and 99% ~11 s at
	// full throttle. Linear keys so the shape between them is exactly what was measured.
	FRichCurve* Accel = AccelerationBySpeed.GetRichCurve();
	const TPair<float, float> AccelKeys[] = {
		{ 0.0f, 1.0f }, { 0.5f, 0.75f }, { 0.8f, 0.36f }, { 0.85f, 0.16f }, { 0.95f, 0.03f }, { 0.99f, 0.013f }, { 1.0f, 0.0f },
	};
	for (const TPair<float, float>& Key : AccelKeys)
	{
		Accel->SetKeyInterpMode(Accel->AddKey(Key.Key, Key.Value), RCIM_Linear);
	}
}
