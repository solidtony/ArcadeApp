#include <memory>

#include "Games/BreakOut.h"
#include "Games/GamePlugin.h"
#include "Scenes/GameScene.h"

GAME_PLUGIN_EXPORT const char* GetGameDisplayName()
{
	return "Break Out!";
}

GAME_PLUGIN_EXPORT Scene* CreateGameScene()
{
	return new GameScene(std::make_unique<BreakOut>());
}
