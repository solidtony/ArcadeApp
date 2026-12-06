#pragma once

#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>

class SoundManager
{
public:
	static constexpr int MAX_VOLUME = 128;

	SoundManager();
	~SoundManager();

	bool Init();
	void Shutdown();

	bool LoadSound(const std::string& name, const std::string& filePath);
	void PlaySound(const std::string& name, int volume = MAX_VOLUME, bool replaceSame = true);
	void StopSound(const std::string& name);

	void PlayLoop(const std::string& name, int volume = (MAX_VOLUME * 55) / 100);
	void StopLoop();

	void StopAll();
	void SetPaused(bool paused);
	bool IsInitialized() const { return mAudioDevice != 0; }

private:
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator=(const SoundManager&) = delete;

	struct SoundData
	{
		std::vector<uint8_t> buffer;
	};

	struct Voice
	{
		std::string name;
		const std::vector<uint8_t>* data = nullptr;
		size_t position = 0;
		int volume = MAX_VOLUME;
		bool active = false;
	};

	static void AudioCallback(void* userdata, uint8_t* stream, int len);
	void MixAudio(uint8_t* stream, int len);

	uint32_t mAudioDevice;
	int mDeviceFreq;
	uint16_t mDeviceFormat;
	uint8_t mDeviceChannels;
	uint8_t mDeviceSilence;
	bool mAudioSubsystemInitialized;

	std::unordered_map<std::string, SoundData> mSounds;
	std::vector<Voice> mVoices;
	Voice mLoopVoice;
};
