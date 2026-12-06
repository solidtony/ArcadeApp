#include "Games/PacLoversGame.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <string>

#include "App/App.h"
#include "Games/PacmanGameUtils.h"
#include "Input/GameController.h"
#include "Network/NetworkBuffer.h"
#include "Scenes/HighScoreScene.h"

namespace
{
	const std::string PACMAN_LIFE_SPRITE_NAME = "pac_man_left_idle";
	const std::string PACMAN_LEAD_SPRITE_NAME = "pac_man_right_idle";
	const std::string MSPACMAN_LEAD_SPRITE_NAME = "pac_man_left_idle";
	const std::string READY_STR = "READY!";
	const std::string GAME_OVER_STR = "GAME OVER";

	const int MAX_NUM_LIVES = 3;
	const int32_t EXTRA_LIFE_SCORE = 10000;
	const uint32_t RELEASE_GHOST_TIME = 5000;
	const uint32_t GHOST_EATEN_PAUSE_TIME = 1000;
	const uint32_t LEVEL_COMPLETE_FREEZE_TIME = 1500;
	const uint32_t LEVEL_COMPLETE_BLINK_INTERVAL = 200;
	const uint32_t LEVEL_COMPLETE_NUM_BLINKS = 4;
	const uint32_t LEVEL_COMPLETE_BLINK_END_TIME = LEVEL_COMPLETE_FREEZE_TIME + LEVEL_COMPLETE_BLINK_INTERVAL * LEVEL_COMPLETE_NUM_BLINKS * 2;
	const uint32_t LEVEL_COMPLETE_BLACK_TIME = 500;
	const uint32_t LEVEL_COMPLETE_TOTAL_TIME = LEVEL_COMPLETE_BLINK_END_TIME + LEVEL_COMPLETE_BLACK_TIME;

	const uint32_t INVINCIBLE_DURATION = 3000;
	const uint32_t INVINCIBLE_BLINK_INTERVAL = 120;
	const int PLAYER_BOUNCE_PIXELS = 8;
	const uint32_t PLAYER_BOUNCE_COOLDOWN = 250;
	const float SPAWN_OFFSET_X = 12.0f;
	const int CORNER_CUT_WINDOW = 4;

	// Network protocol constants
	const uint16_t NET_MAGIC = 0x504C; // 'P', 'L'
	const uint8_t NET_VERSION = 1;
	const uint8_t MSG_HELLO = 1;
	const uint8_t MSG_CLIENT_INPUT = 2;
	const uint8_t MSG_STATE_SNAPSHOT = 3;

	const uint32_t HELLO_SEND_INTERVAL = 250;
	const uint32_t SNAPSHOT_SEND_INTERVAL = 20;
	const uint32_t CLIENT_INPUT_HEARTBEAT = 50;

	const uint8_t SND_CHOMP = 0x01;
	const uint8_t SND_EAT_FRUIT = 0x02;
	const uint8_t SND_EAT_GHOST = 0x04;
	const uint8_t SND_DEATH = 0x08;
	const uint8_t SND_EXTRA_LIFE = 0x10;
	const uint8_t SND_BUMP = 0x20;
	const uint8_t SND_GAME_START = 0x40;
}

PacLoversGame::~PacLoversGame()
{
	mSocket.Close();
	App::Singleton().GetSoundManager().StopAll();
}

void PacLoversGame::LoadSounds()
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
	soundManager.LoadSound("bump", audioDir + "bump.wav");
}

void PacLoversGame::UpdateBackgroundAudio()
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

void PacLoversGame::CheckExtraLives()
{
	if (!mP1ExtraLifeAwarded && mPacman.Score() >= EXTRA_LIFE_SCORE)
	{
		mP1ExtraLifeAwarded = true;
		mP1Lives++;
		App::Singleton().GetSoundManager().PlaySound("extra_life");
		mPendingSoundEvents |= SND_EXTRA_LIFE;
	}

	if (!mP2ExtraLifeAwarded && mMsPacman.Score() >= EXTRA_LIFE_SCORE)
	{
		mP2ExtraLifeAwarded = true;
		mP2Lives++;
		App::Singleton().GetSoundManager().PlaySound("extra_life");
		mPendingSoundEvents |= SND_EXTRA_LIFE;
	}
}

void PacLoversGame::ExitGameOver()
{
	uint32_t localScore = mIsHost
		? static_cast<uint32_t>(mPacman.Score())
		: static_cast<uint32_t>(mMsPacman.Score());
	uint32_t bestScore = std::max(localScore, static_cast<uint32_t>(std::max(mPacman.Score(), mMsPacman.Score())));
	bool isHighScore = mHighScoreTable.IsHighScore(bestScore);
	std::string highScorePath = mHighScoreFilePath;

	App::Singleton().PopScene();

	if (isHighScore)
	{
		App::Singleton().PushScene(std::make_unique<HighScoreScene>("PAC-LOVERS", highScorePath, bestScore));
	}
}

