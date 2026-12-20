#define _TASK_OO_CALLBACKS
#include <TScheduler.hpp>
#include <IntegerRay.h>
#include <string.h>

class FakeDriver : public IntegerRay::IExternalBufferStripDriver
{
public:
	bool Ready = true;
	bool Accept = true;
	bool PushResult = true;
	uint16_t Sets = 0;
	uint16_t Pushes = 0;
	uint8_t Last[6]{};
	const uint8_t* Buffer = nullptr;
	uint16_t GetCount() override { return 2; }
	bool IsReady() override { return Ready; }
	bool SetBuffer(const uint8_t* buffer, size_t size) override
	{
		++Sets;
		if (!Accept || size != sizeof(Last)) return false;
		Buffer = buffer;
		return true;
	}
	bool Push() override
	{
		++Pushes;
		if (!PushResult) return false;
		memcpy(Last, Buffer, sizeof(Last));
		return true;
	}
};

TS::Scheduler Scheduler;

template<IntegerRay::Engine::ConversionModeEnum Conversion>
bool CheckMode()
{
	FakeDriver Driver;
	using Engine = IntegerRay::Engine::TemplateRayEngine<IntegerRay::ColorModel::Output::Grb, 2, Conversion, FakeDriver>;
	Engine RayEngine(Scheduler, Driver);
	if (!RayEngine.Setup()) return false;
	uint8_t* const buffer = RayEngine.GetStoppedNativeBuffer();
	if (!buffer) return false;
	for (uint8_t i = 0; i < 6; ++i) buffer[i] = i + 1;
	if (!RayEngine.PushStoppedNativeBuffer() || Driver.Pushes != 1) return false;
	for (uint8_t i = 0; i < 6; ++i) if (Driver.Last[i] != i + 1) return false;
	Driver.Ready = false;
	if (RayEngine.PushStoppedNativeBuffer() || Driver.Pushes != 1) return false;
	Driver.Ready = true;
	Driver.Accept = false;
	if (RayEngine.PushStoppedNativeBuffer() || Driver.Pushes != 1) return false;
	Driver.Accept = true;
	Driver.PushResult = false;
	if (RayEngine.PushStoppedNativeBuffer() || Driver.Pushes != 2) return false;
	Driver.PushResult = true;
	RayEngine.Start();
	if (RayEngine.GetStoppedNativeBuffer() || RayEngine.PushStoppedNativeBuffer()) return false;
	RayEngine.Stop();
	if (RayEngine.GetStoppedNativeBuffer() != buffer) return false;
	return RayEngine.PushStoppedNativeBuffer() && Driver.Pushes == 3;
}

bool Check()
{
	return CheckMode<IntegerRay::Engine::ConversionModeEnum::ReuseDrawBuffer>()
		&& CheckMode<IntegerRay::Engine::ConversionModeEnum::SeparateOutputBuffer>();
}

void setup()
{
	Serial.begin(115200);
	Serial.println(Check() ? F("PASS") : F("FAIL"));
}
void loop() {}
