#include <Arduino.h>
#include <IntegerRayOpticalOutput.h>
#include <Engine/RayBuffer.h>
#include <string.h>

using namespace Inertia::Components::OpticalOutput;
using IntegerRay::OpticalOutput::EngineTransmitter;
using IntegerRay::OpticalOutput::RayDrawer;

template<uint16_t Count, uint8_t Channels>
struct FakeEngine
{
	static constexpr uint16_t NativeLedCount = Count;
	static constexpr uint8_t NativeChannelCount = Channels;
	uint8_t Buffer[Count * Channels]{};
	uint16_t Pushes = 0;
	bool Ready = true;
	bool Fail = false;
	uint8_t* GetStoppedNativeBuffer() { return Ready ? Buffer : nullptr; }
	bool PushStoppedNativeBuffer() { ++Pushes; return !Fail; }
};

#define CHECK(x) do { if (!(x)) { Serial.print(F("FAIL line ")); Serial.println(__LINE__); return false; } } while (false)

template<uint8_t Lanes, uint8_t Channels = 4>
bool CheckLanes()
{
	constexpr uint16_t count = Lanes * 2;
	FakeEngine<count, Channels> engine;
	using Output = EngineTransmitter<FakeEngine<count, Channels>, count, 1, 1, Lanes, Channels, 8>;
	const auto high = IntegerRay::ColorModel::Internal::FromRGB(20, 20, 20);
	const auto low = IntegerRay::ColorModel::Internal::FromRGB(5, 5, 5);
	Output output(engine, IntegerRay::ColorModel::Output::Component(high.red),
		IntegerRay::ColorModel::Output::Component(low.red));
	RayDrawer<1, 8, 1, Lanes> drawer(high, low);
	IntegerRay::Engine::TemplateRayBuffer<count> expected;
	const uint8_t payload[] = { 'H', 'a', 'l', 'l', 0x12, 0x34, 0xA5, 0xFF };
	Packet<8> packet;
	CHECK(packet.Build(payload, sizeof(payload)) == ErrorEnum::None);
	CHECK(!output.IsStepDue(0));
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None && drawer.Start(payload, sizeof(payload)) == ErrorEnum::None);
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::Busy);
	uint32_t now = UINT32_MAX - 100000UL;
	CHECK(output.IsStepDue(now));
	for (uint16_t cell = 0; cell < DiscoveryLink::EncodedCells; ++cell)
	{
		CHECK(output.IsStepDue(now));
		CHECK(output.Step(now) && drawer.OnDraw(expected, now, 0));
		for (uint16_t led = 0; led < count; ++led)
		{
			const uint8_t value = IntegerRay::ColorModel::Output::Component(expected.Buffer[led].red);
			for (uint8_t channel = 0; channel < Channels; ++channel)
				CHECK(engine.Buffer[led * Channels + channel] == (channel < 3 ? value : 0));
		}
		const uint16_t pushes = engine.Pushes;
		CHECK(!output.IsStepDue(now + DiscoveryLink::CellMicros - 1));
		CHECK(output.Step(now + 1) && engine.Pushes == pushes);
		now += DiscoveryLink::CellMicros;
	}
	CHECK(output.IsStepDue(now));
	CHECK(output.Step(now) && drawer.OnDraw(expected, now, 0));
	CHECK(!output.IsStepDue(now + DiscoveryLink::PayloadHandoverMicros - 1));
	now += DiscoveryLink::PayloadHandoverMicros;
	const uint32_t groups = ParallelLink<Lanes>::TotalGroups(packet.GetSize());
	for (uint32_t cell = 0; cell < groups * 5; ++cell)
	{
		CHECK(output.IsStepDue(now));
		CHECK(output.Step(now) && drawer.OnDraw(expected, now, 0));
		CHECK(!output.IsStepDue(now + DiscoveryLink::CellMicros - 1));
		for (uint16_t led = 0; led < count; ++led)
		{
			const uint8_t value = IntegerRay::ColorModel::Output::Component(expected.Buffer[led].red);
			for (uint8_t channel = 0; channel < Channels; ++channel)
				CHECK(engine.Buffer[led * Channels + channel] == (channel < 3 ? value : 0));
		}
		now += DiscoveryLink::CellMicros;
	}
	CHECK(output.IsStepDue(now));
	CHECK(output.Step(now) && drawer.OnDraw(expected, now, 0));
	CHECK(output.IsActive());
	CHECK(!output.IsStepDue(now + DiscoveryLink::TrailingPauseMicros - 1));
	now += DiscoveryLink::TrailingPauseMicros;
	CHECK(output.IsStepDue(now));
	CHECK(output.Step(now) && drawer.OnDraw(expected, now, 0));
	CHECK(output.IsComplete() && drawer.IsComplete() && !output.IsStepDue(now));
	for (uint16_t i = 0; i < sizeof(engine.Buffer); ++i) CHECK(engine.Buffer[i] == 0);
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None && output.Step(now));
	CHECK(output.Cancel());
	CHECK(!output.IsStepDue(now));
	for (uint16_t i = 0; i < sizeof(engine.Buffer); ++i) CHECK(engine.Buffer[i] == 0);
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None);
	engine.Fail = true;
	CHECK(!output.Step(now) && output.HasTransportFailed() && !output.IsComplete());
	CHECK(!output.IsStepDue(now + DiscoveryLink::CellMicros));
	CHECK(!output.Step(now + 1));
	engine.Fail = false;
	CHECK(output.Cancel() && output.HasTransportFailed());
	for (uint16_t i = 0; i < sizeof(engine.Buffer); ++i) CHECK(engine.Buffer[i] == 0);
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None && output.Step(now));
	CHECK(output.Step(now + DiscoveryLink::CellMicros + DiscoveryLink::MaxLatenessMicros + 1));
	CHECK(output.GetLastError() == ErrorEnum::TimingOverrun && !output.IsActive());
	for (uint16_t i = 0; i < sizeof(engine.Buffer); ++i) CHECK(engine.Buffer[i] == 0);
	engine.Ready = false;
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None && !output.Step(now));
	CHECK(output.HasTransportFailed());
	Output invalid(engine, 20, 0);
	CHECK(invalid.Start(payload, sizeof(payload)) == ErrorEnum::InvalidLevels);
	return true;
}