void PacLoversGame::Init(GameController& controller)
{
	mReleaseGhostTimer = 0;
	mGhostEatenTimer = 0;
	mLevelCompleteTimer = 0;
	mLastGhostEatenPoints = 0;
	mGhostEatenPosition = Vec2D::Zero();
	mEatenGhostIndex = -1;
	mP1PressedDir = PacmanMovement::NONE;
	mP2PressedDir = PacmanMovement::NONE;
	mP1Lives = MAX_NUM_LIVES;
	mP2Lives = MAX_NUM_LIVES;
	mP1InvincibleTimer = 0;
	mP2InvincibleTimer = 0;
	mP1ExtraLifeAwarded = false;
	mP2ExtraLifeAwarded = false;
	mPlayerBounceCooldown = 0;

	mIsHost = true;
	mPeerConnected = false;
	mSoloMode = false;
	mPeerId = 0;
	mHelloTimer = HELLO_SEND_INTERVAL;
	mNetSendTimer = 0;
	mOutboundSeq = 0;
	mLastSnapshotSeq = 0;
	mLastClientInputSeq = 0;
	mLocalInputId = 0;
	mLastAppliedClientInputId = 0;
	mClientPendingStart = false;
	mPendingSoundEvents = 0;
	mClientChompToggle = false;
	mSocketOpenFailed = false;

	std::random_device rd;
	std::mt19937 rng(rd());
	mSessionId = rng();
	if (mSessionId == 0) { mSessionId = 1; }

	mHighScoreFilePath = App::Singleton().GetBasePath() + "highscores/paclovers.txt";
	mHighScoreTable.Load(mHighScoreFilePath);

	LoadSounds();

	mPacmanSpriteSheet.Load("PacmanSprites");
	mMsPacmanSpriteSheet.Load("MsPacmanSprites");

	const std::string pacmanAnimPath = App::Singleton().GetBasePath() + "res/Pacman_animations.txt";
	const std::string msPacmanAnimPath = App::Singleton().GetBasePath() + "res/MsPacman_animations.txt";
	mPacman.Init(mPacmanSpriteSheet, pacmanAnimPath, Vec2D::Zero(), PACMAN_MOVEMENT_SPEED, false);
	mMsPacman.Init(mMsPacmanSpriteSheet, msPacmanAnimPath, Vec2D::Zero(), PACMAN_MOVEMENT_SPEED, false);

	mLevel.Init(App::Singleton().GetBasePath() + "res/Pacman_level.txt", &mPacmanSpriteSheet);

	Vec2D centerSpawn = mLevel.GetPacmanSpawnLocation();
	mP1Spawn = Vec2D(centerSpawn.GetX() - SPAWN_OFFSET_X, centerSpawn.GetY());
	mP2Spawn = Vec2D(centerSpawn.GetX() + SPAWN_OFFSET_X, centerSpawn.GetY());

	mStringRect = AARectangle(Vec2D(0, mLevel.GetInGameTextYPos()), App::Singleton().Width(), mPacman.GetBoundingBox().GetHeight());

	SetupGhosts();
	ResetGame();

	mNetConfig.Load(PacLoversNetworkConfig::DefaultConfigPath());
	if (!mSocket.Open(mNetConfig.multicastIp, mNetConfig.port))
	{
		mSocketOpenFailed = true;
	}

	mGameState = PacLoversGameState::WAITING_FOR_PEER;

	ButtonAction leftAction;
	leftAction.key = GameController::LeftKey();
	leftAction.action = [this](uint32_t dt, InputState state)
	{
		HandleLocalDirection(state, PacmanMovement::LEFT);
	};
	controller.AddInputActionForKey(leftAction);

	ButtonAction rightAction;
	rightAction.key = GameController::RightKey();
	rightAction.action = [this](uint32_t dt, InputState state)
	{
		HandleLocalDirection(state, PacmanMovement::RIGHT);
	};
	controller.AddInputActionForKey(rightAction);

	ButtonAction upAction;
	upAction.key = GameController::UpKey();
	upAction.action = [this](uint32_t dt, InputState state)
	{
		HandleLocalDirection(state, PacmanMovement::UP);
	};
	controller.AddInputActionForKey(upAction);

	ButtonAction downAction;
	downAction.key = GameController::DownKey();
	downAction.action = [this](uint32_t dt, InputState state)
	{
		HandleLocalDirection(state, PacmanMovement::DOWN);
	};
	controller.AddInputActionForKey(downAction);

	ButtonAction actionKey;
	actionKey.key = GameController::ActionKey();
	actionKey.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }

		if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
		{
			mSoloMode = true;
			mIsHost = true;
			ResetGame();
			App::Singleton().GetSoundManager().PlaySound("game_start");
		}
		else if (mGameState == PacLoversGameState::LEVEL_STARTING)
		{
			if (mIsHost)
			{
				StartFromReady(0, PacmanMovement::NONE);
			}
			else
			{
				++mLocalInputId;
				mClientPendingStart = true;
				SendClientInput(true);
			}
		}
		else if (mGameState == PacLoversGameState::GAME_OVER)
		{
			ExitGameOver();
		}
	};
	controller.AddInputActionForKey(actionKey);

	ButtonAction cancelKey;
	cancelKey.key = GameController::CancelKey();
	cancelKey.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }

		if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
		{
			App::Singleton().PopScene();
		}
		else if (mGameState == PacLoversGameState::GAME_OVER)
		{
			ExitGameOver();
		}
	};
	controller.AddInputActionForKey(cancelKey);
}

void PacLoversGame::ResetGame()
{
	mP1Lives = MAX_NUM_LIVES;
	mP2Lives = MAX_NUM_LIVES;
	mP1ExtraLifeAwarded = false;
	mP2ExtraLifeAwarded = false;
	mP1PressedDir = PacmanMovement::NONE;
	mP2PressedDir = PacmanMovement::NONE;
	mPacman.ResetScore();
	mMsPacman.ResetScore();
	mLevel.ResetToFirstLevel();
	ResetLevel();
}

void PacLoversGame::ResetLevel()
{
	mReleaseGhostTimer = 0;
	mGhostEatenTimer = 0;
	mLevelCompleteTimer = 0;
	mEatenGhostIndex = -1;
	mP1PressedDir = PacmanMovement::NONE;
	mP2PressedDir = PacmanMovement::NONE;
	mP1InvincibleTimer = 0;
	mP2InvincibleTimer = 0;
	mPlayerBounceCooldown = 0;
	mGameState = PacLoversGameState::LEVEL_STARTING;
	mLevel.ClearActiveBonusItem();

	mPacman.MoveTo(mP1Spawn);
	mPacman.ResetToDirection(PacmanMovement::LEFT);

	mMsPacman.MoveTo(mP2Spawn);
	mMsPacman.ResetToDirection(PacmanMovement::RIGHT);

	for (auto& ghost : mGhosts)
	{
		ghost.ResetToFirstPostion();
	}

	mGhosts[GhostName::BLINKY].ReleaseFromPen();
	mGhosts[GhostName::BLINKY].SetMovementDirection(PacmanMovement::LEFT);
}

void PacLoversGame::SetupGhosts()
{
	const Vec2D BLINKY_SCATTER_POS = Vec2D(App::Singleton().Width() - 24, 0);
	const Vec2D INKY_SCATTER_POS = Vec2D(App::Singleton().Width(), App::Singleton().Height());
	const Vec2D PINKY_SCATTER_POS = Vec2D(24, 0);
	const Vec2D CLYDE_SCATTER_POS = Vec2D(0, App::Singleton().Height());

	mGhosts.resize(NUM_GHOSTS);
	mGhostsAIs.resize(NUM_GHOSTS);

	const Vec2D& penCenter = mLevel.GetGhostSpawnPoints()[PINKY];
	const Vec2D& penExit = mLevel.GetGhostSpawnPoints()[BLINKY];
	const std::string ghostAnim = App::Singleton().GetBasePath() + "res/Ghost_animations.txt";

	Ghost blinky;
	blinky.Init(mPacmanSpriteSheet, ghostAnim, mLevel.GetGhostSpawnPoints()[BLINKY], GHOST_MOVEMENT_SPEED, true, Color::Red());
	blinky.SetMovementDirection(PacmanMovement::LEFT);
	mGhosts[BLINKY] = blinky;
	mGhostsAIs[BLINKY].Init(mGhosts[BLINKY], blinky.GetBoundingBox().GetWidth(), BLINKY_SCATTER_POS, penCenter, penCenter, penExit, BLINKY);

	Ghost pinky;
	pinky.Init(mPacmanSpriteSheet, ghostAnim, mLevel.GetGhostSpawnPoints()[PINKY], GHOST_MOVEMENT_SPEED, true, Color::Pink());
	pinky.SetMovementDirection(PacmanMovement::DOWN);
	mGhosts[PINKY] = pinky;
	mGhostsAIs[PINKY].Init(mGhosts[PINKY], pinky.GetBoundingBox().GetWidth(), PINKY_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[PINKY], penExit, PINKY);

	Ghost inky;
	inky.Init(mPacmanSpriteSheet, ghostAnim, mLevel.GetGhostSpawnPoints()[INKY], GHOST_MOVEMENT_SPEED, true, Color::Cyan());
	inky.SetMovementDirection(PacmanMovement::UP);
	mGhosts[INKY] = inky;
	mGhostsAIs[INKY].Init(mGhosts[INKY], inky.GetBoundingBox().GetWidth(), INKY_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[INKY], penExit, INKY);

	Ghost clyde;
	clyde.Init(mPacmanSpriteSheet, ghostAnim, mLevel.GetGhostSpawnPoints()[CLYDE], GHOST_MOVEMENT_SPEED, true, Color::Orange());
	clyde.SetMovementDirection(PacmanMovement::UP);
	mGhosts[CLYDE] = clyde;
	mGhostsAIs[CLYDE].Init(mGhosts[CLYDE], clyde.GetBoundingBox().GetWidth(), CLYDE_SCATTER_POS, penCenter, mLevel.GetGhostSpawnPoints()[CLYDE], penExit, CLYDE);

	for (size_t i = 0; i < NUM_GHOSTS; ++i)
	{
		mGhosts[i].SetGhostDelegate(mGhostsAIs[i]);
	}
}

