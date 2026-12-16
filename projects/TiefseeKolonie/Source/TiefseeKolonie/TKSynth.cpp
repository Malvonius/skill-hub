#include "TKSynth.h"

namespace
{
	constexpr int32 Pentatonic[5] = { 0, 3, 5, 7, 10 }; // minor pentatonic: any order sounds fine
	constexpr float DroneHz[] = { 55.f, 82.41f, 110.f, 130.81f, 164.81f, 196.f, 220.f, 246.94f, 329.63f };
	constexpr float EchoFeedback = 0.38f;
	constexpr float EchoMix = 0.35f;
	constexpr float MasterGain = 0.9f;
}

float UTKSynth::NoteHz(float SemitonesFromA2)
{
	return 110.f * FMath::Pow(2.f, SemitonesFromA2 / 12.f);
}

bool UTKSynth::Init(int32& SampleRate)
{
	SampleRateHz = static_cast<float>(FMath::Max(8000, SampleRate));
	NumChannels = 2;
	Voices.SetNum(MaxVoices);
	const int32 DelayLen = FMath::CeilToInt(SampleRateHz * 0.6f);
	DelayLeft.SetNumZeroed(DelayLen);
	DelayRight.SetNumZeroed(DelayLen);
	DelayLeftSamples = FMath::Clamp(FMath::RoundToInt(SampleRateHz * 0.31f), 1, DelayLen - 1);
	DelayRightSamples = FMath::Clamp(FMath::RoundToInt(SampleRateHz * 0.43f), 1, DelayLen - 1);
	DelayWrite = 0;
	return true;
}

void UTKSynth::Queue(const FTKSynthVoice& Voice)
{
	SynthCommand([this, Voice]() { StartVoice(Voice); });
}

void UTKSynth::StartVoice(const FTKSynthVoice& Voice)
{
	if (Voices.Num() == 0)
	{
		return; // Init not run yet
	}
	int32 Slot = INDEX_NONE;
	float OldestAge = -1.f;
	for (int32 i = 0; i < Voices.Num(); ++i)
	{
		if (!Voices[i].bActive)
		{
			Slot = i;
			break;
		}
		if (Voices[i].Age > OldestAge)
		{
			OldestAge = Voices[i].Age;
			Slot = i;
		}
	}
	FTKSynthVoice& V = Voices[Slot];
	V = Voice;
	V.Age = 0.f;
	V.Phase = 0.f;
	V.Filter = 0.f;
	V.DecayTime = FMath::Max(0.005f, V.DecayTime);
	V.Duration = FMath::Max(0.01f, V.Duration);
	V.bActive = true;
}

float UTKSynth::NextNoise()
{
	// xorshift32: cheap, allocation-free, fine for audio noise
	NoiseState ^= NoiseState << 13;
	NoiseState ^= NoiseState >> 17;
	NoiseState ^= NoiseState << 5;
	return static_cast<float>(NoiseState) * (2.f / 4294967295.f) - 1.f;
}

