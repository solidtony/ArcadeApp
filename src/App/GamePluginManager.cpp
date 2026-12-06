#include "App/GamePluginManager.h"

#include <SDL_loadso.h>
#include <SDL_error.h>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>

#include "Scenes/Scene.h"

namespace fs = std::filesystem;

namespace
{
	bool IsSharedLibraryExtension(const fs::path& path)
	{
		std::string ext = path.extension().string();
		std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c)
		{
			return static_cast<char>(std::tolower(c));
		});
#if defined(_WIN32)
		return ext == ".dll";
#elif defined(__APPLE__)
		return ext == ".dylib" || ext == ".so";
#else
		return ext == ".so";
#endif
	}
}

GamePluginManager::~GamePluginManager()
{
	Shutdown();
}

void GamePluginManager::LoadPlugins(const std::string& gamesDir)
{
	Shutdown();

	std::error_code ec;
	fs::path dirPath(gamesDir);
	if (!fs::exists(dirPath, ec) || !fs::is_directory(dirPath, ec))
	{
		std::cout << "Games plugin directory not found: " << gamesDir << std::endl;
		return;
	}

	for (const auto& entry : fs::directory_iterator(dirPath, ec))
	{
		if (ec)
		{
			break;
		}

		if (!entry.is_regular_file(ec) || !IsSharedLibraryExtension(entry.path()))
		{
			continue;
		}

		std::string pluginPath = entry.path().string();
		void* handle = SDL_LoadObject(pluginPath.c_str());
		if (handle == nullptr)
		{
			std::cout << "Failed to load game plugin '" << pluginPath << "': " << SDL_GetError() << std::endl;
			continue;
		}

		auto getNameFn = reinterpret_cast<GetGameDisplayNameFunc>(SDL_LoadFunction(handle, "GetGameDisplayName"));
		auto createSceneFn = reinterpret_cast<CreateGameSceneFunc>(SDL_LoadFunction(handle, "CreateGameScene"));

		if (getNameFn == nullptr || createSceneFn == nullptr)
		{
			std::cout << "Skipping '" << pluginPath << "': missing required game plugin exports." << std::endl;
			SDL_UnloadObject(handle);
			continue;
		}

		const char* displayName = getNameFn();
		if (displayName == nullptr || displayName[0] == '\0')
		{
			std::cout << "Skipping '" << pluginPath << "': empty game display name." << std::endl;
			SDL_UnloadObject(handle);
			continue;
		}

		GamePluginInfo info;
		info.name = displayName;
		info.path = pluginPath;
		info.handle = handle;
		info.createScene = createSceneFn;
		mPlugins.push_back(std::move(info));
	}

	std::sort(mPlugins.begin(), mPlugins.end(), [](const GamePluginInfo& a, const GamePluginInfo& b)
	{
		return a.name < b.name;
	});
}

void GamePluginManager::Shutdown()
{
	for (auto& plugin : mPlugins)
	{
		if (plugin.handle != nullptr)
		{
			SDL_UnloadObject(plugin.handle);
			plugin.handle = nullptr;
		}
	}
	mPlugins.clear();
}

std::unique_ptr<Scene> GamePluginManager::CreateScene(size_t index) const
{
	if (index >= mPlugins.size() || mPlugins[index].createScene == nullptr)
	{
		return nullptr;
	}

	return std::unique_ptr<Scene>(mPlugins[index].createScene());
}
