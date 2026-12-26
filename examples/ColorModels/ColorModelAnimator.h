#ifndef _COLOR_MODEL_ANIMATOR_h
#define _COLOR_MODEL_ANIMATOR_h

#include <Arduino.h>
#include <IntegerRay.h>
#include <IntegerTrigonometry16.h>

class ColorModelAnimator : public IntegerRay::IRayDrawer
{
public:
	enum class Model : uint8_t { Hsv, Oklch, OklchRelative, OklchPastel, Evenlab, Evenlch, Count };

	static constexpr uint32_t CycleDurationMicros = 2000000;
	static_assert(CycleDurationMicros > 0, "Cycle duration must be nonzero.");
	static constexpr IntegerRay::component_t Lightness = IntegerRay::COMPONENT_MAX / 2;
	static constexpr IntegerRay::component_t Chroma = IntegerRay::COMPONENT_MAX / 16;
	static constexpr IntegerRay::component_t EvenChroma = IntegerRay::COMPONENT_MAX / 5;
	static constexpr IntegerRay::component_t Saturation = IntegerRay::COMPONENT_MAX * 3UL / 4;
	static constexpr IntegerRay::component_t HsvValue = IntegerRay::COMPONENT_MAX / 8;

	Model GetModel() const { return CurrentModel; }

	bool OnDraw(IntegerRay::IRayBuffer& buffer, const uint32_t timestamp,
		const uint16_t /*frameCounter*/) override
	{
		if (!Started)
		{
			LastTimestamp = timestamp;
			Started = true;
		}
		const uint32_t delta = timestamp - LastTimestamp;
		LastTimestamp = timestamp;
		uint32_t cycles = delta / CycleDurationMicros;
		const uint32_t remainder = delta % CycleDurationMicros;
		const uint32_t remaining = CycleDurationMicros - CycleElapsed;
		if (remainder >= remaining)
		{
			CycleElapsed = remainder - remaining;
			++cycles;
		}
		else CycleElapsed += remainder;
		CurrentModel = Model((uint8_t(CurrentModel) + (cycles % uint8_t(Model::Count))) % uint8_t(Model::Count));
		ReportModel();

		using UFraction32 = IntegerSignal::FixedPoint::ScalarFraction::UFraction32;
		const uint32_t rotation = UFraction32::GetScalar<uint32_t>(
			CycleElapsed, CycleDurationMicros) >> 15;
		const uint32_t fullTurn = uint32_t(IntegerSignal::Trigonometry::ANGLE_RANGE) + 1;
		const uint16_t count = buffer.GetCount();
		for (uint16_t index = 0; index < count; ++index)
		{
			const IntegerSignal::Trigonometry::angle_t hue =
				IntegerSignal::Trigonometry::angle_t(rotation + ((uint32_t(index) * fullTurn) / count));
			buffer.Set(MakeColor(hue), index);
		}
		return true;
	}

private:
	Model CurrentModel = Model::Hsv;
	Model ReportedModel = Model::Count;
	bool Started = false;
	uint32_t LastTimestamp = 0;
	uint32_t CycleElapsed = 0;

	void ReportModel()
	{
		if (CurrentModel == ReportedModel || !Serial) return;
		ReportedModel = CurrentModel;
		Serial.print(F("Color model: "));
		switch (CurrentModel)
		{
		case Model::Hsv: Serial.println(F("HSV")); break;
		case Model::Oklch: Serial.println(F("Oklch")); break;
		case Model::OklchRelative: Serial.println(F("Oklch relative saturation")); break;
		case Model::OklchPastel: Serial.println(F("Oklch pastel saturation")); break;
		case Model::Evenlab: Serial.println(F("Evenlab (Cartesian a/b circle)")); break;
		case Model::Evenlch: Serial.println(F("Evenlch (corrected hue)")); break;
		case Model::Count: break;
		}
	}

	IntegerRay::color_t MakeColor(const IntegerSignal::Trigonometry::angle_t hue) const
	{
		using namespace IntegerSignal;
		switch (CurrentModel)
		{
		case Model::Hsv:
			return RgbFraction16::ColorHsv(hue, Saturation, HsvValue);
		case Model::Oklch:
			return RgbFraction16::ColorOklch(Lightness, Chroma, hue);
		case Model::OklchRelative:
			return RgbFraction16::ColorOklchRelative(Lightness, Saturation, hue);
		case Model::OklchPastel:
			return RgbFraction16::ColorOklchPastel(Lightness, Saturation, hue);
		case Model::Evenlab:
		{
			const Evenlab::evenlab_t lab = { Lightness,
				FixedPoint::ScalarFraction::Fraction(EvenChroma, Trigonometry::Cosine16(hue)),
				FixedPoint::ScalarFraction::Fraction(EvenChroma, Trigonometry::Sine16(hue)) };
			return RgbFraction16::ColorEvenlab(lab);
		}
		case Model::Evenlch:
			return RgbFraction16::ColorEvenlch(Lightness, EvenChroma, hue);
		case Model::Count:
			break;
		}
		return RgbFraction16::BLACK; // Count is a sentinel, never an active model.
	}
};

#endif
