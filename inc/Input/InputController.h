#pragma once

#include "InputAction.h"

class GameController;

class InputController
{
public:
	InputController();
	void Init(InputAction quitAction);
	void SetEscapeAction(InputAction escapeAction);
	void Update(uint32_t dt);
	void SetGameController(GameController* controller);

private:
	InputAction mQuit;
	InputAction mEscapeAction;
	GameController* mnoptrCurrentController;
};
