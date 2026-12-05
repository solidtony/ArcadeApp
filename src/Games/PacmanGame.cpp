#include "Games/PacmanGame.h"

#include <algorithm>
#include <string>

#include "Games/PacmanGameUtils.h"

#include "App/App.h"
#include "Input/GameController.h"

namespace
{
	const std::string SCORE_STR = "Score  ";
	const std::string PACMAN_LIFE_SPRITE_NAME = "pac_man_left_idle";
	const size_t MAX_NUM_LIVES = 3;
	const uint32_t RELEASE_GHOST_TIME = 5000;
	const uint32_t GHOST_EATEN_PAUSE_TIME = 1000;
	const uint32_t LEVEL_COMPLETE_FREEZE_TIME = 1500;
	const uint32_t LEVEL_COMPLETE_BLINK_INTERVAL = 200;
	const uint32_t LEVEL_COMPLETE_NUM_BLINKS = 4;
	const uint32_t LEVEL_COMPLETE_BLINK_END_TIME = LEVEL_COMPLETE_FREEZE_TIME + LEVEL_COMPLETE_BLINK_INTERVAL * LEVEL_COMPLETE_NUM_BLINKS * 2;
	const uint32_t LEVEL_COMPLETE_BLACK_TIME = 500;
	const uint32_t LEVEL_COMPLETE_TOTAL_TIME = LEVEL_COMPLETE_BLINK_END_TIME + LEVEL_COMPLETE_BLACK_TIME;
	const int CORNER_CUT_WINDOW = 4;
	const std::string READY_STR = "Ready!";
	const std::string GAME_OVER_STR = "Game Over";
}

void PacmanGame::Init(GameController& controller)
{
	mReleaseGhostTimer = 0;
	mGhostEatenTimer = 0;
	mLevelCompleteTimer = 0;
	mLastGhostEatenPoints = 0;
	mGhostEatenPosition = Vec2D::Zero();
	mEatenGhostIndex = -1;
	mPacmanSpriteSheet.Load("PacmanSprites");
	mPacman.Init(mPacmanSpriteSheet, App::Singleton().GetBasePath() + "res/Pacman_animations.txt", Vec2D::Zero(), PACMAN_MOVEMENT_SPEED, false);

	mLevel.Init(App::Singleton().GetBasePath() + "res/Pacman_level.txt", &mPacmanSpriteSheet);

	mStringRect = AARectangle(Vec2D(0, mLevel.GetInGameTextYPos()), App::Singleton().Width(), mPacman.GetBoundingBox().GetHeight());

	SetupGhosts();
	ResetGame();

	ButtonAction leftAction;
	leftAction.key = GameController::LeftKey();
	leftAction.action = [this](uint32_t dt, InputState state)
		{
			HandleGameControllerState(dt, state, PacmanMovement::LEFT);
		};
	controller.AddInputActionForKey(leftAction);

	ButtonAction rightAction;
	rightAction.key = GameController::RightKey();
	rightAction.action = [this](uint32_t dt, InputState state)
	{
		HandleGameControllerState(dt, state, PacmanMovement::RIGHT);
	};
	controller.AddInputActionForKey(rightAction);

	ButtonAction upAction;
	upAction.key = GameController::UpKey();
	upAction.action = [this](uint32_t dt, InputState state)
	{
		HandleGameControllerState(dt, state, PacmanMovement::UP);
	};
	controller.AddInputActionForKey(upAction);

	ButtonAction downAction;
	downAction.key = GameController::DownKey();
	downAction.action = [this](uint32_t dt, InputState state)
	{
		HandleGameControllerState(dt, state, PacmanMovement::DOWN);
	};
	controller.AddInputActionForKey(downAction);

	ButtonAction backAction;
	backAction.key = GameController::CancelKey();
	backAction.action = [this](uint32_t dt, InputState state)
	{
		if (mGameState == PacmanGameState::GAME_OVER && GameController::IsPressed(state))
		{
			App::Singleton().PopScene();
		}
	};

	controller.AddInputActionForKey(backAction);
}

