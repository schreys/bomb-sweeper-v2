#include "Audio.h"

#include <Windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>

namespace
{
	constexpr int SampleRate = 44100;
	constexpr float Volume = 0.07f;
	constexpr float Ramp = 0.003f; // seconds of fade at each edge, against clicks

	// A tone from Start to End seconds at Hz.
	struct Tone
	{
		float Start, End, Hz;
	};

	// The short effects follow game/sound.js. The game over and victory jingles are new tunes in the same style.
	const std::vector<Tone> Sounds[] = {
		/* Move */ {{0, 0.055f, 900}},
		/* Push */ {{0, 0.035f, 600}, {0.035f, 0.07f, 450}},
		/* Clock */ {{0, 0.06f, 1700}},
		/* Score */ {{0, 0.025f, 2100}},
		/* LevelStart */ {{0, 0.055f, 800}, {0.12f, 0.181f, 900}, {0.246f, 0.306f, 1100}, {0.371f, 0.431f, 1300}, {0.496f, 0.556f, 1600}, {0.622f, 0.682f, 1900}},
		/* LevelEnd */ {{0, 0.055f, 2000}, {0.12f, 0.181f, 1700}, {0.246f, 0.306f, 1400}, {0.371f, 0.431f, 1200}, {0.496f, 0.556f, 1000}, {0.622f, 0.682f, 800}},
		/* Boom */ {{0, 0.12f, 600}, {0.246f, 0.371f, 600}, {0.496f, 0.622f, 500}, {0.747f, 0.867f, 600}, {0.997f, 1.118f, 600}, {1.248f, 1.368f, 600}},
		/* GameOver: falling phrase that ends low */
		{{0, 0.1f, 1568}, {0.13f, 0.23f, 1397}, {0.26f, 0.36f, 1175}, {0.39f, 0.49f, 1047}, {0.6f, 0.9f, 880}, {1.f, 1.12f, 932}, {1.2f, 1.7f, 698}},
		/* Victory: rising fanfare */
		{{0, 0.08f, 1047}, {0.1f, 0.18f, 1319}, {0.2f, 0.28f, 1568}, {0.3f, 0.6f, 2093}, {0.7f, 0.78f, 1568}, {0.8f, 1.3f, 2093}},
	};

	std::vector<int16_t> Synthesize(const std::vector<Tone>& Tones)
	{
		float Length = 0;
		for (const Tone& T : Tones) Length = std::max(Length, T.End);
		std::vector<float> Mix(static_cast<size_t>((Length + 0.02f) * SampleRate), 0.f);
		for (const Tone& T : Tones)
		{
			const size_t First = static_cast<size_t>(T.Start * SampleRate);
			const size_t Last = std::min(static_cast<size_t>(T.End * SampleRate), Mix.size());
			for (size_t I = First; I < Last; ++I)
			{
				const float Time = static_cast<float>(I) / SampleRate;
				const float Phase = std::fmod((Time - T.Start) * T.Hz, 1.f);
				const float Edge = std::min({1.f, (Time - T.Start) / Ramp, (T.End - Time) / Ramp});
				Mix[I] += (Phase < 0.5f ? 1.f : -1.f) * Volume * std::max(Edge, 0.f);
			}
		}
		std::vector<int16_t> Result(Mix.size());
		for (size_t I = 0; I < Mix.size(); ++I)
		{
			Result[I] = static_cast<int16_t>(std::clamp(Mix[I], -1.f, 1.f) * 32767);
		}
		return Result;
	}
}

bool Audio::Init()
{
	if (FAILED(XAudio2Create(&Engine, 0, XAUDIO2_DEFAULT_PROCESSOR))) return false;
	if (FAILED(Engine->CreateMasteringVoice(&Master)))
	{
		Shutdown();
		return false;
	}
	WAVEFORMATEX Format = {};
	Format.wFormatTag = WAVE_FORMAT_PCM;
	Format.nChannels = 1;
	Format.nSamplesPerSec = SampleRate;
	Format.wBitsPerSample = 16;
	Format.nBlockAlign = 2;
	Format.nAvgBytesPerSec = SampleRate * 2;
	for (IXAudio2SourceVoice*& Voice : Voices)
	{
		if (FAILED(Engine->CreateSourceVoice(&Voice, &Format)))
		{
			Shutdown();
			return false;
		}
	}
	for (int I = 0; I < static_cast<int>(Sfx::Count); ++I)
	{
		Samples[I] = Synthesize(Sounds[I]);
	}
	return true;
}

void Audio::Shutdown()
{
	for (IXAudio2SourceVoice*& Voice : Voices)
	{
		if (Voice) Voice->DestroyVoice();
		Voice = nullptr;
	}
	if (Master) Master->DestroyVoice();
	Master = nullptr;
	if (Engine) Engine->Release();
	Engine = nullptr;
}

void Audio::Play(Sfx Sound)
{
	if (!Engine || Muted) return;
	// Prefer an idle voice; otherwise take over the oldest one.
	IXAudio2SourceVoice* Voice = nullptr;
	for (IXAudio2SourceVoice* Candidate : Voices)
	{
		XAUDIO2_VOICE_STATE State;
		Candidate->GetState(&State, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (State.BuffersQueued == 0)
		{
			Voice = Candidate;
			break;
		}
	}
	if (!Voice)
	{
		Voice = Voices[NextVoice];
		NextVoice = (NextVoice + 1) % VoiceCount;
		Voice->Stop();
		Voice->FlushSourceBuffers();
	}
	const std::vector<int16_t>& Data = Samples[static_cast<int>(Sound)];
	XAUDIO2_BUFFER Buffer = {};
	Buffer.AudioBytes = static_cast<UINT32>(Data.size() * sizeof(int16_t));
	Buffer.pAudioData = reinterpret_cast<const BYTE*>(Data.data());
	Buffer.Flags = XAUDIO2_END_OF_STREAM;
	Voice->SubmitSourceBuffer(&Buffer);
	Voice->Start();
}