int32 UTKSynth::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	FMemory::Memzero(OutAudio, sizeof(float) * NumSamples);
	const int32 Layers = DroneLayers.load(std::memory_order_relaxed);
	for (int32 i = 0; i < DroneVoices; ++i)
	{
		DroneTarget[i] = i < Layers ? 0.05f / (1.f + 0.25f * i) : 0.f;
	}
	const int32 Channels = FMath::Max(1, NumChannels);
	const int32 Frames = NumSamples / Channels;
	const float Dt = 1.f / SampleRateHz;
	const int32 DelayLen = DelayLeft.Num();

	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		float L = 0.f;
		float R = 0.f;

		for (FTKSynthVoice& V : Voices)
		{
			if (!V.bActive)
			{
				continue;
			}
			if (V.StartDelay > 0.f)
			{
				V.StartDelay -= Dt;
				continue;
			}
			const float T = FMath::Min(1.f, V.Age / V.Duration);
			const float Glide = 1.f - (1.f - T) * (1.f - T); // ease-out pitch glide
			V.Phase += FMath::Lerp(V.FreqStart, V.FreqEnd, Glide) * Dt;
			V.Phase -= FMath::FloorToFloat(V.Phase);

			float S;
			switch (V.Wave)
			{
			case ETKWave::Sine:     S = FMath::Sin(UE_TWO_PI * V.Phase); break;
			case ETKWave::Triangle: S = 4.f * FMath::Abs(V.Phase - 0.5f) - 1.f; break;
			default:                V.Filter += V.LowpassCoef * (NextNoise() - V.Filter); S = V.Filter; break;
			}
			const float Attack = FMath::Min(1.f, V.Age / 0.004f); // 4 ms: no click
			const float Sample = S * V.Amp * Attack * FMath::Exp(-V.Age / V.DecayTime);
			L += Sample * (1.f - FMath::Max(0.f, V.Pan));
			R += Sample * (1.f + FMath::Min(0.f, V.Pan));

			V.Age += Dt;
			if (V.Age >= V.Duration)
			{
				V.bActive = false;
			}
		}

		UpdateMusic(Dt, L, R);

		// Drone: one slow, breathing voice per colony depth.
		DroneLfo += Dt * 0.05f;
		DroneLfo -= FMath::FloorToFloat(DroneLfo);
		float Drone = 0.f;
		for (int32 i = 0; i < DroneVoices; ++i)
		{
			DroneGain[i] += (DroneTarget[i] - DroneGain[i]) * 0.00003f; // ~0.7 s fade
			if (DroneGain[i] < 1e-5f && DroneTarget[i] <= 0.f)
			{
				continue;
			}
			DronePhase[i] += DroneHz[i] * Dt;
			DronePhase[i] -= FMath::FloorToFloat(DronePhase[i]);
			const float Breath = 0.7f + 0.3f * FMath::Sin(UE_TWO_PI * (DroneLfo * (i + 1) + 0.17f * i));
			Drone += DroneGain[i] * Breath * (FMath::Sin(UE_TWO_PI * DronePhase[i]) + 0.3f * FMath::Sin(2.f * UE_TWO_PI * DronePhase[i]));
		}
		DroneFilter += 0.08f * (Drone - DroneFilter);
		L += DroneFilter;
		R += DroneFilter;

		// Ping-pong echo: the "underwater room".
		if (DelayLen > 0)
		{
			const float EchoL = DelayLeft[(DelayWrite - DelayLeftSamples + DelayLen) % DelayLen];
			const float EchoR = DelayRight[(DelayWrite - DelayRightSamples + DelayLen) % DelayLen];
			DelayLeft[DelayWrite] = L + EchoR * EchoFeedback;
			DelayRight[DelayWrite] = R + EchoL * EchoFeedback;
			DelayWrite = (DelayWrite + 1) % DelayLen;
			L += EchoL * EchoMix;
			R += EchoR * EchoMix;
		}

		// Soft clip keeps stacked effects from distorting harshly.
		L = MasterGain * L / (1.f + FMath::Abs(L));
		R = MasterGain * R / (1.f + FMath::Abs(R));

		float* Out = OutAudio + Frame * Channels;
		if (Channels >= 2)
		{
			Out[0] = L;
			Out[1] = R;
		}
		else
		{
			Out[0] = 0.5f * (L + R);
		}
	}
	return NumSamples;
}

void UTKSynth::PlayBuy(int32 Tier, int32 Streak)
{
	const int32 Step = FMath::Abs(Streak) % 15;
	const float Hz = NoteHz(12.f + Pentatonic[Step % 5] + 12.f * (Step / 5));
	FTKSynthVoice Pluck;
	Pluck.Wave = (Tier % 2 == 0) ? ETKWave::Triangle : ETKWave::Sine;
	Pluck.FreqStart = Pluck.FreqEnd = Hz;
	Pluck.Amp = 0.16f;
	Pluck.DecayTime = 0.12f + 0.05f * Tier;
	Pluck.Duration = 0.9f;
	Pluck.Pan = FMath::FRandRange(-0.4f, 0.4f);
	Queue(Pluck);

	FTKSynthVoice Sparkle = Pluck;
	Sparkle.Wave = ETKWave::Sine;
	Sparkle.FreqStart = Sparkle.FreqEnd = Hz * 2.f;
	Sparkle.Amp = 0.05f;
	Sparkle.DecayTime = 0.08f;
	Queue(Sparkle);
}

void UTKSynth::PlayHeart()
{
	FTKSynthVoice Bloop;
	Bloop.FreqStart = 520.f * FMath::FRandRange(0.92f, 1.08f); // pitch variation: repeats don't grate
	Bloop.FreqEnd = 240.f;
	Bloop.Amp = 0.22f;
	Bloop.DecayTime = 0.12f;
	Bloop.Duration = 0.4f;
	Queue(Bloop);

	FTKSynthVoice Splash;
	Splash.Wave = ETKWave::Noise;
	Splash.LowpassCoef = 0.05f;
	Splash.Amp = 0.25f;
	Splash.DecayTime = 0.05f;
	Splash.Duration = 0.2f;
	Queue(Splash);
}

void UTKSynth::PlaySwarm()
{
	for (int32 i = 0; i < 4; ++i)
	{
		FTKSynthVoice Note;
		Note.FreqStart = Note.FreqEnd = NoteHz(24.f + Pentatonic[(i * 2) % 5] + (i >= 3 ? 12.f : 0.f));
		Note.StartDelay = 0.07f * i;
		Note.Amp = 0.12f;
		Note.DecayTime = 0.25f;
		Note.Duration = 0.8f;
		Note.Pan = -0.6f + 0.4f * i;
		Queue(Note);
	}
}

