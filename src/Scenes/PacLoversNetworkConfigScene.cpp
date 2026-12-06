#include "Scenes/PacLoversNetworkConfigScene.h"

#include <algorithm>
#include <sstream>

#include "App/App.h"
#include "Graphics/BitmapFont.h"
#include "Graphics/Color.h"
#include "Graphics/Screen.h"
#include "Input/GameController.h"
#include "Shapes/AARectangle.h"
#include "Utils/Vec2D.h"

namespace
{
	const int NUM_ROWS = 4;
	const uint32_t BLINK_INTERVAL = 250;
}

PacLoversNetworkConfigScene::PacLoversNetworkConfigScene()
	: mOctets{ 239, 255, 0, 42 }
	, mPortDigits{ 4, 1, 2, 3, 4 }
	, mSelectedRow(0)
	, mSubCursor(0)
	, mEditing(false)
	, mBlinkTimer(0)
{
}

void PacLoversNetworkConfigScene::ParseIpToOctets()
{
	std::istringstream iss(mConfig.multicastIp);
	std::string part;
	int idx = 0;
	while (std::getline(iss, part, '.') && idx < 4)
	{
		mOctets[idx++] = std::stoi(part);
	}

	int p = mConfig.port;
	for (int i = 4; i >= 0; --i)
	{
		mPortDigits[i] = p % 10;
		p /= 10;
	}
}

std::string PacLoversNetworkConfigScene::FormatIpFromOctets() const
{
	return std::to_string(mOctets[0]) + "."
		+ std::to_string(mOctets[1]) + "."
		+ std::to_string(mOctets[2]) + "."
		+ std::to_string(mOctets[3]);
}

void PacLoversNetworkConfigScene::AdjustValue(int delta)
{
	if (mSelectedRow == 0)
	{
		int minVal = (mSubCursor == 0) ? 224 : 0;
		int maxVal = (mSubCursor == 0) ? 239 : 255;
		int range = maxVal - minVal + 1;
		mOctets[mSubCursor] = minVal + ((mOctets[mSubCursor] - minVal + delta + range) % range);
		mConfig.multicastIp = FormatIpFromOctets();
	}
	else if (mSelectedRow == 1)
	{
		mPortDigits[mSubCursor] = (mPortDigits[mSubCursor] + delta + 10) % 10;
		int portVal = mPortDigits[0] * 10000 + mPortDigits[1] * 1000 + mPortDigits[2] * 100 + mPortDigits[3] * 10 + mPortDigits[4];
		if (portVal < 1024)
		{
			portVal = 1024;
		}
		else if (portVal > 65535)
		{
			portVal = 65535;
		}
		mConfig.port = static_cast<uint16_t>(portVal);
		int p = portVal;
		for (int i = 4; i >= 0; --i)
		{
			mPortDigits[i] = p % 10;
			p /= 10;
		}
	}
	else if (mSelectedRow == 2)
	{
		int r = (static_cast<int>(mConfig.preferredRole) + delta + 3) % 3;
		mConfig.preferredRole = static_cast<PacLoversRole>(r);
	}
	mBlinkTimer = 0;
}

void PacLoversNetworkConfigScene::SaveAndExit()
{
	mConfig.multicastIp = FormatIpFromOctets();
	mConfig.Save(PacLoversNetworkConfig::DefaultConfigPath());
	App::Singleton().PopScene();
}

