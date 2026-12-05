#include "Audio/SoundManager.h"

#include <SDL2/SDL.h>
#include <algorithm>
#include <cstring>
#include <iostream>

namespace
{
	const size_t MAX_VOICES = 8;
}

SoundManager::SoundManager()
	: mAudioDevice(0)
	, mDeviceFreq(44100)
	, mDeviceFormat(AUDIO_S16LSB)
	, mDeviceChannels(1)
	, mDeviceSilence(0)
	, mAudioSubsystemInitialized(false)
{
	mVoices.resize(MAX_VOICES);
}

SoundManager::~SoundManager()
{
	Shutdown();
}

bool SoundManager::Init()
{
	if (mAudioDevice != 0)
	{
		return true;
	}

	if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0)
	{
		std::cout << "SDL audio init failed: " << SDL_GetError() << std::endl;
		return false;
	}
	mAudioSubsystemInitialized = true;

	SDL_AudioSpec desired{};
	desired.freq = 44100;
	desired.format = AUDIO_S16LSB;
	desired.channels = 1;
	desired.samples = 1024;
	desired.callback = &SoundManager::AudioCallback;
	desired.userdata = this;

	SDL_AudioSpec obtained{};
	mAudioDevice = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
	if (mAudioDevice == 0)
	{
		std::cout << "SDL_OpenAudioDevice failed: " << SDL_GetError() << std::endl;
		return false;
	}

	mDeviceFreq = obtained.freq;
	mDeviceFormat = obtained.format;
	mDeviceChannels = obtained.channels;
	mDeviceSilence = obtained.silence;

	SDL_PauseAudioDevice(mAudioDevice, 0);
	return true;
}

void SoundManager::Shutdown()
{
	if (mAudioDevice != 0)
	{
		SDL_LockAudioDevice(mAudioDevice);
		mLoopVoice = Voice{};
		for (auto& voice : mVoices)
		{
			voice = Voice{};
		}
		SDL_UnlockAudioDevice(mAudioDevice);

		SDL_CloseAudioDevice(mAudioDevice);
		mAudioDevice = 0;
	}

	mSounds.clear();

	if (mAudioSubsystemInitialized)
	{
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		mAudioSubsystemInitialized = false;
	}
}

bool SoundManager::LoadSound(const std::string& name, const std::string& filePath)
{
	if (mSounds.find(name) != mSounds.end())
	{
		return true;
	}

	SDL_AudioSpec wavSpec{};
	uint8_t* wavBuffer = nullptr;
	uint32_t wavLength = 0;

	if (SDL_LoadWAV(filePath.c_str(), &wavSpec, &wavBuffer, &wavLength) == nullptr)
	{
		std::cout << "Failed to load WAV '" << filePath << "': " << SDL_GetError() << std::endl;
		return false;
	}

	SoundData soundData;

	if (mAudioDevice != 0
		&& (wavSpec.freq != mDeviceFreq || wavSpec.format != mDeviceFormat || wavSpec.channels != mDeviceChannels))
	{
		SDL_AudioCVT cvt{};
		if (SDL_BuildAudioCVT(&cvt, wavSpec.format, wavSpec.channels, wavSpec.freq,
			mDeviceFormat, mDeviceChannels, mDeviceFreq) < 0)
		{
			std::cout << "Failed to build audio converter for '" << filePath << "': " << SDL_GetError() << std::endl;
			SDL_FreeWAV(wavBuffer);
			return false;
		}

		soundData.buffer.resize(static_cast<size_t>(wavLength) * static_cast<size_t>(cvt.len_mult));
		std::memcpy(soundData.buffer.data(), wavBuffer, wavLength);
		cvt.buf = soundData.buffer.data();
		cvt.len = static_cast<int>(wavLength);

		if (SDL_ConvertAudio(&cvt) < 0)
		{
			std::cout << "Failed to convert audio '" << filePath << "': " << SDL_GetError() << std::endl;
			SDL_FreeWAV(wavBuffer);
			return false;
		}

		soundData.buffer.resize(static_cast<size_t>(cvt.len_cvt));
	}
	else
	{
		soundData.buffer.assign(wavBuffer, wavBuffer + wavLength);
	}

	SDL_FreeWAV(wavBuffer);

	if (mAudioDevice != 0)
	{
		SDL_LockAudioDevice(mAudioDevice);
	}
	mSounds.emplace(name, std::move(soundData));
	if (mAudioDevice != 0)
	{
		SDL_UnlockAudioDevice(mAudioDevice);
	}

	return true;
}