void PacmanGame::Update(uint32_t dt)
{
	if (mGameState == PacmanGameState::LEVEL_STARTING)
	{
		// Wait on the Ready! screen until the player presses a directional key
	}
	else if (mGameState == PacmanGameState::PLAY_GAME)
	{
		UpdatePacmanMovement();
		mPacman.Update(dt);

		mReleaseGhostTimer += dt;

		for (size_t i = 0; i < GhostName::NUM_GHOSTS; ++i)
		{
			Ghost& ghost = mGhosts[i];
			GhostAI& ghostAI = mGhostsAIs[i];

			if (mReleaseGhostTimer >= RELEASE_GHOST_TIME && ghostAI.IsInPen() && !ghost.IsReleased())
			{
				mReleaseGhostTimer = 0;
				ghost.ReleaseFromPen();
			}

			auto direction = ghostAI.Update(dt, mPacman, mLevel, mGhosts);
			if ((ghost.IsReleased() && ghost.CanChangeDirection())
				|| (ghost.IsReleased() && (ghostAI.WantsToLeavePen() || (ghostAI.IsEnteringPen() && ghost.GetMovementDirection() == PacmanMovement::NONE)) && direction != PacmanMovement::NONE))
			{
				if (direction != ghost.GetMovementDirection())
				{
					ghost.SetMovementDirection(direction);
					ghost.LockCanChangeDirection();
				}
			}

			ghost.Update(dt);

            if (ghost.IsVulnerable() && mPacman.GetEatingBoundingBox().Intersects(ghost.GetEatingBoundingBox()))
            {
                ghost.EatenByPacman();
                mLastGhostEatenPoints = mPacman.AteGhost(ghost.GetPoints());
                mGhostEatenPosition = ghost.Position();
                mEatenGhostIndex = static_cast<int>(i);
                mGhostEatenTimer = 0;
                mGameState = PacmanGameState::GHOST_EATEN;
                return;
            }
            else if (ghost.IsAlive() && ghost.GetEatingBoundingBox().Intersects(mPacman.GetEatingBoundingBox()))
            {
                mNumLives--;
                mGameState = PacmanGameState::LOST_LIFE;
                mPacman.EatenByGhost();
                mPressedDirection = PacmanMovement::NONE;
                mPacman.SetMovementDirection(PacmanMovement::NONE);
                return;
            }
		}

		mLevel.Update(dt, mPacman, mGhosts, mGhostsAIs);

		if (mLevel.IsLevelOver())
		{
			mGameState = PacmanGameState::LEVEL_COMPLETE;
			mLevelCompleteTimer = 0;
			mLevel.ClearActiveBonusItem();
			mPacman.Stop();
			mPressedDirection = PacmanMovement::NONE;
			return;
		}
	}
	else if (mGameState == PacmanGameState::LEVEL_COMPLETE)
	{
		mLevelCompleteTimer += dt;

		if (mLevelCompleteTimer >= LEVEL_COMPLETE_TOTAL_TIME)
		{
			mLevelCompleteTimer = 0;
			mLevel.IncreaseLevel();
			ResetLevel();
		}
	}
	else if (mGameState == PacmanGameState::GHOST_EATEN)
	{
		mGhostEatenTimer += dt;

		if (mGhostEatenTimer >= GHOST_EATEN_PAUSE_TIME)
		{
			mGhostEatenTimer = 0;
			mEatenGhostIndex = -1;
			mGameState = PacmanGameState::PLAY_GAME;
		}
	}
	else if (mGameState == PacmanGameState::LOST_LIFE)
	{
		mPacman.Update(dt);

		if (mPacman.IsFinishedAnimation())
		{
			if (mNumLives >= 0)
			{
				ResetLevel();
			}
			else
			{
				mGameState = PacmanGameState::GAME_OVER;
			}
		}
	}
}