void PacLoversNetworkConfigScene::Init()
{
	mConfig.Load(PacLoversNetworkConfig::DefaultConfigPath());
	ParseIpToOctets();

	ButtonAction upAction;
	upAction.key = GameController::UpKey();
	upAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mEditing)
		{
			AdjustValue(1);
		}
		else
		{
			mSelectedRow = (mSelectedRow - 1 + NUM_ROWS) % NUM_ROWS;
			mSubCursor = 0;
		}
	};
	mGameController.AddInputActionForKey(upAction);

	ButtonAction downAction;
	downAction.key = GameController::DownKey();
	downAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mEditing)
		{
			AdjustValue(-1);
		}
		else
		{
			mSelectedRow = (mSelectedRow + 1) % NUM_ROWS;
			mSubCursor = 0;
		}
	};
	mGameController.AddInputActionForKey(downAction);

	ButtonAction leftAction;
	leftAction.key = GameController::LeftKey();
	leftAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mEditing)
		{
			if (mSelectedRow == 0)
			{
				mSubCursor = (mSubCursor - 1 + 4) % 4;
			}
			else if (mSelectedRow == 1)
			{
				mSubCursor = (mSubCursor - 1 + 5) % 5;
			}
			else if (mSelectedRow == 2)
			{
				AdjustValue(-1);
			}
			mBlinkTimer = 0;
		}
		else if (mSelectedRow == 2)
		{
			AdjustValue(-1);
		}
	};
	mGameController.AddInputActionForKey(leftAction);

	ButtonAction rightAction;
	rightAction.key = GameController::RightKey();
	rightAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mEditing)
		{
			if (mSelectedRow == 0)
			{
				mSubCursor = (mSubCursor + 1) % 4;
			}
			else if (mSelectedRow == 1)
			{
				mSubCursor = (mSubCursor + 1) % 5;
			}
			else if (mSelectedRow == 2)
			{
				AdjustValue(1);
			}
			mBlinkTimer = 0;
		}
		else if (mSelectedRow == 2)
		{
			AdjustValue(1);
		}
	};
	mGameController.AddInputActionForKey(rightAction);

	ButtonAction acceptAction;
	acceptAction.key = GameController::ActionKey();
	acceptAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mSelectedRow == 3)
		{
			SaveAndExit();
		}
		else
		{
			mEditing = !mEditing;
			mSubCursor = 0;
			mBlinkTimer = 0;
		}
	};
	mGameController.AddInputActionForKey(acceptAction);

	ButtonAction backAction;
	backAction.key = GameController::CancelKey();
	backAction.action = [this](uint32_t dt, InputState state)
	{
		if (!GameController::IsPressed(state)) { return; }
		if (mEditing)
		{
			mEditing = false;
		}
		else
		{
			SaveAndExit();
		}
	};
	mGameController.AddInputActionForKey(backAction);
}

void PacLoversNetworkConfigScene::Update(uint32_t dt)
{
	if (mEditing)
	{
		mBlinkTimer += dt;
	}
}

