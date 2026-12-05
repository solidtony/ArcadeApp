#include "Scenes/HighScoreScene.h"

#include <string>

#include "App/App.h"
#include "Graphics/BitmapFont.h"
#include "Graphics/Color.h"
#include "Graphics/Screen.h"
#include "Input/GameController.h"
#include "Shapes/AARectangle.h"
#include "Utils/Vec2D.h"

namespace
{
	const uint32_t CURSOR_BLINK_INTERVAL = 250;
}

HighScoreScene::HighScoreScene(const std::string& gameTitle, const std::string& filePath)
	: mGameTitle(gameTitle)
	, mFilePath(filePath)
	, mEnteringInitials(false)
	, mNewScore(0)
	, mInitials{ 'A', 'A', 'A' }
	, mCursorIndex(0)
	, mHighlightedRank(-1)
	, mBlinkTimer(0)
{
}

HighScoreScene::HighScoreScene(const std::string& gameTitle, const std::string& filePath, uint32_t newScore)
	: mGameTitle(gameTitle)
	, mFilePath(filePath)
	, mEnteringInitials(true)
	, mNewScore(newScore)
	, mInitials{ 'A', 'A', 'A' }
	, mCursorIndex(0)
	, mHighlightedRank(-1)
	, mBlinkTimer(0)
{
}

void HighScoreScene::Init()
{
	mTable.Load(mFilePath);

	if (mEnteringInitials && !mTable.IsHighScore(mNewScore))
	{
		mEnteringInitials = false;
	}

	ButtonAction upAction;
	upAction.key = GameController::UpKey();
	upAction.action = [this](uint32_t dt, InputState state)
	{
		if (mEnteringInitials && GameController::IsPressed(state))
		{
			CycleCurrentChar(1);
		}
	};
	mGameController.AddInputActionForKey(upAction);

	ButtonAction downAction;
	downAction.key = GameController::DownKey();
	downAction.action = [this](uint32_t dt, InputState state)
	{
		if (mEnteringInitials && GameController::IsPressed(state))
		{
			CycleCurrentChar(-1);
		}
	};
	mGameController.AddInputActionForKey(downAction);

	ButtonAction leftAction;
	leftAction.key = GameController::LeftKey();
	leftAction.action = [this](uint32_t dt, InputState state)
	{
		if (mEnteringInitials && GameController::IsPressed(state))
		{
			MoveCursor(-1);
		}
	};
	mGameController.AddInputActionForKey(leftAction);

	ButtonAction rightAction;
	rightAction.key = GameController::RightKey();
	rightAction.action = [this](uint32_t dt, InputState state)
	{
		if (mEnteringInitials && GameController::IsPressed(state))
		{
			MoveCursor(1);
		}
	};
	mGameController.AddInputActionForKey(rightAction);

	ButtonAction acceptAction;
	acceptAction.key = GameController::ActionKey();
	acceptAction.action = [this](uint32_t dt, InputState state)
	{
		if (mEnteringInitials && GameController::IsPressed(state))
		{
			ConfirmEntry();
		}
	};
	mGameController.AddInputActionForKey(acceptAction);

	ButtonAction backAction;
	backAction.key = GameController::CancelKey();
	backAction.action = [this](uint32_t dt, InputState state)
	{
		if (GameController::IsPressed(state))
		{
			App::Singleton().PopScene();
		}
	};
	mGameController.AddInputActionForKey(backAction);
}

void HighScoreScene::Update(uint32_t dt)
{
	if (mEnteringInitials)
	{
		mBlinkTimer += dt;
	}
}

void HighScoreScene::Draw(Screen& theScreen)
{
	if (mEnteringInitials)
	{
		DrawEntryMode(theScreen);
	}
	else
	{
		DrawLeaderboard(theScreen);
	}
}