void PacmanGame::Draw(Screen& screen)
{
	if (mGameState == PacmanGameState::LEVEL_COMPLETE && mLevelCompleteTimer >= LEVEL_COMPLETE_BLINK_END_TIME)
	{
		// Brief black screen before the next level appears
		return;
	}

	bool flashMazeWhite = false;
	bool showGhosts = true;
	if (mGameState == PacmanGameState::LEVEL_COMPLETE && mLevelCompleteTimer >= LEVEL_COMPLETE_FREEZE_TIME)
	{
		showGhosts = false;
		uint32_t blinkElapsed = mLevelCompleteTimer - LEVEL_COMPLETE_FREEZE_TIME;
		flashMazeWhite = ((blinkElapsed / LEVEL_COMPLETE_BLINK_INTERVAL) % 2) == 0;
	}

	mLevel.Draw(screen, flashMazeWhite);

	if (mGameState != PacmanGameState::GHOST_EATEN)
	{
		mPacman.Draw(screen);
	}

	if (showGhosts)
	{
		for (size_t i = 0; i < mGhosts.size(); ++i)
		{
			if (mGameState == PacmanGameState::GHOST_EATEN && static_cast<int>(i) == mEatenGhostIndex)
			{
				continue;
			}
			mGhosts[i].Draw(screen);
		}
	}

    /*
	for (auto& ghostAI : mGhostsAIs)
	{
		ghostAI.Draw(screen);
	}
    */

	const auto& font = App::Singleton().GetFont();
	Vec2D textDrawPosition;

	if (mGameState == PacmanGameState::GHOST_EATEN)
	{
		std::string pointsStr = std::to_string(mLastGhostEatenPoints);
		Size pointsSize = font.GetSizeOf(pointsStr);
		Vec2D ghostCenter = mGhostEatenPosition + Vec2D(mPacman.GetBoundingBox().GetWidth() / 2.0f, mPacman.GetBoundingBox().GetHeight() / 2.0f);
		textDrawPosition = Vec2D(
			ghostCenter.GetX() - static_cast<float>(pointsSize.width) / 2.0f,
			ghostCenter.GetY() - static_cast<float>(pointsSize.height) / 2.0f
		);

		float maxX = static_cast<float>(App::Singleton().Width() - pointsSize.width);
		float maxY = static_cast<float>(App::Singleton().Height() - pointsSize.height);
		if (textDrawPosition.GetX() < 0.0f)
		{
			textDrawPosition.SetX(0.0f);
		}
		else if (textDrawPosition.GetX() > maxX)
		{
			textDrawPosition.SetX(maxX);
		}

		if (textDrawPosition.GetY() < 0.0f)
		{
			textDrawPosition.SetY(0.0f);
		}
		else if (textDrawPosition.GetY() > maxY)
		{
			textDrawPosition.SetY(maxY);
		}

		screen.Draw(font, pointsStr, textDrawPosition, Color::Cyan());
	}

	// Draw Score
	{
		Vec2D levelOffset = mLevel.GetLayoutOffset();

		AARectangle highScoreRect = AARectangle(Vec2D(0, 4), App::Singleton().Width(), levelOffset.GetY());

		std::string scoreStr = std::to_string(mPacman.Score());

		textDrawPosition = font.GetDrawPosition(SCORE_STR + scoreStr, highScoreRect, BFXA_CENTER, BFYA_CENTER);

		screen.Draw(font, SCORE_STR + scoreStr, textDrawPosition);
	}

	if (mGameState == PacmanGameState::LEVEL_STARTING)
	{
		textDrawPosition = font.GetDrawPosition(READY_STR, mStringRect, BFXA_CENTER, BFYA_CENTER);

		screen.Draw(font, READY_STR, textDrawPosition, Color::Yellow());
	}
	else if (mGameState == PacmanGameState::GAME_OVER)
	{
		textDrawPosition = font.GetDrawPosition(GAME_OVER_STR, mStringRect, BFXA_CENTER, BFYA_CENTER);
		screen.Draw(font, GAME_OVER_STR, textDrawPosition, Color::Yellow());
	}


	DrawLives(screen);
	DrawBonusItems(screen);
}

void PacmanGame::DrawLives(Screen& screen)
{
	const uint32_t X_PAD = 1;

	auto sprite = mPacmanSpriteSheet.GetSprite(PACMAN_LIFE_SPRITE_NAME);

	uint32_t xPos = X_PAD;

	for (int i = 0; i < mNumLives; ++i)
	{
		screen.Draw(mPacmanSpriteSheet, PACMAN_LIFE_SPRITE_NAME, Vec2D(xPos, App::Singleton().Height() - sprite.height));
		xPos += X_PAD + sprite.width;
	}
}

