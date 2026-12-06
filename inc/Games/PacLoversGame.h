#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Games/Game.h"
#include "Games/Ghost.h"
#include "Games/GhostAI.h"
#include "Games/PacLoversConfig.h"
#include "Games/Pacman.h"
#include "Games/PacmanLevel.h"
#include "Graphics/SpriteSheet.h"
#include "Input/InputAction.h"
#include "Network/MulticastSocket.h"
#include "Utils/HighScoreTable.h"

enum class PacLoversGameState : uint8_t
{
	WAITING_FOR_PEER = 0,
	LEVEL_STARTING,
	PLAY_GAME,
	GHOST_EATEN,
	LEVEL_COMPLETE,
	GAME_OVER
};

class PacLoversGame : public Game
{
public:
	virtual ~PacLoversGame() override;
	virtual void Init(GameController& controller) override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& screen) override;
	virtual const std::string& GetName() const override;

private:
	void LoadSounds();
	void UpdateBackgroundAudio();
	void CheckExtraLives();
	void ExitGameOver();
	void ResetGame();
	void ResetLevel();
	void SetupGhosts();

	void StartFromReady(int triggeringPlayer, PacmanMovement triggerDir);
	void UpdatePlayerMovement(Pacman& player, PacmanMovement& pressedDir);
	void UpdatePlayerGhostMovement(Ghost& ghost, PacmanMovement pressedDir);
	void HandlePlayerBounce();
	void RespawnPlayer(int playerIndex);
	void HandleLocalDirection(InputState state, PacmanMovement direction);

	// Networking
	void PollNetwork(uint32_t dt);
	void SendHello();
	void SendClientInput(bool startPressed);
	void SendStateSnapshot(uint8_t soundEvents);
	void HandleIncomingPacket(const uint8_t* data, size_t size);
	void PlaySoundEvents(uint8_t soundEvents);

	// HUD drawing
	void DrawTopBar(Screen& screen);
	void DrawBottomBar(Screen& screen);
	void DrawWaitingScreen(Screen& screen);

	// Players & Level
	SpriteSheet mPacmanSpriteSheet;
	SpriteSheet mMsPacmanSpriteSheet;
	Pacman mPacman;
	Pacman mMsPacman;
	PacmanLevel mLevel;
	std::vector<Ghost> mGhosts;
	std::vector<GhostAI> mGhostsAIs;

	Vec2D mP1Spawn;
	Vec2D mP2Spawn;
	PacmanMovement mP1PressedDir;
	PacmanMovement mP2PressedDir;
	int mP1Lives;
	int mP2Lives;
	uint32_t mP1InvincibleTimer;
	uint32_t mP2InvincibleTimer;
	bool mP1ExtraLifeAwarded;
	bool mP2ExtraLifeAwarded;
	uint32_t mPlayerBounceCooldown;

	// Timers & state
	PacLoversGameState mGameState;
	uint32_t mReleaseGhostTimer;
	uint32_t mGhostEatenTimer;
	uint32_t mLevelCompleteTimer;
	uint32_t mLastGhostEatenPoints;
	Vec2D mGhostEatenPosition;
	int mEatenGhostIndex;
	AARectangle mStringRect;

	// High scores
	HighScoreTable mHighScoreTable;
	std::string mHighScoreFilePath;

	// Networking state
	PacLoversNetworkConfig mNetConfig;
	MulticastSocket mSocket;
	uint32_t mSessionId;
	uint32_t mPeerId;
	bool mIsHost;
	bool mPeerConnected;
	bool mSoloMode;
	uint32_t mHelloTimer;
	uint32_t mNetSendTimer;
	uint32_t mOutboundSeq;
	uint32_t mLastSnapshotSeq;
	uint32_t mLastClientInputSeq;
	uint32_t mLocalInputId;
	uint32_t mLastAppliedClientInputId;
	bool mClientPendingStart;
	uint8_t mPendingSoundEvents;
	bool mClientChompToggle;
	bool mSocketOpenFailed;
};
