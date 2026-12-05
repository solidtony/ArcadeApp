#pragma once

#include <string>

#include "Scenes/ButtonOptionsScene.h"

enum class PauseMenuMode
{
	IN_GAME = 0,
	GAME_SELECT
};

class PauseMenuScene : public ButtonOptionsScene
{
public:
	explicit PauseMenuScene(PauseMenuMode mode);

	virtual void Init() override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& theScreen) override;
	virtual const std::string& GetSceneName() const override;

private:
	PauseMenuMode mMode;
};
