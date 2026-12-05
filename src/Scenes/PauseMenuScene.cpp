#include "Scenes/PauseMenuScene.h"

#include <vector>

#include "App/App.h"
#include "Graphics/BitmapFont.h"
#include "Graphics/Color.h"
#include "Graphics/Screen.h"
#include "Input/GameController.h"
#include "Utils/Vec2D.h"

PauseMenuScene::PauseMenuScene(PauseMenuMode mode)
	: ButtonOptionsScene(
		mode == PauseMenuMode::GAME_SELECT
			? std::vector<std::string>{ "Resume", "Close" }
			: std::vector<std::string>{ "Resume", "Quit Game" },
		Color::Yellow())
	, mMode(mode)
{
}

void PauseMenuScene::Init()
{
	ButtonAction backAction;
	backAction.key = GameController::CancelKey();
	backAction.action = [](uint32_t dt, InputState state)
	{
		if (GameController::IsPressed(state))
		{
			App::Singleton().ResumeFromPauseMenu();
		}
	};
	mGameController.AddInputActionForKey(backAction);

	std::vector<Button::ButtonAction> actions;
	actions.push_back([]()
	{
		App::Singleton().ResumeFromPauseMenu();
	});

	if (mMode == PauseMenuMode::GAME_SELECT)
	{
		actions.push_back([]()
		{
			App::Singleton().Quit();
		});
	}
	else
	{
		actions.push_back([]()
		{
			App::Singleton().QuitCurrentGame();
		});
	}

	SetButtonActions(actions);
	ButtonOptionsScene::Init();
}

void PauseMenuScene::Update(uint32_t dt)
{
}

void PauseMenuScene::Draw(Screen& theScreen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const std::string title = (mMode == PauseMenuMode::GAME_SELECT) ? "EXIT?" : "PAUSED";
	Size titleSize = font.GetSizeOf(title);
	float titleX = (static_cast<float>(App::Singleton().Width()) - static_cast<float>(titleSize.width)) / 2.0f;
	theScreen.Draw(font, title, Vec2D(titleX, 64.0f), Color::Cyan());

	ButtonOptionsScene::Draw(theScreen);
}

const std::string& PauseMenuScene::GetSceneName() const
{
	static std::string pausedName = "Paused";
	static std::string exitName = "Exit";
	return (mMode == PauseMenuMode::GAME_SELECT) ? exitName : pausedName;
}
