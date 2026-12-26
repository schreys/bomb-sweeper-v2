#pragma once

#include <cstdint>
#include <vector>

struct IXAudio2;
struct IXAudio2MasteringVoice;
struct IXAudio2SourceVoice;

enum class Sfx { Move, Push, Clock, Score, LevelStart, LevelEnd, Boom, GameOver, Victory, Count };

// Piezo-style square-wave beeps, synthesized at start-up and played through XAudio2 (Windows and Xbox).
class Audio
{
public:
	bool Init();
	void Shutdown();
	void Play(Sfx Sound);

	bool Muted = false;

private:
	static constexpr int VoiceCount = 12;
	IXAudio2* Engine = nullptr;
	IXAudio2MasteringVoice* Master = nullptr;
	IXAudio2SourceVoice* Voices[VoiceCount] = {};
	int NextVoice = 0;
	std::vector<int16_t> Samples[static_cast<int>(Sfx::Count)];
};