void PacLoversGame::StartFromReady(int triggeringPlayer, PacmanMovement triggerDir)
{
	if (mGameState != PacLoversGameState::LEVEL_STARTING)
	{
		return;
	}

	mGameState = PacLoversGameState::PLAY_GAME;
	App::Singleton().GetSoundManager().StopSound("game_start");

	// Both players start traveling away from the center starting position
	if (mP1Lives > 0)
	{
		if (triggeringPlayer == 0 && triggerDir == PacmanMovement::RIGHT)
		{
			mPacman.SetMovementDirection(PacmanMovement::RIGHT);
		}
		else
		{
			mPacman.SetMovementDirection(PacmanMovement::LEFT);
		}
	}

	if (mP2Lives > 0)
	{
		if (triggeringPlayer == 1 && triggerDir == PacmanMovement::LEFT)
		{
			mMsPacman.SetMovementDirection(PacmanMovement::LEFT);
		}
		else
		{
			mMsPacman.SetMovementDirection(PacmanMovement::RIGHT);
		}
	}
}

void PacLoversGame::HandleLocalDirection(InputState state, PacmanMovement direction)
{
	if (!GameController::IsPressed(state))
	{
		return;
	}

	if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
	{
		return;
	}

	if (mIsHost)
	{
		mP1PressedDir = direction;
		if (mGameState == PacLoversGameState::LEVEL_STARTING)
		{
			StartFromReady(0, direction);
		}
	}
	else
	{
		mP2PressedDir = direction;
		++mLocalInputId;
		bool startPressed = (mGameState == PacLoversGameState::LEVEL_STARTING);
		if (startPressed)
		{
			mClientPendingStart = true;
		}
		SendClientInput(startPressed);
	}
}

void PacLoversGame::UpdatePlayerMovement(Pacman& player, PacmanMovement& pressedDir)
{
	if (pressedDir == PacmanMovement::NONE || player.IsCornering())
	{
		return;
	}

	PacmanMovement currentDirection = player.GetMovementDirection();
	if (pressedDir == currentDirection)
	{
		return;
	}

	AARectangle playerBBox = player.GetBoundingBox();
	if (!mLevel.WillCollide(playerBBox, pressedDir))
	{
		player.SetMovementDirection(pressedDir);
		return;
	}

	if (pressedDir == GetOppositeDirection(currentDirection))
	{
		return;
	}

	const bool turningVertical = (pressedDir == PacmanMovement::UP || pressedDir == PacmanMovement::DOWN);
	Vec2D primaryStep = turningVertical ? Vec2D(1.0f, 0.0f) : Vec2D(0.0f, 1.0f);
	if (currentDirection != PacmanMovement::NONE)
	{
		primaryStep = GetMovementVector(currentDirection);
	}

	Vec2D candidateSteps[2] = { primaryStep, -primaryStep };
	const Vec2D turnVec = GetMovementVector(pressedDir);

	for (int dist = 1; dist <= CORNER_CUT_WINDOW; ++dist)
	{
		for (const Vec2D& alignStep : candidateSteps)
		{
			AARectangle alignedBBox = playerBBox;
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

			player.StartCornerTurn(pressedDir, alignStep, dist);
			return;
		}
	}
}

void PacLoversGame::UpdatePlayerGhostMovement(Ghost& ghost, PacmanMovement pressedDir)
{
	PacmanMovement currentDirection = ghost.GetMovementDirection();
	AARectangle ghostBBox = ghost.GetBoundingBox();

	// While vulnerable, allow full directional control (including reversing) without corner-cutting
	if (ghost.IsVulnerable())
	{
		if (pressedDir != PacmanMovement::NONE
			&& pressedDir != currentDirection
			&& !mLevel.WillCollide(ghostBBox, pressedDir))
		{
			ghost.SetMovementDirection(pressedDir);
		}
		return;
	}

	// While alive, disallow reversing direction (180-degree turns) so the player-controlled ghost cannot hover over a dot.
	// Only perpendicular buffered turns are accepted once the ghost has moved since its last turn.
	if (pressedDir != PacmanMovement::NONE
		&& pressedDir != currentDirection
		&& pressedDir != GetOppositeDirection(currentDirection)
		&& (ghost.CanChangeDirection() || currentDirection == PacmanMovement::NONE)
		&& !mLevel.WillCollide(ghostBBox, pressedDir))
	{
		ghost.SetMovementDirection(pressedDir);
		ghost.LockCanChangeDirection();
		return;
	}

	// Never allow the ghost to stall against a wall: if blocked ahead (or stopped),
	// automatically continue into an open perpendicular corridor (like a normal ghost rounding a corner).
	if (currentDirection == PacmanMovement::NONE || mLevel.WillCollide(ghostBBox, currentDirection))
	{
		std::vector<PacmanMovement> perpDirs = GetPerpendicularMovements(currentDirection);
		for (PacmanMovement dir : perpDirs)
		{
			if (!mLevel.WillCollide(ghostBBox, dir))
			{
				ghost.SetMovementDirection(dir);
				ghost.LockCanChangeDirection();
				return;
			}
		}

		// Last-resort fallback only if completely trapped in a dead end
		PacmanMovement opposite = GetOppositeDirection(currentDirection);
		if (opposite != PacmanMovement::NONE && !mLevel.WillCollide(ghostBBox, opposite))
		{
			ghost.SetMovementDirection(opposite);
			ghost.LockCanChangeDirection();
		}
	}
}

