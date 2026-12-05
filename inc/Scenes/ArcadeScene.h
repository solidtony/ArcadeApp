#pragma once

#include <memory>
#include <string>
#include <vector>

#include "Scenes/ButtonOptionsScene.h"
#include "Scene.h"

class Screen;

class ArcadeScene : public ButtonOptionsScene
{
public:
	ArcadeScene();
	virtual void Init() override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& theScreen) override;
	virtual const std::string& GetSceneName() const override;

private:
	static std::vector<std::string> GetGameOptionNames();
};