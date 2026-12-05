#include "Scenes/ArcadeScene.h"

#include <string>
#include <vector>

#include "App/App.h"
#include "Graphics/Color.h"
#include "Graphics/Screen.h"

std::vector<std::string> ArcadeScene::GetGameOptionNames()
{
	std::vector<std::string> names;
	const auto& plugins = App::Singleton().GetPluginManager().GetPlugins();
	for (const auto& plugin : plugins)
	{
		names.push_back(plugin.name);
	}

	if (names.empty())
	{
		names.push_back("No Games Found");
	}

	return names;
}

ArcadeScene::ArcadeScene() : ButtonOptionsScene(GetGameOptionNames(), Color::Cyan())
{

}

void ArcadeScene::Init()
{
	std::vector<Button::ButtonAction> actions;
	const auto& plugins = App::Singleton().GetPluginManager().GetPlugins();

	if (plugins.empty())
	{
		actions.push_back([]() {});
	}
	else
	{
		for (size_t i = 0; i < plugins.size(); ++i)
		{
			actions.push_back([i]()
			{
				if (auto scene = App::Singleton().GetPluginManager().CreateScene(i))
				{
					App::Singleton().PushScene(std::move(scene));
				}
			});
		}
	}

	SetButtonActions(actions);

	ButtonOptionsScene::Init();
}

void ArcadeScene::Update(uint32_t dt)
{
}

void ArcadeScene::Draw(Screen& theScreen)
{
	ButtonOptionsScene::Draw(theScreen);
}

const std::string& ArcadeScene::GetSceneName() const
{
	static std::string sceneName = "Arcade Scene";
	return sceneName;
}