void PacLoversGame::HandlePlayerBounce()
{
	if (mPlayerBounceCooldown > 0 || mP1Lives <= 0 || mP2Lives <= 0)
	{
		return;
	}

	AARectangle p1Hit = AARectangle::Inset(mPacman.GetBoundingBox(), Vec2D{ 3.0f, 3.0f });
	AARectangle p2Hit = AARectangle::Inset(mMsPacman.GetBoundingBox(), Vec2D{ 3.0f, 3.0f });

	if (!p1Hit.Intersects(p2Hit))
	{
		return;
	}

	auto computeBounceDir = [](const Pacman& self, const Pacman& other) -> PacmanMovement
	{
		PacmanMovement opp = GetOppositeDirection(self.GetMovementDirection());
		if (opp != PacmanMovement::NONE)
		{
			return opp;
		}

		Vec2D diff = self.Position() - other.Position();
		if (fabsf(diff.GetX()) >= fabsf(diff.GetY()))
		{
			return (diff.GetX() >= 0.0f) ? PacmanMovement::RIGHT : PacmanMovement::LEFT;
		}
		return (diff.GetY() >= 0.0f) ? PacmanMovement::DOWN : PacmanMovement::UP;
	};

	PacmanMovement p1Bounce = computeBounceDir(mPacman, mMsPacman);
	PacmanMovement p2Bounce = computeBounceDir(mMsPacman, mPacman);

	auto pushPlayer = [&](Pacman& player, PacmanMovement& pressedDir, PacmanMovement bounceDir)
	{
		player.Stop();
		Vec2D step = GetMovementVector(bounceDir);
		for (int i = 0; i < PLAYER_BOUNCE_PIXELS; ++i)
		{
			if (!mLevel.WillCollide(player.GetBoundingBox(), bounceDir))
			{
				player.MoveBy(step);
			}
			else
			{
				break;
			}
		}
		player.SetMovementDirection(bounceDir);
		pressedDir = bounceDir;
	};

	pushPlayer(mPacman, mP1PressedDir, p1Bounce);
	pushPlayer(mMsPacman, mP2PressedDir, p2Bounce);

	mPlayerBounceCooldown = PLAYER_BOUNCE_COOLDOWN;
	App::Singleton().GetSoundManager().PlaySound("bump");
	mPendingSoundEvents |= SND_BUMP;
}

void PacLoversGame::RespawnPlayer(int playerIndex)
{
	if (playerIndex == 0)
	{
		mP1Lives--;
		App::Singleton().GetSoundManager().PlaySound("death");
		mPendingSoundEvents |= SND_DEATH;

		if (mP1Lives > 0)
		{
			mPacman.Stop();
			mPacman.MoveTo(mP1Spawn);
			mPacman.SetMovementDirection(PacmanMovement::LEFT);
			mP1PressedDir = PacmanMovement::LEFT;
			mP1InvincibleTimer = INVINCIBLE_DURATION;
		}
		else
		{
			mPacman.Stop();
			mP1PressedDir = PacmanMovement::NONE;
			mP1InvincibleTimer = 0;
		}
	}
	else
	{
		mP2Lives--;
		App::Singleton().GetSoundManager().PlaySound("death");
		mPendingSoundEvents |= SND_DEATH;

		if (mP2Lives > 0)
		{
			mMsPacman.Stop();
			mMsPacman.MoveTo(mP2Spawn);
			mMsPacman.SetMovementDirection(PacmanMovement::RIGHT);
			mP2PressedDir = PacmanMovement::RIGHT;
			mP2InvincibleTimer = INVINCIBLE_DURATION;
		}
		else
		{
			mMsPacman.Stop();
			mP2PressedDir = PacmanMovement::NONE;
			mP2InvincibleTimer = 0;
		}
	}

	if (mP1Lives <= 0 && mP2Lives <= 0)
	{
		mGameState = PacLoversGameState::GAME_OVER;
		App::Singleton().GetSoundManager().StopLoop();
	}
}

void PacLoversGame::Update(uint32_t dt)
{
	PollNetwork(dt);

	if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
	{
		mHelloTimer += dt;
		if (mHelloTimer >= HELLO_SEND_INTERVAL)
		{
			mHelloTimer = 0;
			SendHello();
		}
		return;
	}

	if (!mIsHost)
	{
		// Client sends periodic input heartbeat & animates sprites smoothly between snapshots
		mNetSendTimer += dt;
		if (mNetSendTimer >= CLIENT_INPUT_HEARTBEAT)
		{
			mNetSendTimer = 0;
			SendClientInput(mClientPendingStart && mGameState == PacLoversGameState::LEVEL_STARTING);
		}

		if (mGameState == PacLoversGameState::PLAY_GAME)
		{
			mLevel.TickPowerPelletBlink(dt);
			for (auto& ghost : mGhosts)
			{
				ghost.UpdateSpriteAnimation(dt);
			}
			UpdateBackgroundAudio();
		}
		else
		{
			App::Singleton().GetSoundManager().StopLoop();
		}
		return;
	}

	// Authoritative Host simulation
	PacLoversGameState prevState = mGameState;

	if (mGameState == PacLoversGameState::LEVEL_STARTING)
	{
		// Wait until either player presses a directional button
	}
	else if (mGameState == PacLoversGameState::PLAY_GAME)
	{
		if (mP1InvincibleTimer > 0)
		{
			mP1InvincibleTimer = (mP1InvincibleTimer > dt) ? (mP1InvincibleTimer - dt) : 0;
		}
		if (mP2InvincibleTimer > 0)
		{
			mP2InvincibleTimer = (mP2InvincibleTimer > dt) ? (mP2InvincibleTimer - dt) : 0;
		}
		if (mPlayerBounceCooldown > 0)
		{
			mPlayerBounceCooldown = (mPlayerBounceCooldown > dt) ? (mPlayerBounceCooldown - dt) : 0;
		}

		if (mP1Lives > 0)
		{
			UpdatePlayerMovement(mPacman, mP1PressedDir);
			mPacman.Update(dt);
		}

		if (mP2Lives > 0)
		{
			UpdatePlayerMovement(mMsPacman, mP2PressedDir);
			mMsPacman.Update(dt);
		}

		HandlePlayerBounce();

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

			// Target whichever living player is closer to this ghost
			const Pacman* targetPlayer = &mPacman;
			if (mP1Lives <= 0 && mP2Lives > 0)
			{
				targetPlayer = &mMsPacman;
			}
			else if (mP1Lives > 0 && mP2Lives > 0)
			{
				float d1 = ghost.Position().Distance(mPacman.Position());
				float d2 = ghost.Position().Distance(mMsPacman.Position());
				if (d2 < d1)
				{
					targetPlayer = &mMsPacman;
				}
			}

			bool blinkyPlayerControlled = (i == GhostName::BLINKY)
				&& ((mP1Lives <= 0 && mP2Lives > 0) || (mP2Lives <= 0 && mP1Lives > 0))
				&& ghost.IsReleased()
				&& !ghost.IsDead()
				&& !ghostAI.IsInPen()
				&& !ghostAI.WantsToLeavePen()
				&& !ghostAI.IsEnteringPen();

			if (blinkyPlayerControlled)
			{
				PacmanMovement ghostDir = (mP1Lives <= 0) ? mP1PressedDir : mP2PressedDir;
				UpdatePlayerGhostMovement(ghost, ghostDir);
			}
			else
			{
				auto direction = ghostAI.Update(dt, *targetPlayer, mLevel, mGhosts);
				if ((ghost.IsReleased() && ghost.CanChangeDirection())
					|| (ghost.IsReleased() && (ghostAI.WantsToLeavePen() || (ghostAI.IsEnteringPen() && ghost.GetMovementDirection() == PacmanMovement::NONE)) && direction != PacmanMovement::NONE))
				{
					if (direction != ghost.GetMovementDirection())
					{
						ghost.SetMovementDirection(direction);
						ghost.LockCanChangeDirection();
					}
				}
			}

			ghost.Update(dt);

			// Check ghost collision against both living players
			Pacman* players[2] = { &mPacman, &mMsPacman };
			int* lives[2] = { &mP1Lives, &mP2Lives };
			uint32_t* invinc[2] = { &mP1InvincibleTimer, &mP2InvincibleTimer };

			for (int pi = 0; pi < 2; ++pi)
			{
				if (*lives[pi] <= 0)
				{
					continue;
				}

				if (ghost.IsVulnerable() && players[pi]->GetEatingBoundingBox().Intersects(ghost.GetEatingBoundingBox()))
				{
					ghost.EatenByPacman();
					mLastGhostEatenPoints = players[pi]->AteGhost(ghost.GetPoints());
					CheckExtraLives();
					mGhostEatenPosition = ghost.Position();
					mEatenGhostIndex = static_cast<int>(i);
					mGhostEatenTimer = 0;
					mGameState = PacLoversGameState::GHOST_EATEN;
					App::Singleton().GetSoundManager().StopLoop();
					App::Singleton().GetSoundManager().PlaySound("eat_ghost");
					mPendingSoundEvents |= SND_EAT_GHOST;
					break;
				}
				else if (ghost.IsAlive() && *invinc[pi] == 0 && ghost.GetEatingBoundingBox().Intersects(players[pi]->GetEatingBoundingBox()))
				{
					RespawnPlayer(pi);
					if (mGameState == PacLoversGameState::GAME_OVER)
					{
						break;
					}
				}
			}

			if (mGameState != PacLoversGameState::PLAY_GAME)
			{
				break;
			}
		}

		if (mGameState == PacLoversGameState::PLAY_GAME)
		{
			mLevel.UpdateForPacLovers(dt, mPacman, mP1Lives > 0, mMsPacman, mP2Lives > 0, mGhosts, mGhostsAIs, mPendingSoundEvents);
			CheckExtraLives();

			if (mLevel.IsLevelOver())
			{
				mGameState = PacLoversGameState::LEVEL_COMPLETE;
				mLevelCompleteTimer = 0;
				mLevel.ClearActiveBonusItem();
				mPacman.Stop();
				mMsPacman.Stop();
				mP1PressedDir = PacmanMovement::NONE;
				mP2PressedDir = PacmanMovement::NONE;
				App::Singleton().GetSoundManager().StopLoop();
			}
			else
			{
				UpdateBackgroundAudio();
			}
		}
	}
	else if (mGameState == PacLoversGameState::GHOST_EATEN)
	{
		mGhostEatenTimer += dt;
		if (mGhostEatenTimer >= GHOST_EATEN_PAUSE_TIME)
		{
			mGhostEatenTimer = 0;
			mEatenGhostIndex = -1;
			mGameState = PacLoversGameState::PLAY_GAME;
		}
	}
	else if (mGameState == PacLoversGameState::LEVEL_COMPLETE)
	{
		mLevelCompleteTimer += dt;
		if (mLevelCompleteTimer >= LEVEL_COMPLETE_TOTAL_TIME)
		{
			mLevelCompleteTimer = 0;
			mLevel.IncreaseLevel();
			ResetLevel();
		}
	}

	if (mPeerConnected && !mSoloMode)
	{
		mNetSendTimer += dt;
		if (mNetSendTimer >= SNAPSHOT_SEND_INTERVAL || mPendingSoundEvents != 0 || mGameState != prevState)
		{
			mNetSendTimer = 0;
			SendStateSnapshot(mPendingSoundEvents);
			mPendingSoundEvents = 0;
		}
	}
	else
	{
		mPendingSoundEvents = 0;
	}
}