void HighScoreScene::DrawEntryMode(Screen& theScreen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const uint32_t screenWidth = App::Singleton().Width();

	auto drawCentered = [&](const std::string& text, uint32_t y, const Color& color)
	{
		Size size = font.GetSizeOf(text);
		float x = (static_cast<float>(screenWidth) - static_cast<float>(size.width)) / 2.0f;
		if (x < 0.0f) { x = 0.0f; }
		theScreen.Draw(font, text, Vec2D(x, static_cast<float>(y)), color);
	};

	drawCentered("NEW HIGH SCORE!", 36, Color::Yellow());
	drawCentered(mGameTitle, 54, Color::Cyan());
	drawCentered("SCORE " + std::to_string(mNewScore), 84, Color::White());
	drawCentered("ENTER INITIALS", 114, Color::Pink());

	// Draw 3 editable letters with a blinking highlight box around the active letter
	const uint32_t slotSpacing = 24;
	const uint32_t startX = (screenWidth - (slotSpacing * 2 + 7)) / 2;
	const uint32_t lettersY = 144;
	const bool showCursor = ((mBlinkTimer / CURSOR_BLINK_INTERVAL) % 2) == 0;

	for (int i = 0; i < 3; ++i)
	{
		uint32_t x = startX + static_cast<uint32_t>(i) * slotSpacing;
		std::string ch(1, mInitials[i]);
		Color letterColor = (i == mCursorIndex) ? Color::Yellow() : Color::White();
		theScreen.Draw(font, ch, Vec2D(static_cast<float>(x), static_cast<float>(lettersY)), letterColor);

		if (i == mCursorIndex && showCursor)
		{
			AARectangle cursorBox(Vec2D(static_cast<float>(x - 3), static_cast<float>(lettersY - 3)), 13, 14);
			theScreen.Draw(cursorBox, Color::Yellow());
		}
	}

	drawCentered("UP-DN LETTER", 196, Color::Cyan());
	drawCentered("LT-RT MOVE", 212, Color::Cyan());
	drawCentered("A SAVE  S SKIP", 244, Color::Yellow());
}

void HighScoreScene::DrawLeaderboard(Screen& theScreen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const uint32_t screenWidth = App::Singleton().Width();

	auto drawCentered = [&](const std::string& text, uint32_t y, const Color& color)
	{
		Size size = font.GetSizeOf(text);
		float x = (static_cast<float>(screenWidth) - static_cast<float>(size.width)) / 2.0f;
		if (x < 0.0f) { x = 0.0f; }
		theScreen.Draw(font, text, Vec2D(x, static_cast<float>(y)), color);
	};

	drawCentered("HIGH SCORES", 16, Color::Yellow());
	drawCentered(mGameTitle, 32, Color::Cyan());

	const auto& entries = mTable.GetEntries();
	if (entries.empty())
	{
		drawCentered("NO SCORES YET", 136, Color::White());
	}
	else
	{
		const uint32_t startY = 58;
		const uint32_t rowHeight = 18;
		const float leftX = 20.0f;
		const float rightEdgeX = static_cast<float>(screenWidth) - 20.0f;

		for (size_t i = 0; i < entries.size(); ++i)
		{
			uint32_t y = startY + static_cast<uint32_t>(i) * rowHeight;

			Color rowColor = Color::White();
			if (static_cast<int>(i) == mHighlightedRank)
			{
				rowColor = Color::Yellow();
			}
			else if (i == 0)
			{
				rowColor = Color::Yellow();
			}
			else if (i == 1)
			{
				rowColor = Color::Cyan();
			}
			else if (i == 2)
			{
				rowColor = Color::Pink();
			}

			std::string rankStr = std::to_string(i + 1) + ".";
			if (i + 1 < 10)
			{
				rankStr = " " + rankStr;
			}
			std::string label = rankStr + " " + entries[i].name;
			theScreen.Draw(font, label, Vec2D(leftX, static_cast<float>(y)), rowColor);

			std::string scoreStr = std::to_string(entries[i].score);
			Size scoreSize = font.GetSizeOf(scoreStr);
			float scoreX = rightEdgeX - static_cast<float>(scoreSize.width);
			theScreen.Draw(font, scoreStr, Vec2D(scoreX, static_cast<float>(y)), rowColor);
		}
	}

	drawCentered("S BACK", 260, Color::Cyan());
}

void HighScoreScene::CycleCurrentChar(int delta)
{
	int offset = (mInitials[mCursorIndex] - 'A' + delta + 26) % 26;
	mInitials[mCursorIndex] = static_cast<char>('A' + offset);
	mBlinkTimer = 0;
}

void HighScoreScene::MoveCursor(int delta)
{
	mCursorIndex = (mCursorIndex + delta + 3) % 3;
	mBlinkTimer = 0;
}

void HighScoreScene::ConfirmEntry()
{
	std::string name(mInitials, 3);
	size_t rank = mTable.AddScore(name, mNewScore);
	mTable.Save(mFilePath);
	mHighlightedRank = static_cast<int>(rank);
	mEnteringInitials = false;
}

const std::string& HighScoreScene::GetSceneName() const
{
	static std::string name = "High Scores";
	return name;
}