bool CheckDeadlineLateness()
{
	FakeEngine<1, 4> engine;
	EngineTransmitter<FakeEngine<1, 4>, 1, 1, 0, 1, 4, 4> output(engine, 20, 5);
	const uint8_t payload[] = { 0xA5 };
	const uint32_t start = UINT32_MAX - 10000UL;
	CHECK(output.Start(payload, sizeof(payload)) == ErrorEnum::None && output.IsStepDue(start));
	CHECK(output.Step(start));
	const uint32_t first = start + DiscoveryLink::CellMicros;
	CHECK(!output.IsStepDue(first - 1) && output.IsStepDue(first));
	CHECK(output.Step(first + DiscoveryLink::MaxLatenessMicros));
	const uint32_t second = first + DiscoveryLink::CellMicros;
	CHECK(!output.IsStepDue(second - 1) && output.IsStepDue(second));
	CHECK(output.Step(second + DiscoveryLink::MaxLatenessMicros + 1));
	CHECK(output.GetLastError() == ErrorEnum::TimingOverrun && !output.IsActive());
	CHECK(!output.IsStepDue(second + DiscoveryLink::CellMicros));
	return true;
}

void setup()
{
	Serial.begin(115200);
	const bool ok = CheckDeadlineLateness() && CheckLanes<1>() && CheckLanes<2>() && CheckLanes<4>() && CheckLanes<8>()
		&& CheckLanes<16>() && CheckLanes<32>() && CheckLanes<64>()
		&& CheckLanes<1, 3>() && CheckLanes<4, 3>();
	Serial.println(ok ? F("PASS") : F("FAIL"));
}
void loop() {}
