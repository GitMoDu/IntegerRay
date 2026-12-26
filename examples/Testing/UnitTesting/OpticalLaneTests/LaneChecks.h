#ifndef _OPTICAL_LANE_CHECKS_h_
#define _OPTICAL_LANE_CHECKS_h_

#include <IntegerRayOpticalOutput.h>
#include <Engine/RayBuffer.h>
#include <string.h>

namespace OpticalLaneChecks
{
using namespace Inertia::Components::OpticalOutput;
using IntegerRay::OpticalOutput::Levels;
using IntegerRay::OpticalOutput::RayDrawer;
using IntegerRay::OpticalOutput::MonochromeRayDrawer;

#define LANE_CHECK(condition) do { if (!(condition)) { ReportLaneFailure(__LINE__); return false; } } while (false)

static int8_t Decode(const uint8_t group)
{
	if (group == FourBFiveB::TerminateCode) { return 16; }
	for (uint8_t i = 0; i < 16; ++i)
	{
		if (FourBFiveB::Encode(i) == group) { return static_cast<int8_t>(i); }
	}
	return -1;
}

template<uint8_t Lanes>
static bool RunCase(const uint8_t payloadSize, const uint8_t profileId)
{
	using Drawer = RayDrawer<1, 16, 1, Lanes>;
	static_assert(Drawer::RequiredLedCount == Lanes * 2 - 1, "Invalid lane layout");
	Drawer drawer;
	IntegerRay::Engine::TemplateRayBuffer<Lanes * 2> buffer;
	uint8_t payload[16];
	for (uint8_t i = 0; i < sizeof(payload); ++i) { payload[i] = uint8_t(0x93 + i * 37); }
	payload[0] = 0x12;
	payload[1] = 0x34;
	Packet<16> packet;
	LANE_CHECK(packet.Build(payload, payloadSize) == ErrorEnum::None);
	LANE_CHECK(drawer.Start(payload, payloadSize) == ErrorEnum::None);
	LANE_CHECK(Drawer::Mode == profileId);

	const uint8_t profileCode = FourBFiveB::Encode(profileId);
	uint32_t now = UINT32_MAX - 100000UL;
	for (uint8_t cell = 0; cell < DiscoveryLink::EncodedCells; ++cell)
	{
		const bool expectedHigh = cell < DiscoveryLink::PrefixCells
			? (cell == 0 || cell == 2 || cell == 4 || cell == 5)
			: ((profileCode & (0x10 >> (cell - DiscoveryLink::PrefixCells))) != 0);
		LANE_CHECK(drawer.OnDraw(buffer, now, 0));
		LANE_CHECK(drawer.GetState() == StateEnum::LeadingGuard);
		for (uint16_t led = 0; led < Lanes * 2; ++led)
		{
			const auto expected = led % 2 == 0 ? (expectedHigh ? Levels::DefaultHigh : Levels::DefaultLow) : 0;
			LANE_CHECK(buffer.Buffer[led].red == expected);
		}
		now += DiscoveryLink::CellMicros;
	}
	LANE_CHECK(drawer.OnDraw(buffer, now, 0));
	LANE_CHECK(drawer.OnDraw(buffer, now + DiscoveryLink::PayloadHandoverMicros - 1, 0));
	for (uint8_t lane = 0; lane < Lanes; ++lane)
	{
		LANE_CHECK(buffer.Buffer[lane * 2].red == Levels::DefaultLow);
		LANE_CHECK(buffer.Buffer[lane * 2 + 1].red == 0);
	}
	now += DiscoveryLink::PayloadHandoverMicros;
	LANE_CHECK(drawer.OnDraw(buffer, now, 0));

	const uint16_t groupCount = static_cast<uint16_t>(ParallelLink<Lanes>::TotalGroups(packet.GetSize()));
	LANE_CHECK(drawer.GetNominalDurationMicros() == uint64_t(DiscoveryLink::PayloadHandoverMicros)
		+ DiscoveryLink::TrailingPauseMicros
		+ uint64_t(DiscoveryLink::EncodedCells + groupCount * 5) * DiscoveryLink::CellMicros);

	uint8_t recovered[Packet<16>::Capacity]{};
	uint32_t decodedNibbles = 0;
	bool sawTerminate = false;
	uint8_t groups[Lanes]{};
	for (uint16_t group = 0; group < groupCount; ++group)
	{
		memset(groups, 0, sizeof(groups));
		for (uint8_t cell = 0; cell < 5; ++cell)
		{
			LANE_CHECK(drawer.GetState() == StateEnum::Sending);
			for (uint8_t lane = 0; lane < Lanes; ++lane)
			{
				const bool high = buffer.Buffer[lane * 2].red == Levels::DefaultHigh;
				LANE_CHECK(buffer.Buffer[lane * 2].red == (high ? Levels::DefaultHigh : Levels::DefaultLow));
				groups[lane] = uint8_t((groups[lane] << 1) | (high ? 1 : 0));
				LANE_CHECK(buffer.Buffer[lane * 2 + 1].red == 0);
			}
			now += DiscoveryLink::CellMicros;
			LANE_CHECK(drawer.OnDraw(buffer, now, 0));
		}
		for (uint8_t lane = 0; lane < Lanes; ++lane)
		{
			const int8_t sym = Decode(groups[lane]);
			LANE_CHECK(sym >= 0);
			if (sym == 16)
			{
				sawTerminate = true;
			}
			else
			{
				LANE_CHECK(!sawTerminate);
				const uint32_t byteIdx = decodedNibbles >> 1;
				if ((decodedNibbles & 1U) == 0) { recovered[byteIdx] = uint8_t(sym << 4); }
				else { recovered[byteIdx] |= uint8_t(sym); }
				++decodedNibbles;
			}
		}
	}
	LANE_CHECK(sawTerminate && decodedNibbles == packet.GetNibbleCount());
	LANE_CHECK(memcmp(recovered, packet.GetData(), packet.GetSize()) == 0);
	LANE_CHECK(drawer.GetState() == StateEnum::TrailingGuard);
	LANE_CHECK(drawer.OnDraw(buffer, now + DiscoveryLink::TrailingPauseMicros - 1, 0));
	LANE_CHECK(!drawer.IsComplete());
	for (uint8_t lane = 0; lane < Lanes; ++lane)
	{
		LANE_CHECK(buffer.Buffer[lane * 2].red == Levels::DefaultLow);
		LANE_CHECK(buffer.Buffer[lane * 2 + 1].red == 0);
	}
	LANE_CHECK(drawer.OnDraw(buffer, now + DiscoveryLink::TrailingPauseMicros, 0));
	LANE_CHECK(drawer.IsComplete() && drawer.GetLastError() == ErrorEnum::None);
	return true;
}

template<uint8_t Lanes>
static bool RunCameraSampling()
{
	const uint8_t payload[] = { 0x12, 0x34, 0xA5, 0xC7, 0x81, 0x42, 0xFF };
	RayDrawer<1, 7, 0, Lanes> drawer;
	IntegerRay::Engine::TemplateRayBuffer<Lanes> buffer;
	Packet<7> packet;
	LANE_CHECK(packet.Build(payload, sizeof(payload)) == ErrorEnum::None);
	LANE_CHECK(drawer.Start(payload, sizeof(payload)) == ErrorEnum::None);
	const uint32_t payloadStart = DiscoveryLink::EncodedCells * DiscoveryLink::CellMicros
		+ DiscoveryLink::PayloadHandoverMicros;
	const uint16_t totalCells = static_cast<uint16_t>(ParallelLink<Lanes>::TotalGroups(packet.GetSize()) * 5);
	const uint32_t start = UINT32_MAX - 100000UL;
	uint32_t nextFrame = 0;
	uint16_t received = 0;
	uint8_t groups[Lanes]{};
	const uint32_t deadline = static_cast<uint32_t>(drawer.GetNominalDurationMicros()) + 1000;
	for (uint32_t elapsed = 0; elapsed <= deadline; elapsed += 1000)
	{
		LANE_CHECK(drawer.OnDraw(buffer, start + elapsed, 0));
		if (elapsed >= nextFrame)
		{
			nextFrame += 16667;
			if (elapsed >= payloadStart && received < totalCells)
			{
				const uint32_t offset = elapsed - payloadStart;
				const uint32_t cell = offset / DiscoveryLink::CellMicros;
				const uint32_t phase = offset % DiscoveryLink::CellMicros;
				if (cell == received && phase >= 5000 && phase <= 28000)
				{
					LANE_CHECK(drawer.GetState() == StateEnum::Sending);
					for (uint8_t lane = 0; lane < Lanes; ++lane)
					{
						const bool high = buffer.Buffer[lane].red == Levels::DefaultHigh;
						LANE_CHECK(buffer.Buffer[lane].red == (high ? Levels::DefaultHigh : Levels::DefaultLow));
						groups[lane] = uint8_t((groups[lane] << 1) | (high ? 1 : 0));
						if (received % 5 == 4)
						{
							const uint32_t nibbleIndex = uint32_t(received / 5) * Lanes + lane;
							int8_t expected = 16;
							if (nibbleIndex < packet.GetNibbleCount())
							{
								const uint8_t b = packet.GetData()[nibbleIndex >> 1];
								expected = static_cast<int8_t>((nibbleIndex & 1U) == 0 ? (b >> 4) : (b & 0x0F));
							}
							LANE_CHECK(Decode(groups[lane]) == expected);
							groups[lane] = 0;
						}
					}
					++received;
				}
			}
		}
		if (drawer.IsComplete()) { break; }
	}
	LANE_CHECK(drawer.IsComplete() && drawer.GetLastError() == ErrorEnum::None);
	LANE_CHECK(received == totalCells);
	return true;
}

template<uint8_t Lanes>
static bool Run(const uint8_t profileId)
{
	return RunCase<Lanes>(1, profileId) && RunCase<Lanes>(2, profileId)
		&& RunCase<Lanes>(7, profileId) && RunCase<Lanes>(9, profileId)
		&& RunCameraSampling<Lanes>();
}

static bool RunOneLaneEquivalence()
{
	const uint8_t payload[] = { 0x12, 0x34, 0xA5 };
	RayDrawer<1, 3, 0, 1> drawer;
	MonochromeTransmitter<3> mono;
	MonochromeRayDrawer<1, 3> monoDrawer;
	IntegerRay::Engine::TemplateRayBuffer<1> buffer;
	IntegerRay::Engine::TemplateRayBuffer<1> monoBuffer;
	Packet<3> packet;
	LANE_CHECK(packet.Build(payload, sizeof(payload)) == ErrorEnum::None);
	LANE_CHECK(drawer.Start(payload, sizeof(payload)) == ErrorEnum::None && mono.Start(payload, sizeof(payload)) == ErrorEnum::None);
	LANE_CHECK(monoDrawer.Start(payload, sizeof(payload)) == ErrorEnum::None);
	uint32_t now = 123;
	for (uint16_t cell = 0; cell < DiscoveryLink::EncodedCells; ++cell)
	{
		mono.Step(now);
		LANE_CHECK(drawer.OnDraw(buffer, now, 0));
		LANE_CHECK(monoDrawer.OnDraw(monoBuffer, now, 0));
		LANE_CHECK(buffer.Buffer[0].red == (mono.IsHigh() ? Levels::DefaultHigh : Levels::DefaultLow));
		LANE_CHECK(monoBuffer.Buffer[0].red == buffer.Buffer[0].red);
		now += DiscoveryLink::CellMicros;
	}
	mono.Step(now);
	LANE_CHECK(drawer.OnDraw(buffer, now, 0));
	LANE_CHECK(monoDrawer.OnDraw(monoBuffer, now, 0));
	LANE_CHECK(buffer.Buffer[0].red == Levels::DefaultLow && monoBuffer.Buffer[0].red == Levels::DefaultLow);
	now += DiscoveryLink::PayloadHandoverMicros;
	const uint16_t totalPayloadCells = static_cast<uint16_t>(MonochromeLink::TotalGroups(packet.GetSize()) * 5);
	for (uint16_t cell = 0; cell < totalPayloadCells; ++cell)
	{
		mono.Step(now);
		LANE_CHECK(drawer.OnDraw(buffer, now, 0));
		LANE_CHECK(monoDrawer.OnDraw(monoBuffer, now, 0));
		LANE_CHECK(buffer.Buffer[0].red == (mono.IsHigh() ? Levels::DefaultHigh : Levels::DefaultLow));
		LANE_CHECK(monoBuffer.Buffer[0].red == buffer.Buffer[0].red);
		now += DiscoveryLink::CellMicros;
	}
	mono.Step(now);
	LANE_CHECK(drawer.OnDraw(buffer, now, 0));
	LANE_CHECK(monoDrawer.OnDraw(monoBuffer, now, 0));
	LANE_CHECK(buffer.Buffer[0].red == Levels::DefaultLow && monoBuffer.Buffer[0].red == Levels::DefaultLow);
	now += DiscoveryLink::TrailingPauseMicros;
	mono.Step(now);
	LANE_CHECK(drawer.OnDraw(buffer, now, 0));
	LANE_CHECK(monoDrawer.OnDraw(monoBuffer, now, 0));
	LANE_CHECK(mono.IsComplete() && drawer.IsComplete() && monoDrawer.IsComplete());
	LANE_CHECK(buffer.Buffer[0].red == 0 && monoBuffer.Buffer[0].red == 0);
	return true;
}

#undef LANE_CHECK
}
#endif
