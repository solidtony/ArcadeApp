#include "Games/PacmanGame.h"

#include <algorithm>
#include <string>

#include "Games/PacmanGameUtils.h"

#include "App/App.h"
#include "Input/GameController.h"
#include "Scenes/HighScoreScene.h"

namespace
{
	const std::string ONE_UP_STR = "1UP";
	const std::string HIGH_SCORE_STR = "HIGH SCORE";
	const std::string PACMAN_LIFE_SPRITE_NAME = "pac_man_left_idle";
	const size_t MAX_NUM_LIVES = 3;
	const int32_t EXTRA_LIFE_SCORE = 10000;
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

PacmanGame::~PacmanGame()
{
	App::Singleton().GetSoundManager().StopAll();
}

void PacmanGame::LoadSounds()
{
	SoundManager& soundManager = App::Singleton().GetSoundManager();
	const std::string audioDir = App::Singleton().GetBasePath() + "res/audio/";

	soundManager.LoadSound("game_start", audioDir + "game_start.wav");
	soundManager.LoadSound("chomp_1", audioDir + "chomp_1.wav");
	soundManager.LoadSound("chomp_2", audioDir + "chomp_2.wav");
	soundManager.LoadSound("siren_1", audioDir + "siren_1.wav");
	soundManager.LoadSound("siren_2", audioDir + "siren_2.wav");
	soundManager.LoadSound("siren_3", audioDir + "siren_3.wav");
	soundManager.LoadSound("siren_4", audioDir + "siren_4.wav");
	soundManager.LoadSound("siren_5", audioDir + "siren_5.wav");
	soundManager.LoadSound("power_pellet", audioDir + "power_pellet.wav");
	soundManager.LoadSound("retreating", audioDir + "retreating.wav");
	soundManager.LoadSound("eat_ghost", audioDir + "eat_ghost.wav");
	soundManager.LoadSound("eat_fruit", audioDir + "eat_fruit.wav");
	soundManager.LoadSound("death", audioDir + "death.wav");
	soundManager.LoadSound("extra_life", audioDir + "extra_life.wav");
}

void PacmanGame::UpdateBackgroundAudio()
{
	SoundManager& soundManager = App::Singleton().GetSoundManager();

	bool anyRetreating = false;
	bool anyVulnerable = false;
	for (const auto& ghost : mGhosts)
	{
		if (ghost.IsDead())
		{
			anyRetreating = true;
			break;
		}
		if (ghost.IsVulnerable())
		{
			anyVulnerable = true;
		}
	}

	if (anyRetreating)
	{
		soundManager.PlayLoop("retreating", (SoundManager::MAX_VOLUME * 60) / 100);
	}
	else if (anyVulnerable)
	{
		soundManager.PlayLoop("power_pellet", (SoundManager::MAX_VOLUME * 60) / 100);
	}
	else
	{
		size_t remaining = mLevel.NumPelletsRemaining();
		if (remaining > 120)
		{
			soundManager.PlayLoop("siren_1", (SoundManager::MAX_VOLUME * 50) / 100);
		}
		else if (remaining > 60)
		{
			soundManager.PlayLoop("siren_2", (SoundManager::MAX_VOLUME * 52) / 100);
		}
		else if (remaining > 30)
		{
			soundManager.PlayLoop("siren_3", (SoundManager::MAX_VOLUME * 54) / 100);
		}
		else if (remaining > 15)
		{
			soundManager.PlayLoop("siren_4", (SoundManager::MAX_VOLUME * 56) / 100);
		}
		else
		{
			soundManager.PlayLoop("siren_5", (SoundManager::MAX_VOLUME * 58) / 100);
		}
	}
}

void PacmanGame::CheckExtraLife()
{
	if (!mExtraLifeAwarded && mPacman.Score() >= EXTRA_LIFE_SCORE)
	{
		mExtraLifeAwarded = true;
		mNumLives++;
		App::Singleton().GetSoundManager().PlaySound("extra_life");
	}
}

void PacmanGame::ExitGameOver()
{
	uint32_t finalScore = static_cast<uint32_t>(mPacman.Score());
	bool isHighScore = mHighScoreTable.IsHighScore(finalScore);
	std::string highScorePath = mHighScoreFilePath;

	App::Singleton().PopScene();

	if (isHighScore)
	{
		App::Singleton().PushScene(std::make_unique<HighScoreScene>("PAC-MAN", highScorePath, finalScore));
	}
}

void PacmanGame::Init(GameController& controller)
{
	mReleaseGhostTimer = 0;
	mGhostEatenTimer = 0;
	mLevelCompleteTimer = 0;
	mLastGhostEatenPoints = 0;
	mGhostEatenPosition = Vec2D::Zero();
	mEatenGhostIndex = -1;
	mExtraLifeAwarded = false;
	mHighScoreFilePath = App::Singleton().GetBasePath() + "highscores/pacman.txt";
	mHighScoreTable.Load(mHighScoreFilePath);
	mHighScore = mHighScoreTable.GetTopScore();
	LoadSounds();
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
			ExitGameOver();
		}
	};

	controller.AddInputActionForKey(backAction);

	ButtonAction confirmAction;
	confirmAction.key = GameController::ActionKey();
	confirmAction.action = [this](uint32_t dt, InputState state)
	{
		if (mGameState == PacmanGameState::GAME_OVER && GameController::IsPressed(state))
		{
			ExitGameOver();
		}
	};

	controller.AddInputActionForKey(confirmAction);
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
                CheckExtraLife();
                mGhostEatenPosition = ghost.Position();
                mEatenGhostIndex = static_cast<int>(i);
                mGhostEatenTimer = 0;
                mGameState = PacmanGameState::GHOST_EATEN;
                App::Singleton().GetSoundManager().StopLoop();
                App::Singleton().GetSoundManager().PlaySound("eat_ghost");
                return;
            }
            else if (ghost.IsAlive() && ghost.GetEatingBoundingBox().Intersects(mPacman.GetEatingBoundingBox()))
            {
                mNumLives--;
                mGameState = PacmanGameState::LOST_LIFE;
                mPacman.EatenByGhost();
                mPressedDirection = PacmanMovement::NONE;
                mPacman.SetMovementDirection(PacmanMovement::NONE);
                App::Singleton().GetSoundManager().StopLoop();
                App::Singleton().GetSoundManager().PlaySound("death");
                return;
            }
		}

		mLevel.Update(dt, mPacman, mGhosts, mGhostsAIs);
		CheckExtraLife();

		if (mLevel.IsLevelOver())
		{
			mGameState = PacmanGameState::LEVEL_COMPLETE;
			mLevelCompleteTimer = 0;
			mLevel.ClearActiveBonusItem();
			mPacman.Stop();
			mPressedDirection = PacmanMovement::NONE;
			App::Singleton().GetSoundManager().StopLoop();
			return;
		}

		UpdateBackgroundAudio();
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

	// Draw 1UP Score & High Score
	{
		uint32_t currentScore = static_cast<uint32_t>(mPacman.Score());
		uint32_t displayHighScore = std::max(mHighScore, currentScore);

		std::string scoreStr = std::to_string(currentScore);
		std::string highScoreStr = std::to_string(displayHighScore);

		const float screenWidth = static_cast<float>(App::Singleton().Width());

		screen.Draw(font, ONE_UP_STR, Vec2D(16.0f, 1.0f), Color::White());
		screen.Draw(font, scoreStr, Vec2D(16.0f, 10.0f), Color::White());

		Size highLabelSize = font.GetSizeOf(HIGH_SCORE_STR);
		float highLabelX = (screenWidth - static_cast<float>(highLabelSize.width)) / 2.0f;
		screen.Draw(font, HIGH_SCORE_STR, Vec2D(highLabelX, 1.0f), Color::White());

		Size highValSize = font.GetSizeOf(highScoreStr);
		float highValX = (screenWidth - static_cast<float>(highValSize.width)) / 2.0f;
		screen.Draw(font, highScoreStr, Vec2D(highValX, 10.0f), Color::White());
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
	mExtraLifeAwarded = false;
	mPressedDirection = PacmanMovement::NONE;
	mPacman.ResetScore();
	mLevel.ResetToFirstLevel();
	ResetLevel();
	App::Singleton().GetSoundManager().PlaySound("game_start");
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
			App::Singleton().GetSoundManager().StopSound("game_start");
			if (direction == PacmanMovement::UP || direction == PacmanMovement::DOWN)
			{
				mPacman.SetMovementDirection(PacmanMovement::LEFT);
			}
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