void PacLoversNetworkConfigScene::Draw(Screen& theScreen)
{
	const BitmapFont& font = App::Singleton().GetFont();
	const uint32_t screenWidth = App::Singleton().Width();
	const bool blinkOn = ((mBlinkTimer / BLINK_INTERVAL) % 2) == 0;

	auto drawCentered = [&](const std::string& text, uint32_t y, const Color& color)
	{
		Size size = font.GetSizeOf(text);
		float x = (static_cast<float>(screenWidth) - static_cast<float>(size.width)) / 2.0f;
		if (x < 0.0f) { x = 0.0f; }
		theScreen.Draw(font, text, Vec2D(x, static_cast<float>(y)), color);
	};

	drawCentered("NETWORK CONFIG", 18, Color::Yellow());
	drawCentered("MULTICAST UDP", 34, Color::Cyan());

	// Row 0: Multicast IP
	Color row0Color = (mSelectedRow == 0) ? Color::Yellow() : Color::White();
	drawCentered("MULTICAST IP", 62, row0Color);
	{
		std::string parts[4] = {
			std::to_string(mOctets[0]),
			std::to_string(mOctets[1]),
			std::to_string(mOctets[2]),
			std::to_string(mOctets[3])
		};
		std::string fullIp = FormatIpFromOctets();
		Size fullSize = font.GetSizeOf(fullIp);
		float curX = (static_cast<float>(screenWidth) - static_cast<float>(fullSize.width)) / 2.0f;
		float y = 78.0f;

		for (int i = 0; i < 4; ++i)
		{
			bool activeOctet = (mSelectedRow == 0 && mEditing && mSubCursor == i);
			Color c = activeOctet ? Color::Pink() : row0Color;
			theScreen.Draw(font, parts[i], Vec2D(curX, y), c);
			Size partSize = font.GetSizeOf(parts[i]);

			if (activeOctet && blinkOn)
			{
				AARectangle box(Vec2D(curX - 2.0f, y - 2.0f), partSize.width + 4, partSize.height + 4);
				theScreen.Draw(box, Color::Yellow());
			}

			curX += static_cast<float>(partSize.width + font.GetFontSpacingBetweenLetters());
			if (i < 3)
			{
				theScreen.Draw(font, ".", Vec2D(curX, y), row0Color);
				Size dotSize = font.GetSizeOf(".");
				curX += static_cast<float>(dotSize.width + font.GetFontSpacingBetweenLetters());
			}
		}
	}

	// Row 1: Port
	Color row1Color = (mSelectedRow == 1) ? Color::Yellow() : Color::White();
	drawCentered("PORT", 110, row1Color);
	{
		std::string portStr;
		for (int i = 0; i < 5; ++i)
		{
			portStr.push_back(static_cast<char>('0' + mPortDigits[i]));
		}
		Size fullSize = font.GetSizeOf(portStr);
		float curX = (static_cast<float>(screenWidth) - static_cast<float>(fullSize.width)) / 2.0f;
		float y = 126.0f;

		for (int i = 0; i < 5; ++i)
		{
			std::string d(1, portStr[i]);
			bool activeDigit = (mSelectedRow == 1 && mEditing && mSubCursor == i);
			Color c = activeDigit ? Color::Pink() : row1Color;
			theScreen.Draw(font, d, Vec2D(curX, y), c);
			Size dSize = font.GetSizeOf(d);

			if (activeDigit && blinkOn)
			{
				AARectangle box(Vec2D(curX - 2.0f, y - 2.0f), dSize.width + 4, dSize.height + 4);
				theScreen.Draw(box, Color::Yellow());
			}

			curX += static_cast<float>(dSize.width + font.GetFontSpacingBetweenLetters());
		}
	}

	// Row 2: Player Role
	Color row2Color = (mSelectedRow == 2) ? Color::Yellow() : Color::White();
	drawCentered("PLAYER ROLE", 158, row2Color);
	std::string roleName = "AUTO";
	if (mConfig.preferredRole == PacLoversRole::PACMAN)
	{
		roleName = "PAC-MAN";
	}
	else if (mConfig.preferredRole == PacLoversRole::MS_PACMAN)
	{
		roleName = "MS PAC-MAN";
	}
	drawCentered(roleName, 174, (mSelectedRow == 2 && mEditing) ? Color::Pink() : row2Color);

	// Row 3: Save & Back
	Color row3Color = (mSelectedRow == 3) ? Color::Yellow() : Color::White();
	drawCentered("SAVE AND BACK", 208, row3Color);
	if (mSelectedRow == 3)
	{
		Size s = font.GetSizeOf("SAVE AND BACK");
		float x = (static_cast<float>(screenWidth) - static_cast<float>(s.width)) / 2.0f;
		AARectangle box(Vec2D(x - 4.0f, 204.0f), s.width + 8, s.height + 8);
		theScreen.Draw(box, Color::Yellow());
	}

	if (mEditing)
	{
		drawCentered("LT-RT POS  UP-DN VAL", 244, Color::Cyan());
		drawCentered("A DONE  S CANCEL", 260, Color::Cyan());
	}
	else
	{
		drawCentered("A EDIT  S SAVE-BACK", 252, Color::Cyan());
	}
}

const std::string& PacLoversNetworkConfigScene::GetSceneName() const
{
	static std::string name = "Network Config";
	return name;
}