void PacmanGame::DrawBonusItems(Screen& screen)
{
	const int MAX_BONUS_ITEMS_DISPLAYED = 7;
	const uint32_t X_PAD = 1;

	int currentLevel = mLevel.GetCurrentLevel();
	int startLevel = std::max(1, currentLevel - MAX_BONUS_ITEMS_DISPLAYED + 1);

	uint32_t xPos = App::Singleton().Width() - X_PAD;

	for (int lvl = startLevel; lvl <= currentLevel; ++lvl)
	{
		std::string spriteName = mLevel.GetBonusItemSpriteNameForLevel(lvl);
		if (spriteName.empty())
		{
			continue;
		}

		auto sprite = mPacmanSpriteSheet.GetSprite(spriteName);
		xPos -= sprite.width;
		screen.Draw(mPacmanSpriteSheet, spriteName, Vec2D(static_cast<float>(xPos), static_cast<float>(App::Singleton().Height() - sprite.height)));
		xPos -= X_PAD;
	}
}

const std::string& PacmanGame::GetName() const
{
	static std::string name = "Level";
	return name;
}

void PacmanGame::ResetGame()
{
	mNumLives = MAX_NUM_LIVES;
	mPressedDirection = PacmanMovement::NONE;
	mPacman.ResetScore();
	mLevel.ResetToFirstLevel();
	ResetLevel();
}

void PacmanGame::ResetLevel()
{
    mReleaseGhostTimer = 0;
	mGhostEatenTimer = 0;
	mLevelCompleteTimer = 0;
	mEatenGhostIndex = -1;
	mPressedDirection = PacmanMovement::NONE;
	mGameState = PacmanGameState::LEVEL_STARTING;
	mLevel.ClearActiveBonusItem();
	mPacman.MoveTo(mLevel.GetPacmanSpawnLocation());
	mPacman.ResetToFirstAnimation();

	for (auto& ghost : mGhosts)
	{
		ghost.ResetToFirstPostion();
	}

	mGhosts[GhostName::BLINKY].ReleaseFromPen();
	mGhosts[GhostName::BLINKY].SetMovementDirection(PacmanMovement::LEFT);
}

void PacmanGame::UpdatePacmanMovement()
{
	if (mPressedDirection == PacmanMovement::NONE || mPacman.IsCornering())
	{
		return;
	}

	PacmanMovement currentDirection = mPacman.GetMovementDirection();
	if (mPressedDirection == currentDirection)
	{
		return;
	}

	AARectangle pacmanBBox = mPacman.GetBoundingBox();
	if (!mLevel.WillCollide(pacmanBBox, mPressedDirection))
	{
		mPacman.SetMovementDirection(mPressedDirection);
		return;
	}

	if (mPressedDirection == GetOppositeDirection(currentDirection))
	{
		return;
	}

	const bool turningVertical = (mPressedDirection == PacmanMovement::UP || mPressedDirection == PacmanMovement::DOWN);
	Vec2D primaryStep = turningVertical ? Vec2D(1.0f, 0.0f) : Vec2D(0.0f, 1.0f);
	if (currentDirection != PacmanMovement::NONE)
	{
		primaryStep = GetMovementVector(currentDirection);
	}

	Vec2D candidateSteps[2] = { primaryStep, -primaryStep };
	const Vec2D turnVec = GetMovementVector(mPressedDirection);

	for (int dist = 1; dist <= CORNER_CUT_WINDOW; ++dist)
	{
		for (const Vec2D& alignStep : candidateSteps)
		{
			AARectangle alignedBBox = pacmanBBox;
			alignedBBox.MoveBy(alignStep * static_cast<float>(dist));
			if (mLevel.CollidesWithWallsOrGate(alignedBBox))
			{
				continue;
			}

			AARectangle entranceBBox = alignedBBox;
			entranceBBox.MoveBy(turnVec);
			if (mLevel.CollidesWithWallsOrGate(entranceBBox))
			{
				continue;
			}

			AARectangle destBBox = alignedBBox;
			destBBox.MoveBy(turnVec * static_cast<float>(dist));
			if (mLevel.CollidesWithWallsOrGate(destBBox))
			{
				continue;
			}

			mPacman.StartCornerTurn(mPressedDirection, alignStep, dist);
			return;
		}
	}
}