void SoundManager::PlaySound(const std::string& name, int volume, bool replaceSame)
{
	if (mAudioDevice == 0)
	{
		return;
	}

	auto it = mSounds.find(name);
	if (it == mSounds.end() || it->second.buffer.empty())
	{
		return;
	}

	int clampedVol = std::max(0, std::min(volume, SDL_MIX_MAXVOLUME));

	SDL_LockAudioDevice(mAudioDevice);

	Voice* targetSlot = nullptr;
	if (replaceSame)
	{
		for (auto& voice : mVoices)
		{
			if (voice.active && voice.name == name)
			{
				targetSlot = &voice;
				break;
			}
		}
	}

	if (targetSlot == nullptr)
	{
		for (auto& voice : mVoices)
		{
			if (!voice.active)
			{
				targetSlot = &voice;
				break;
			}
		}
	}

	if (targetSlot == nullptr && !mVoices.empty())
	{
		targetSlot = &mVoices[0];
	}

	if (targetSlot != nullptr)
	{
		targetSlot->name = name;
		targetSlot->data = &it->second.buffer;
		targetSlot->position = 0;
		targetSlot->volume = clampedVol;
		targetSlot->active = true;
	}

	SDL_UnlockAudioDevice(mAudioDevice);
}

void SoundManager::StopSound(const std::string& name)
{
	if (mAudioDevice == 0)
	{
		return;
	}

	SDL_LockAudioDevice(mAudioDevice);
	for (auto& voice : mVoices)
	{
		if (voice.active && voice.name == name)
		{
			voice.active = false;
			voice.data = nullptr;
			voice.position = 0;
		}
	}
	SDL_UnlockAudioDevice(mAudioDevice);
}

void SoundManager::PlayLoop(const std::string& name, int volume)
{
	if (mAudioDevice == 0)
	{
		return;
	}

	auto it = mSounds.find(name);
	if (it == mSounds.end() || it->second.buffer.empty())
	{
		return;
	}

	int clampedVol = std::max(0, std::min(volume, SDL_MIX_MAXVOLUME));

	SDL_LockAudioDevice(mAudioDevice);
	if (mLoopVoice.active && mLoopVoice.name == name)
	{
		mLoopVoice.volume = clampedVol;
		SDL_UnlockAudioDevice(mAudioDevice);
		return;
	}

	mLoopVoice.name = name;
	mLoopVoice.data = &it->second.buffer;
	mLoopVoice.position = 0;
	mLoopVoice.volume = clampedVol;
	mLoopVoice.active = true;
	SDL_UnlockAudioDevice(mAudioDevice);
}

void SoundManager::StopLoop()
{
	if (mAudioDevice == 0)
	{
		return;
	}

	SDL_LockAudioDevice(mAudioDevice);
	mLoopVoice.active = false;
	mLoopVoice.name.clear();
	mLoopVoice.data = nullptr;
	mLoopVoice.position = 0;
	SDL_UnlockAudioDevice(mAudioDevice);
}

void SoundManager::StopAll()
{
	if (mAudioDevice == 0)
	{
		return;
	}

	SDL_LockAudioDevice(mAudioDevice);
	mLoopVoice.active = false;
	mLoopVoice.name.clear();
	mLoopVoice.data = nullptr;
	mLoopVoice.position = 0;
	for (auto& voice : mVoices)
	{
		voice.active = false;
		voice.name.clear();
		voice.data = nullptr;
		voice.position = 0;
	}
	SDL_UnlockAudioDevice(mAudioDevice);
}

void SoundManager::SetPaused(bool paused)
{
	if (mAudioDevice != 0)
	{
		SDL_PauseAudioDevice(mAudioDevice, paused ? 1 : 0);
	}
}

void SoundManager::AudioCallback(void* userdata, uint8_t* stream, int len)
{
	SoundManager* manager = static_cast<SoundManager*>(userdata);
	if (manager != nullptr)
	{
		manager->MixAudio(stream, len);
	}
}

void SoundManager::MixAudio(uint8_t* stream, int len)
{
	std::memset(stream, mDeviceSilence, static_cast<size_t>(len));

	if (mLoopVoice.active && mLoopVoice.data != nullptr && !mLoopVoice.data->empty())
	{
		const std::vector<uint8_t>& buf = *mLoopVoice.data;
		int remaining = len;
		int offset = 0;
		while (remaining > 0)
		{
			size_t avail = buf.size() - mLoopVoice.position;
			uint32_t toMix = static_cast<uint32_t>(std::min(static_cast<size_t>(remaining), avail));
			SDL_MixAudioFormat(stream + offset, buf.data() + mLoopVoice.position, mDeviceFormat, toMix, mLoopVoice.volume);
			mLoopVoice.position += toMix;
			if (mLoopVoice.position >= buf.size())
			{
				mLoopVoice.position = 0;
			}
			offset += static_cast<int>(toMix);
			remaining -= static_cast<int>(toMix);
		}
	}

	for (auto& voice : mVoices)
	{
		if (!voice.active || voice.data == nullptr)
		{
			continue;
		}

		const std::vector<uint8_t>& buf = *voice.data;
		if (voice.position >= buf.size())
		{
			voice.active = false;
			continue;
		}

		size_t avail = buf.size() - voice.position;
		uint32_t toMix = static_cast<uint32_t>(std::min(static_cast<size_t>(len), avail));
		SDL_MixAudioFormat(stream, buf.data() + voice.position, mDeviceFormat, toMix, voice.volume);
		voice.position += toMix;

		if (voice.position >= buf.size())
		{
			voice.active = false;
		}
	}
}