void PacLoversGame::PollNetwork(uint32_t dt)
{
	(void)dt;
	if (!mSocket.IsOpen())
	{
		return;
	}

	uint8_t buffer[512];
	for (int i = 0; i < 32; ++i)
	{
		int n = mSocket.Receive(buffer, sizeof(buffer));
		if (n <= 0)
		{
			break;
		}
		HandleIncomingPacket(buffer, static_cast<size_t>(n));
	}
}

void PacLoversGame::SendHello()
{
	if (!mSocket.IsOpen()) { return; }

	PacketWriter w;
	w.WriteU16(NET_MAGIC);
	w.WriteU8(NET_VERSION);
	w.WriteU8(MSG_HELLO);
	w.WriteU32(mSessionId);
	w.WriteU8(static_cast<uint8_t>(mNetConfig.preferredRole));
	mSocket.Send(w.Data(), w.Size());
}

void PacLoversGame::SendClientInput(bool startPressed)
{
	if (!mSocket.IsOpen() || mIsHost || !mPeerConnected) { return; }

	PacketWriter w;
	w.WriteU16(NET_MAGIC);
	w.WriteU8(NET_VERSION);
	w.WriteU8(MSG_CLIENT_INPUT);
	w.WriteU32(mSessionId);
	w.WriteU32(++mOutboundSeq);
	w.WriteU32(mLocalInputId);
	w.WriteU8(static_cast<uint8_t>(mP2PressedDir));
	w.WriteU8(startPressed ? 1 : 0);
	mSocket.Send(w.Data(), w.Size());
}

void PacLoversGame::SendStateSnapshot(uint8_t soundEvents)
{
	if (!mSocket.IsOpen() || !mIsHost || !mPeerConnected) { return; }

	PacketWriter w;
	w.WriteU16(NET_MAGIC);
	w.WriteU8(NET_VERSION);
	w.WriteU8(MSG_STATE_SNAPSHOT);
	w.WriteU32(mSessionId);
	w.WriteU32(++mOutboundSeq);

	w.WriteU8(static_cast<uint8_t>(mGameState));
	w.WriteU16(static_cast<uint16_t>(mLevel.GetCurrentLevel()));
	uint16_t stateTimer = 0;
	if (mGameState == PacLoversGameState::LEVEL_COMPLETE)
	{
		stateTimer = static_cast<uint16_t>(std::min<uint32_t>(mLevelCompleteTimer, 65535));
	}
	else if (mGameState == PacLoversGameState::GHOST_EATEN)
	{
		stateTimer = static_cast<uint16_t>(std::min<uint32_t>(mGhostEatenTimer, 65535));
	}
	w.WriteU16(stateTimer);

	// Player 1 (Pac-Man)
	w.WriteI16(static_cast<int16_t>(std::round(mPacman.Position().GetX())));
	w.WriteI16(static_cast<int16_t>(std::round(mPacman.Position().GetY())));
	w.WriteU8(static_cast<uint8_t>(mPacman.GetMovementDirection()));
	w.WriteU32(static_cast<uint32_t>(mPacman.Score()));
	w.WriteU8(static_cast<uint8_t>(std::max(0, mP1Lives)));
	w.WriteU16(static_cast<uint16_t>(std::min<uint32_t>(mP1InvincibleTimer, 65535)));

	// Player 2 (Ms. Pac-Man)
	w.WriteI16(static_cast<int16_t>(std::round(mMsPacman.Position().GetX())));
	w.WriteI16(static_cast<int16_t>(std::round(mMsPacman.Position().GetY())));
	w.WriteU8(static_cast<uint8_t>(mMsPacman.GetMovementDirection()));
	w.WriteU32(static_cast<uint32_t>(mMsPacman.Score()));
	w.WriteU8(static_cast<uint8_t>(std::max(0, mP2Lives)));
	w.WriteU16(static_cast<uint16_t>(std::min<uint32_t>(mP2InvincibleTimer, 65535)));

	// 4 Ghosts
	for (size_t i = 0; i < NUM_GHOSTS; ++i)
	{
		w.WriteI16(static_cast<int16_t>(std::round(mGhosts[i].Position().GetX())));
		w.WriteI16(static_cast<int16_t>(std::round(mGhosts[i].Position().GetY())));
		w.WriteU8(static_cast<uint8_t>(mGhosts[i].GetMovementDirection()));
		w.WriteU8(static_cast<uint8_t>(mGhosts[i].GetGhostState()));
	}

	// Pellet mask (31 bytes)
	uint8_t pelletMask[31];
	mLevel.WritePelletMask(pelletMask);
	w.WriteBytes(pelletMask, 31);

	// Bonus item state
	int bSpawned = 0, bEaten = 0;
	uint32_t bScore = 0, bScoreTimer = 0;
	mLevel.GetBonusItemSyncState(bSpawned, bEaten, bScore, bScoreTimer);
	w.WriteU8(static_cast<uint8_t>(bSpawned));
	w.WriteU8(static_cast<uint8_t>(bEaten));
	w.WriteU32(bScore);
	w.WriteU16(static_cast<uint16_t>(std::min<uint32_t>(bScoreTimer, 65535)));

	// Ghost eaten popup
	w.WriteU16(static_cast<uint16_t>(std::min<uint32_t>(mLastGhostEatenPoints, 65535)));
	w.WriteI16(static_cast<int16_t>(std::round(mGhostEatenPosition.GetX())));
	w.WriteI16(static_cast<int16_t>(std::round(mGhostEatenPosition.GetY())));
	w.WriteU8(static_cast<uint8_t>(mEatenGhostIndex < 0 ? 255 : mEatenGhostIndex));

	w.WriteU8(soundEvents);

	mSocket.Send(w.Data(), w.Size());
}

