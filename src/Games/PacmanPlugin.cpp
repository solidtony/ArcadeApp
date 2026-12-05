#include "Games/GamePlugin.h"
#include "Scenes/PacmanStartScene.h"

GAME_PLUGIN_EXPORT const char* GetGameDisplayName()
{
	return "Pac-Man";
}

GAME_PLUGIN_EXPORT Scene* CreateGameScene()
{
	return new PacmanStartScene();
}
