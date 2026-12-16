#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include <atomic>
#include "TKSynth.generated.h"

// Plain C++ (not reflected), used only by UTKSynth.
enum class ETKWave : uint8 { Sine, Triangle, Noise };

struct FTKSynthVoice
{
	ETKWave Wave = ETKWave::Sine;
	float StartDelay = 0.f;  // seconds before it sounds
	float FreqStart = 440.f;
	float FreqEnd = 440.f;
	float Amp = 0.f;
	float DecayTime = 0.2f;  // exponential envelope time constant
	float Duration = 0.5f;
	float LowpassCoef = 1.f; // 0..1, noise only
	float Pan = 0.f;         // -1 left .. 1 right
	// audio-thread runtime state
	float Age = 0.f;
	float Phase = 0.f;
	float Filter = 0.f;
	bool bActive = false;
};


/**
 * All game audio, synthesized: a deep drone that gains a voice per colony depth,
 * plucks with rising pitch for purchase streaks, a whale ping for new depths,
 * and a ping-pong echo that makes everything sound underwater. Background music: a slow four-chord pad
 * (A minor, 12 s per chord, voices glide) with sparse pentatonic bells, all through the same echo.
 * Public Play* calls run on the game thread and queue work to the audio thread via SynthCommand.
 */
UCLASS()
class UTKSynth : public USynthComponent
{
	GENERATED_BODY()

public:
	void PlayBuy(int32 Tier, int32 Streak);
	void PlayHeart();
	void PlaySwarm();
	void PlayEruption();
	void PlayWhalePing();
	void PlayUpgrade();
	void SetDroneLayers(int32 Layers);

protected:
	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	static constexpr int32 MaxVoices = 32;
	static constexpr int32 DroneVoices = 9;

	void Queue(const FTKSynthVoice& Voice);
	static float NoteHz(float SemitonesFromA2);

	// ---- Audio-thread state (touch only inside SynthCommand or OnGenerateAudio) ----
	void StartVoice(const FTKSynthVoice& Voice);
	float NextNoise();

	TArray<FTKSynthVoice> Voices;
	TArray<float> DelayLeft;
	TArray<float> DelayRight;
	int32 DelayWrite = 0;
	int32 DelayLeftSamples = 1;
	int32 DelayRightSamples = 1;
	float SampleRateHz = 48000.f;
	uint32 NoiseState = 0x9E3779B9u;
	float DronePhase[DroneVoices] = {};
	float DroneGain[DroneVoices] = {};
	float DroneTarget[DroneVoices] = {};
	std::atomic<int32> DroneLayers{0}; // game thread writes, audio thread reads: works before Start()
	float DroneLfo = 0.f;
	float DroneFilter = 0.f;
	void UpdateMusic(float Dt, float& L, float& R);
	static constexpr int32 PadVoices = 4;
	float PadPhase[PadVoices * 2] = {};
	float PadHz[PadVoices] = {};
	float PadFilterL = 0.f;
	float PadFilterR = 0.f;
	double MusicTime = 0.0;
	float BellIn = 4.f;
};