void PacLoversGame::PlaySoundEvents(uint8_t soundEvents)
{
	SoundManager& sm = App::Singleton().GetSoundManager();
	if (soundEvents & SND_CHOMP)
	{
		mClientChompToggle = !mClientChompToggle;
		sm.PlaySound(mClientChompToggle ? "chomp_1" : "chomp_2", (SoundManager::MAX_VOLUME * 75) / 100);
	}
	if (soundEvents & SND_EAT_FRUIT) { sm.PlaySound("eat_fruit"); }
	if (soundEvents & SND_EAT_GHOST) { sm.StopLoop(); sm.PlaySound("eat_ghost"); }
	if (soundEvents & SND_DEATH) { sm.PlaySound("death"); }
	if (soundEvents & SND_EXTRA_LIFE) { sm.PlaySound("extra_life"); }
	if (soundEvents & SND_BUMP) { sm.PlaySound("bump"); }
	if (soundEvents & SND_GAME_START) { sm.PlaySound("game_start"); }
}

void PacLoversGame::HandleIncomingPacket(const uint8_t* data, size_t size)
{
	PacketReader r(data, size);
	uint16_t magic = 0;
	uint8_t version = 0;
	uint8_t msgType = 0;
	uint32_t senderId = 0;

	if (!r.ReadU16(magic) || !r.ReadU8(version) || !r.ReadU8(msgType) || !r.ReadU32(senderId))
	{
		return;
	}
	if (magic != NET_MAGIC || version != NET_VERSION || senderId == mSessionId)
	{
		return;
	}

	if (msgType == MSG_HELLO)
	{
		uint8_t peerRoleRaw = 0;
		if (!r.ReadU8(peerRoleRaw)) { return; }

		if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
		{
			PacLoversRole peerRole = static_cast<PacLoversRole>(peerRoleRaw);
			PacLoversRole myRole = mNetConfig.preferredRole;

			bool iAmHost = false;
			if (myRole == PacLoversRole::PACMAN && peerRole != PacLoversRole::PACMAN)
			{
				iAmHost = true;
			}
			else if (myRole == PacLoversRole::MS_PACMAN && peerRole != PacLoversRole::MS_PACMAN)
			{
				iAmHost = false;
			}
			else if (peerRole == PacLoversRole::PACMAN && myRole == PacLoversRole::AUTO)
			{
				iAmHost = false;
			}
			else if (peerRole == PacLoversRole::MS_PACMAN && myRole == PacLoversRole::AUTO)
			{
				iAmHost = true;
			}
			else
			{
				iAmHost = (mSessionId < senderId);
			}

			mPeerId = senderId;
			mIsHost = iAmHost;
			mPeerConnected = true;
			mSoloMode = false;

			// Reply so the peer also sees us immediately
			SendHello();

			ResetGame();
			App::Singleton().GetSoundManager().PlaySound("game_start");
			if (mIsHost)
			{
				SendStateSnapshot(0);
			}
		}
		else if (mPeerConnected && senderId == mPeerId)
		{
			// Peer still handshaking; resend snapshot if host
			if (mIsHost)
			{
				SendStateSnapshot(0);
			}
		}
	}
	else if (msgType == MSG_CLIENT_INPUT && mIsHost && mPeerConnected && senderId == mPeerId)
	{
		uint32_t seq = 0;
		uint32_t inputId = 0;
		uint8_t dirRaw = 0;
		uint8_t startFlag = 0;
		if (!r.ReadU32(seq) || !r.ReadU32(inputId) || !r.ReadU8(dirRaw) || !r.ReadU8(startFlag))
		{
			return;
		}
		if (seq <= mLastClientInputSeq)
		{
			return;
		}
		mLastClientInputSeq = seq;

		if (inputId > mLastAppliedClientInputId && dirRaw <= static_cast<uint8_t>(PacmanMovement::RIGHT))
		{
			mLastAppliedClientInputId = inputId;
			PacmanMovement dir = static_cast<PacmanMovement>(dirRaw);
			if (dir != PacmanMovement::NONE)
			{
				mP2PressedDir = dir;
			}
			if (startFlag != 0 && mGameState == PacLoversGameState::LEVEL_STARTING)
			{
				StartFromReady(1, dir);
			}
		}
	}
	else if (msgType == MSG_STATE_SNAPSHOT && !mIsHost && mPeerConnected && senderId == mPeerId)
	{
		uint32_t seq = 0;
		uint8_t stateRaw = 0;
		uint16_t levelNum = 1;
		uint16_t stateTimer = 0;

		if (!r.ReadU32(seq) || !r.ReadU8(stateRaw) || !r.ReadU16(levelNum) || !r.ReadU16(stateTimer))
		{
			return;
		}
		if (seq <= mLastSnapshotSeq)
		{
			return;
		}
		mLastSnapshotSeq = seq;

		PacLoversGameState newState = static_cast<PacLoversGameState>(stateRaw);
		if (mGameState == PacLoversGameState::LEVEL_STARTING && newState == PacLoversGameState::PLAY_GAME)
		{
			App::Singleton().GetSoundManager().StopSound("game_start");
			mClientPendingStart = false;
		}
		if (newState != PacLoversGameState::LEVEL_STARTING)
		{
			mClientPendingStart = false;
		}
		mGameState = newState;
		mLevel.SetLevelForSync(static_cast<int>(levelNum));
		if (mGameState == PacLoversGameState::LEVEL_COMPLETE)
		{
			mLevelCompleteTimer = stateTimer;
		}
		else if (mGameState == PacLoversGameState::GHOST_EATEN)
		{
			mGhostEatenTimer = stateTimer;
		}

		auto applyPlayer = [](PacketReader& pr, Pacman& pl, int& livesOut, uint32_t& invOut) -> bool
		{
			int16_t x = 0, y = 0;
			uint8_t dir = 0, lives = 0;
			uint32_t score = 0;
			uint16_t inv = 0;
			if (!pr.ReadI16(x) || !pr.ReadI16(y) || !pr.ReadU8(dir) || !pr.ReadU32(score) || !pr.ReadU8(lives) || !pr.ReadU16(inv))
			{
				return false;
			}
			Vec2D newPos(static_cast<float>(x), static_cast<float>(y));
			bool moved = (newPos != pl.Position());
			pl.MoveTo(newPos);
			PacmanMovement mdir = static_cast<PacmanMovement>(dir);
			if (mdir != PacmanMovement::NONE)
			{
				pl.SetMovementDirection(mdir);
				if (moved)
				{
					pl.Update(20); // advance chomp animation visually
					pl.MoveTo(newPos); // keep exact authoritative host coordinates
				}
			}
			else
			{
				pl.Stop();
			}
			pl.SetScore(score);
			livesOut = lives;
			invOut = inv;
			return true;
		};

		if (!applyPlayer(r, mPacman, mP1Lives, mP1InvincibleTimer)) { return; }
		if (!applyPlayer(r, mMsPacman, mP2Lives, mP2InvincibleTimer)) { return; }

		for (size_t i = 0; i < NUM_GHOSTS; ++i)
		{
			int16_t gx = 0, gy = 0;
			uint8_t gdir = 0, gstate = 0;
			if (!r.ReadI16(gx) || !r.ReadI16(gy) || !r.ReadU8(gdir) || !r.ReadU8(gstate))
			{
				return;
			}
			mGhosts[i].ApplyNetworkState(
				Vec2D(static_cast<float>(gx), static_cast<float>(gy)),
				static_cast<PacmanMovement>(gdir),
				static_cast<GhostState>(gstate)
			);
		}

		uint8_t pelletMask[31];
		if (!r.ReadBytes(pelletMask, 31)) { return; }
		mLevel.ApplyPelletMask(pelletMask);

		uint8_t bSpawned = 0, bEaten = 0;
		uint32_t bScore = 0;
		uint16_t bScoreTimer = 0;
		if (!r.ReadU8(bSpawned) || !r.ReadU8(bEaten) || !r.ReadU32(bScore) || !r.ReadU16(bScoreTimer))
		{
			return;
		}
		mLevel.SyncBonusItemState(bSpawned, bEaten, bScore, bScoreTimer);

		uint16_t gePoints = 0;
		int16_t geX = 0, geY = 0;
		uint8_t geIdx = 255;
		uint8_t soundEvents = 0;
		if (!r.ReadU16(gePoints) || !r.ReadI16(geX) || !r.ReadI16(geY) || !r.ReadU8(geIdx) || !r.ReadU8(soundEvents))
		{
			return;
		}
		mLastGhostEatenPoints = gePoints;
		mGhostEatenPosition = Vec2D(static_cast<float>(geX), static_cast<float>(geY));
		mEatenGhostIndex = (geIdx == 255) ? -1 : static_cast<int>(geIdx);

		if (soundEvents != 0)
		{
			PlaySoundEvents(soundEvents);
		}
	}
}

