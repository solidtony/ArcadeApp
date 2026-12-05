#pragma once

#include <stdint.h>
#include <string>

#include "Scenes/Scene.h"
#include "Utils/HighScoreTable.h"

class HighScoreScene : public Scene
{
public:
	// View leaderboard mode
	HighScoreScene(const std::string& gameTitle, const std::string& filePath);

	// Enter new high score initials mode
	HighScoreScene(const std::string& gameTitle, const std::string& filePath, uint32_t newScore);

	virtual void Init() override;
	virtual void Update(uint32_t dt) override;
	virtual void Draw(Screen& theScreen) override;
	virtual const std::string& GetSceneName() const override;

private:
	void DrawEntryMode(Screen& theScreen);
	void DrawLeaderboard(Screen& theScreen);
	void CycleCurrentChar(int delta);
	void MoveCursor(int delta);
	void ConfirmEntry();

	std::string mGameTitle;
	std::string mFilePath;
	HighScoreTable mTable;

	bool mEnteringInitials;
	uint32_t mNewScore;
	char mInitials[3];
	int mCursorIndex;
	int mHighlightedRank;
	uint32_t mBlinkTimer;
};
