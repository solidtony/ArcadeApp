#pragma once

#include <string>

#include "Games/Game.h"
#include "Games/Ghost.h"
#include "Games/PacmanLevel.h"
#include "Games/Pacman.h"
#include "Graphics/SpriteSheet.h"
#include "Input/InputAction.h"
#include "Games/GhostAI.h"
#include "Utils/HighScoreTable.h"

enum PacmanGameState
{
	LEVEL_STARTING = 0,
	PLAY_GAME,
	GHOST_EATEN,
	LEVEL_COMPLETE,
	LOST_LIFE,
	GAME_OVER
};

class PacmanGame: public Game
{
public:
	virtual ~PacmanGame() override;
	virtual void Init(GameController& controller) override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& screen) override;
	virtual const std::string& GetName() const override;
private:

	void LoadSounds();
	void UpdateBackgroundAudio();
	void CheckExtraLife();
	void ExitGameOver();
	void ResetGame();
	void UpdatePacmanMovement();
	void HandleGameControllerState(uint32_t dt, InputState state, PacmanMovement direction);
	void ResetLevel();
	void DrawLives(Screen& screen);
	void DrawBonusItems(Screen& screen);
	void SetupGhosts();

	PacmanMovement mPressedDirection;
	SpriteSheet mPacmanSpriteSheet;
	Pacman mPacman;
	PacmanLevel mLevel;
	int mNumLives;
	std::vector<Ghost> mGhosts;
	std::vector<GhostAI> mGhostsAIs;
	uint32_t mReleaseGhostTimer;
	uint32_t mGhostEatenTimer;
	uint32_t mLevelCompleteTimer;
	uint32_t mLastGhostEatenPoints;
	Vec2D mGhostEatenPosition;
	int mEatenGhostIndex;
	bool mExtraLifeAwarded;
	HighScoreTable mHighScoreTable;
	std::string mHighScoreFilePath;
	uint32_t mHighScore;
	PacmanGameState mGameState;
	AARectangle mStringRect;
};