void PacmanGame::HandleGameControllerState(uint32_t dt, InputState state, PacmanMovement direction)
{
	if (GameController::IsPressed(state))
	{
		mPressedDirection = direction;
		if (mGameState == PacmanGameState::LEVEL_STARTING)
		{
			mGameState = PacmanGameState::PLAY_GAME;
		}
	}
}

void PacmanGame::SetupGhosts()
{
	const Vec2D BLINKY_SCATTER_POS = Vec2D(App::Singleton().Width() - 24, 0);
	const Vec2D INKY_SCATTER_POS = Vec2D(App::Singleton().Width(), App::Singleton().Height());
	const Vec2D PINKY_SCATTER_POS = Vec2D(24, 0);
	const Vec2D CLYDE_SCATTER_POS = Vec2D(0, App::Singleton().Height());

	mGhosts.resize(NUM_GHOSTS);
	mGhostsAIs.resize(NUM_GHOSTS);

	const Vec2D& penCenter = mLevel.GetGhostSpawnPoints()[PINKY];
	const Vec2D& penExit = mLevel.GetGhostSpawnPoints()[BLINKY];

	Ghost blinky;
	blinky.Init(mPacmanSpriteSheet, App::Singleton().GetBasePath() + "res/Ghost_animations.txt", mLevel.GetGhostSpawnPoints()[BLINKY], GHOST_MOVEMENT_SPEED, true, Color::Red());
	blinky.SetMovementDirection(PacmanMovement::LEFT);
	mGhosts[BLINKY] = blinky;

	auto blinkyAI = GhostAI();
	blinkyAI.Init(mGhosts[BLINKY], blinky.GetBoundingBox().GetWidth(), BLINKY_SCATTER_POS, penCenter, penCenter, penExit, BLINKY);

	mGhostsAIs[BLINKY] = blinkyAI;

	Ghost pinky;
	pinky.Init(mPacmanSpriteSheet, App::Singleton().GetBasePath() + "res/Ghost_animations.txt", mLevel.GetGhostSpawnPoints()[PINKY], GHOST_MOVEMENT_SPEED, true, Color::Pink());
	pinky.SetMovementDirection(PacmanMovement::DOWN);
	mGhosts[PINKY] = pinky;

	auto pinkyAI = GhostAI();
	pinkyAI.Init(mGhosts[PINKY], pinky.GetBoundingBox().GetWidth(), PINKY_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[PINKY], penExit, PINKY);

	mGhostsAIs[PINKY] = pinkyAI;

	Ghost inky;
	inky.Init(mPacmanSpriteSheet, App::Singleton().GetBasePath() + "res/Ghost_animations.txt", mLevel.GetGhostSpawnPoints()[INKY], GHOST_MOVEMENT_SPEED, true, Color::Cyan());
	inky.SetMovementDirection(PacmanMovement::UP);
	mGhosts[INKY] = inky;

	auto inkyAI = GhostAI();
	inkyAI.Init(mGhosts[INKY], inky.GetBoundingBox().GetWidth(), INKY_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[INKY], penExit, INKY);

	mGhostsAIs[INKY] = inkyAI;

	Ghost clyde;
	clyde.Init(mPacmanSpriteSheet, App::Singleton().GetBasePath() + "res/Ghost_animations.txt", mLevel.GetGhostSpawnPoints()[CLYDE], GHOST_MOVEMENT_SPEED, true, Color::Orange());
	clyde.SetMovementDirection(PacmanMovement::UP);
	mGhosts[CLYDE] = clyde;

	auto clydeAI = GhostAI();
	clydeAI.Init(mGhosts[CLYDE], clyde.GetBoundingBox().GetWidth(), CLYDE_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[CLYDE], penExit, CLYDE);

	mGhostsAIs[CLYDE] = clydeAI;

	for (size_t i = 0; i < NUM_GHOSTS; ++i)
	{
		mGhosts[i].SetGhostDelegate(mGhostsAIs[i]);
	}
}
