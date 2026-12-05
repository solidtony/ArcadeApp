#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Games/GamePlugin.h"

class Scene;

struct GamePluginInfo
{
	std::string name;
	std::string path;
	void* handle = nullptr;
	CreateGameSceneFunc createScene = nullptr;
};

class GamePluginManager
{
public:
	GamePluginManager() = default;
	~GamePluginManager();

	void LoadPlugins(const std::string& gamesDir);
	void Shutdown();

	const std::vector<GamePluginInfo>& GetPlugins() const { return mPlugins; }
	std::unique_ptr<Scene> CreateScene(size_t index) const;

private:
	GamePluginManager(const GamePluginManager&) = delete;
	GamePluginManager& operator=(const GamePluginManager&) = delete;

	std::vector<GamePluginInfo> mPlugins;
};
