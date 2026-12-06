#include "Games/GamePlugin.h"
#include "Scenes/PacLoversStartScene.h"

GAME_PLUGIN_EXPORT const char* GetGameDisplayName()
{
	return "Pac-Lovers";
}

GAME_PLUGIN_EXPORT Scene* CreateGameScene()
{
	return new PacLoversStartScene();
}
