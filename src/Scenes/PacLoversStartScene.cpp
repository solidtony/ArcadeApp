#include "Scenes/PacLoversStartScene.h"

#include <memory>
#include <vector>

#include "App/App.h"
#include "Games/PacLoversGame.h"
#include "Scenes/GameScene.h"
#include "Scenes/HighScoreScene.h"
#include "Scenes/PacLoversNetworkConfigScene.h"

PacLoversStartScene::PacLoversStartScene()
	: ButtonOptionsScene({ "Play Game", "Network Config", "High Scores" }, Color::Pink())
{
}

void PacLoversStartScene::Init()
{
	ButtonAction backAction;
	backAction.key = GameController::CancelKey();
	backAction.action = [](uint32_t dt, InputState state)
	{
		if (GameController::IsPressed(state))
		{
			App::Singleton().PopScene();
		}
	};

	mGameController.AddInputActionForKey(backAction);

	std::vector<Button::ButtonAction> actions;

	actions.push_back([]()
	{
		auto pacLoversGame = std::make_unique<PacLoversGame>();
		App::Singleton().PushScene(std::make_unique<GameScene>(std::move(pacLoversGame)));
	});

	actions.push_back([]()
	{
		App::Singleton().PushScene(std::make_unique<PacLoversNetworkConfigScene>());
	});

	actions.push_back([]()
	{
		App::Singleton().PushScene(std::make_unique<HighScoreScene>("PAC-LOVERS", App::Singleton().GetBasePath() + "highscores/paclovers.txt"));
	});

	SetButtonActions(actions);
	ButtonOptionsScene::Init();
}

void PacLoversStartScene::Update(uint32_t dt)
{
}

void PacLoversStartScene::Draw(Screen& theScreen)
{
	ButtonOptionsScene::Draw(theScreen);
}

const std::string& PacLoversStartScene::GetSceneName() const
{
	static std::string name = "Pac-Lovers Start";
	return name;
}