void PacLoversGame::DrawWaitingScreen(Screen& screen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const uint32_t screenWidth = App::Singleton().Width();

	auto drawCentered = [&](const std::string& text, uint32_t y, const Color& color)
	{
		Size s = font.GetSizeOf(text);
		float x = (static_cast<float>(screenWidth) - static_cast<float>(s.width)) / 2.0f;
		if (x < 0.0f) { x = 0.0f; }
		screen.Draw(font, text, Vec2D(x, static_cast<float>(y)), color);
	};

	drawCentered("PAC-LOVERS", 36, Color::Pink());
	screen.Draw(mPacmanSpriteSheet, PACMAN_LEAD_SPRITE_NAME, Vec2D(84.0f, 60.0f));
	screen.Draw(mMsPacmanSpriteSheet, MSPACMAN_LEAD_SPRITE_NAME, Vec2D(124.0f, 60.0f));

	if (mSocketOpenFailed)
	{
		drawCentered("NET BIND FAILED", 104, Color::Red());
	}
	else
	{
		drawCentered("WAITING FOR P2...", 104, Color::Yellow());
	}

	drawCentered(mNetConfig.multicastIp, 134, Color::Cyan());
	drawCentered("PORT " + std::to_string(mNetConfig.port), 150, Color::Cyan());

	drawCentered("A PLAY SOLO", 204, Color::White());
	drawCentered("S BACK", 224, Color::White());
}

void PacLoversGame::DrawTopBar(Screen& screen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const float screenWidth = static_cast<float>(App::Singleton().Width());

	uint32_t p1Score = static_cast<uint32_t>(mPacman.Score());
	uint32_t p2Score = static_cast<uint32_t>(mMsPacman.Score());

	bool p1ControllingGhost = (mP1Lives <= 0 && mP2Lives > 0);
	bool p2ControllingGhost = (mP2Lives <= 0 && mP1Lives > 0);

	// Pac-Man (P1) score on the left
	screen.Draw(font, "1P", Vec2D(6.0f, 1.0f), p1ControllingGhost ? Color::Red() : Color::Yellow());
	screen.Draw(font, std::to_string(p1Score), Vec2D(6.0f, 10.0f), Color::White());

	// Ms. Pac-Man (P2) score on the right
	std::string p2Label = "2P";
	Size p2LabelSize = font.GetSizeOf(p2Label);
	screen.Draw(font, p2Label, Vec2D(screenWidth - 6.0f - static_cast<float>(p2LabelSize.width), 1.0f), p2ControllingGhost ? Color::Red() : Color::Pink());

	std::string p2ScoreStr = std::to_string(p2Score);
	Size p2ScoreSize = font.GetSizeOf(p2ScoreStr);
	screen.Draw(font, p2ScoreStr, Vec2D(screenWidth - 6.0f - static_cast<float>(p2ScoreSize.width), 10.0f), Color::White());

	// Center top bar: sprite of whoever is in the lead
	const float centerX = (screenWidth - 16.0f) / 2.0f;
	if (p1Score > p2Score)
	{
		screen.Draw(mPacmanSpriteSheet, PACMAN_LEAD_SPRITE_NAME, Vec2D(centerX, 2.0f));
	}
	else if (p2Score > p1Score)
	{
		screen.Draw(mMsPacmanSpriteSheet, MSPACMAN_LEAD_SPRITE_NAME, Vec2D(centerX, 2.0f));
	}
}