void UTKSynth::PlayEruption()
{
	FTKSynthVoice Rumble;
	Rumble.Wave = ETKWave::Noise;
	Rumble.LowpassCoef = 0.02f;
	Rumble.Amp = 0.9f;
	Rumble.DecayTime = 1.0f;
	Rumble.Duration = 3.5f;
	Queue(Rumble);

	FTKSynthVoice Sub;
	Sub.FreqStart = 70.f;
	Sub.FreqEnd = 28.f;
	Sub.Amp = 0.7f;
	Sub.DecayTime = 1.2f;
	Sub.Duration = 3.5f;
	Queue(Sub);

	FTKSynthVoice Crack;
	Crack.Wave = ETKWave::Noise;
	Crack.LowpassCoef = 0.3f;
	Crack.Amp = 0.35f;
	Crack.DecayTime = 0.12f;
	Crack.Duration = 0.5f;
	Queue(Crack);
}

void UTKSynth::PlayWhalePing()
{
	FTKSynthVoice Ping;
	Ping.FreqStart = NoteHz(24.f);
	Ping.FreqEnd = NoteHz(23.f);
	Ping.Amp = 0.14f;
	Ping.DecayTime = 0.8f;
	Ping.Duration = 2.5f;
	Queue(Ping);

	FTKSynthVoice Body = Ping;
	Body.FreqStart = NoteHz(12.f);
	Body.FreqEnd = NoteHz(11.f);
	Body.Amp = 0.07f;
	Queue(Body);
}

void UTKSynth::PlayUpgrade()
{
	const float Semis[3] = { 12.f, 19.f, 24.f };
	for (int32 i = 0; i < 3; ++i)
	{
		FTKSynthVoice Note;
		Note.Wave = ETKWave::Triangle;
		Note.FreqStart = Note.FreqEnd = NoteHz(Semis[i]);
		Note.StartDelay = 0.06f * i;
		Note.Amp = 0.12f;
		Note.DecayTime = 0.3f;
		Note.Duration = 1.0f;
		Queue(Note);
	}
}

void UTKSynth::SetDroneLayers(int32 Layers)
{
	DroneLayers.store(FMath::Clamp(Layers, 0, DroneVoices), std::memory_order_relaxed);
}

void UTKSynth::UpdateMusic(float Dt, float& L, float& R)
{
	// Am7(9) -> Fmaj7 -> Cmaj9 -> Em7: semitones from A2, one chord every 12 s, voices glide ~2 s.
	static const float Chords[4][PadVoices] = { { 0.f, 7.f, 10.f, 14.f }, { -4.f, 3.f, 7.f, 12.f }, { 3.f, 10.f, 14.f, 17.f }, { -5.f, 2.f, 5.f, 10.f } };
	static const float Bells[] = { 24.f, 27.f, 29.f, 31.f, 34.f, 36.f, 39.f }; // A minor pentatonic, two octaves up
	MusicTime += Dt;
	const int32 Chord = static_cast<int32>(MusicTime / 12.0) % 4;
	const float Swell = 0.75f + 0.25f * FMath::Sin(static_cast<float>(MusicTime) * 0.21f);
	float PadL = 0.f;
	float PadR = 0.f;
	for (int32 v = 0; v < PadVoices; ++v)
	{
		const float Target = NoteHz(Chords[Chord][v]);
		PadHz[v] = PadHz[v] <= 0.f ? Target : PadHz[v] + (Target - PadHz[v]) * (Dt / 2.f);
		for (int32 d = 0; d < 2; ++d) // two detuned triangles per note: slow chorus, one per ear
		{
			float& Ph = PadPhase[v * 2 + d];
			Ph += PadHz[v] * (d == 0 ? 0.9977f : 1.0023f) * Dt;
			Ph -= FMath::FloorToFloat(Ph);
			const float Tri = 4.f * FMath::Abs(Ph - 0.5f) - 1.f;
			(d == 0 ? PadL : PadR) += Tri * 0.011f * Swell;
		}
	}
	PadFilterL += 0.02f * (PadL - PadFilterL); // dark, soft pad
	PadFilterR += 0.02f * (PadR - PadFilterR);
	L += PadFilterL;
	R += PadFilterR;

	BellIn -= Dt;
	if (BellIn <= 0.f)
	{
		BellIn = 2.5f + 4.5f * (0.5f + 0.5f * NextNoise());
		FTKSynthVoice Bell;
		Bell.Wave = ETKWave::Sine;
		Bell.FreqStart = Bell.FreqEnd = NoteHz(Bells[static_cast<int32>((0.5f + 0.5f * NextNoise()) * 6.99f)]);
		Bell.Amp = 0.025f;
		Bell.DecayTime = 1.4f;
		Bell.Duration = 4.f;
		Bell.Pan = 0.6f * NextNoise();
		StartVoice(Bell);
	}
}
