#pragma once

class Scene;

#if defined(_WIN32)
	#define GAME_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
	#define GAME_PLUGIN_EXPORT extern "C" __attribute__((visibility("default")))
#endif

// Required C entry points exported by each game plugin:
//   GAME_PLUGIN_EXPORT const char* GetGameDisplayName();
//   GAME_PLUGIN_EXPORT Scene* CreateGameScene();
using GetGameDisplayNameFunc = const char* (*)();
using CreateGameSceneFunc = Scene* (*)();