void PacLoversGame::DrawBottomBar(Screen& screen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const uint32_t screenWidth = App::Singleton().Width();
	const uint32_t screenHeight = App::Singleton().Height();

	auto lifeSprite = mPacmanSpriteSheet.GetSprite(PACMAN_LIFE_SPRITE_NAME);
	const float spriteY = static_cast<float>(screenHeight - lifeSprite.height);
	const float textY = spriteY + static_cast<float>(lifeSprite.height - 8) / 2.0f;

	bool p1ControllingGhost = (mP1Lives <= 0 && mP2Lives > 0);
	bool p2ControllingGhost = (mP2Lives <= 0 && mP1Lives > 0);

	// Bottom-left: Pac-Man sprite (or Red Ghost when controlling Blinky) + xN
	const float p1X = 2.0f;
	if (p1ControllingGhost)
	{
		screen.Draw(mPacmanSpriteSheet, "ghost_body_0", Vec2D(p1X, spriteY), Color::Red());
		screen.Draw(mPacmanSpriteSheet, "ghost_eyes_right", Vec2D(p1X, spriteY));
	}
	else
	{
		screen.Draw(mPacmanSpriteSheet, PACMAN_LIFE_SPRITE_NAME, Vec2D(p1X, spriteY));
	}
	std::string p1LivesStr = "X" + std::to_string(std::max(0, mP1Lives));
	screen.Draw(font, p1LivesStr, Vec2D(p1X + static_cast<float>(lifeSprite.width) + 2.0f, textY), p1ControllingGhost ? Color::Red() : Color::Yellow());

	// Bottom-right: Ms. Pac-Man sprite (or Red Ghost when controlling Blinky) + xN
	std::string p2LivesStr = "X" + std::to_string(std::max(0, mP2Lives));
	Size p2TextSize = font.GetSizeOf(p2LivesStr);
	float p2TotalWidth = static_cast<float>(lifeSprite.width) + 2.0f + static_cast<float>(p2TextSize.width);
	float p2StartX = static_cast<float>(screenWidth) - 2.0f - p2TotalWidth;
	if (p2ControllingGhost)
	{
		screen.Draw(mPacmanSpriteSheet, "ghost_body_0", Vec2D(p2StartX, spriteY), Color::Red());
		screen.Draw(mPacmanSpriteSheet, "ghost_eyes_left", Vec2D(p2StartX, spriteY));
	}
	else
	{
		screen.Draw(mMsPacmanSpriteSheet, PACMAN_LIFE_SPRITE_NAME, Vec2D(p2StartX, spriteY));
	}
	screen.Draw(font, p2LivesStr, Vec2D(p2StartX + static_cast<float>(lifeSprite.width) + 2.0f, textY), p2ControllingGhost ? Color::Red() : Color::Pink());

	// Bottom-center: 1 fruit, or 2 identical fruits if on the second level of that fruit
	std::string fruitSpriteName = mLevel.GetBonusItemSpriteNameForLevel(mLevel.GetCurrentLevel());
	if (!fruitSpriteName.empty())
	{
		auto fruitSprite = mPacmanSpriteSheet.GetSprite(fruitSpriteName);
		int fruitCount = mLevel.IsSecondFruitLevel() ? 2 : 1;
		const float fruitGap = 2.0f;
		float totalFruitWidth = static_cast<float>(fruitCount * fruitSprite.width) + static_cast<float>(fruitCount - 1) * fruitGap;
		float fruitX = (static_cast<float>(screenWidth) - totalFruitWidth) / 2.0f;
		float fruitY = static_cast<float>(screenHeight - fruitSprite.height);

		for (int i = 0; i < fruitCount; ++i)
		{
			screen.Draw(mPacmanSpriteSheet, fruitSpriteName, Vec2D(fruitX + static_cast<float>(i) * (static_cast<float>(fruitSprite.width) + fruitGap), fruitY));
		}
	}
}

void PacLoversGame::Draw(Screen& screen)
{
	if (mGameState == PacLoversGameState::WAITING_FOR_PEER)
	{
		DrawWaitingScreen(screen);
		return;
	}

	if (mGameState == PacLoversGameState::LEVEL_COMPLETE && mLevelCompleteTimer >= LEVEL_COMPLETE_BLINK_END_TIME)
	{
		return;
	}

	bool flashMazeWhite = false;
	bool showGhosts = true;
	if (mGameState == PacLoversGameState::LEVEL_COMPLETE && mLevelCompleteTimer >= LEVEL_COMPLETE_FREEZE_TIME)
	{
		showGhosts = false;
		uint32_t blinkElapsed = mLevelCompleteTimer - LEVEL_COMPLETE_FREEZE_TIME;
		flashMazeWhite = ((blinkElapsed / LEVEL_COMPLETE_BLINK_INTERVAL) % 2) == 0;
	}

	mLevel.Draw(screen, flashMazeWhite);

	if (mGameState != PacLoversGameState::GHOST_EATEN)
	{
		if (mP1Lives > 0 && (mP1InvincibleTimer == 0 || ((mP1InvincibleTimer / INVINCIBLE_BLINK_INTERVAL) % 2) == 0))
		{
			mPacman.Draw(screen);
		}
		if (mP2Lives > 0 && (mP2InvincibleTimer == 0 || ((mP2InvincibleTimer / INVINCIBLE_BLINK_INTERVAL) % 2) == 0))
		{
			mMsPacman.Draw(screen);
		}
	}

	if (showGhosts)
	{
		for (size_t i = 0; i < mGhosts.size(); ++i)
		{
			if (mGameState == PacLoversGameState::GHOST_EATEN && static_cast<int>(i) == mEatenGhostIndex)
			{
				continue;
			}
			mGhosts[i].Draw(screen);
		}
	}

	const auto& font = App::Singleton().GetFont();

	if (mGameState == PacLoversGameState::GHOST_EATEN)
	{
		std::string pointsStr = std::to_string(mLastGhostEatenPoints);
		Size pointsSize = font.GetSizeOf(pointsStr);
		Vec2D ghostCenter = mGhostEatenPosition + Vec2D(mPacman.GetBoundingBox().GetWidth() / 2.0f, mPacman.GetBoundingBox().GetHeight() / 2.0f);
		Vec2D textDrawPosition(
			ghostCenter.GetX() - static_cast<float>(pointsSize.width) / 2.0f,
			ghostCenter.GetY() - static_cast<float>(pointsSize.height) / 2.0f
		);

		float maxX = static_cast<float>(App::Singleton().Width() - pointsSize.width);
		float maxY = static_cast<float>(App::Singleton().Height() - pointsSize.height);
		textDrawPosition.SetX(std::max(0.0f, std::min(textDrawPosition.GetX(), maxX)));
		textDrawPosition.SetY(std::max(0.0f, std::min(textDrawPosition.GetY(), maxY)));

		screen.Draw(font, pointsStr, textDrawPosition, Color::Cyan());
	}

	DrawTopBar(screen);

	if (mGameState == PacLoversGameState::LEVEL_STARTING)
	{
		Vec2D textDrawPosition = font.GetDrawPosition(READY_STR, mStringRect, BFXA_CENTER, BFYA_CENTER);
		screen.Draw(font, READY_STR, textDrawPosition, Color::Yellow());
	}
	else if (mGameState == PacLoversGameState::GAME_OVER)
	{
		Vec2D textDrawPosition = font.GetDrawPosition(GAME_OVER_STR, mStringRect, BFXA_CENTER, BFYA_CENTER);
		screen.Draw(font, GAME_OVER_STR, textDrawPosition, Color::Yellow());
	}

	DrawBottomBar(screen);
}

const std::string& PacLoversGame::GetName() const
{
	static std::string name = "Pac-Lovers";
	return name;
}
