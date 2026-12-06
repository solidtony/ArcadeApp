#include "Games/PacmanLevel.h"

#include <algorithm>
#include <cassert>
#include <string>

#include "App/App.h"
#include "Utils/FileCommandLoader.h"
#include "Graphics/Screen.h"
#include "Graphics/SpriteSheet.h"
#include "Games/Pacman.h"
#include "Games/Ghost.h"
#include "Shapes/Circle.h"
#include "Shapes/AARectangle.h"

namespace {
	const uint32_t NUM_LEVLES = 256;
	const uint32_t SPRITE_HEIGHT = 16;
	const uint32_t SPRITE_WIDTH = 16;
	const size_t FIRST_BONUS_ITEM_PELLETS = 70;
	const size_t SECOND_BONUS_ITEM_PELLETS = 170;
	const uint32_t BONUS_ITEM_MIN_DURATION = 9000;
	const uint32_t BONUS_ITEM_MAX_DURATION = 10000;
	const uint32_t BONUS_SCORE_DISPLAY_TIME = 2000;
	const uint32_t POWER_PELLET_BLINK_INTERVAL = 200;
}

bool PacmanLevel::Init(const std::string& levelPath, const SpriteSheet* noptrSpriteSheet)
{
	mCurrentLevel = 0;
	mnoptrSpriteSheet = noptrSpriteSheet;
	mBonusItemSpriteName = "";
	std::random_device r;
	mGenerator.seed(r());
	mGhostsSpawnPoints.resize(GhostName::NUM_GHOSTS);
	bool wasLevelLoaded = LoadLevel(levelPath);

	if (wasLevelLoaded)
	{
		ResetLevel();
	}

	return wasLevelLoaded;
}

void PacmanLevel::Update(uint32_t dt, Pacman& pacman, std::vector<Ghost>& ghosts, std::vector<GhostAI>& ghostsAIs)
{
	AARectangle pacmanBBox = pacman.GetBoundingBox();
	std::vector<AARectangle> ghostBBoxes;
	ghostBBoxes.reserve(ghosts.size());
	for (const auto& ghost : ghosts)
	{
		ghostBBoxes.push_back(ghost.GetBoundingBox());
	}

	BoundaryEdge edge;
	for (const auto& wall : mWalls)
	{
		if (!pacman.IsCornering() && wall.HasCollided(pacmanBBox, edge))
		{
			Vec2D offset = wall.GetCollisionOffset(pacmanBBox);
			pacman.MoveBy(offset);
			pacman.Stop();
			pacmanBBox = pacman.GetBoundingBox();
		}

		for (size_t i = 0; i < ghosts.size(); ++i)
		{
			if (wall.HasCollided(ghostBBoxes[i], edge))
			{
				Vec2D offset = wall.GetCollisionOffset(ghostBBoxes[i]);
				ghosts[i].MoveBy(offset);
				ghosts[i].Stop();
				ghostBBoxes[i] = ghosts[i].GetBoundingBox();
			}
		}
	}
	for (const auto& gate : mGate)
	{
		if (!pacman.IsCornering() && gate.HasCollided(pacmanBBox, edge))
		{
			Vec2D offset = gate.GetCollisionOffset(pacmanBBox);
			pacman.MoveBy(offset);
			pacman.Stop();
			pacmanBBox = pacman.GetBoundingBox();
		}

		for (size_t i = 0; i < NUM_GHOSTS; ++i)
		{
			GhostAI& ghostAI = ghostsAIs[i];
			Ghost& ghost = ghosts[i];

			if (!(ghostAI.WantsToLeavePen() || ghostAI.IsEnteringPen()) && gate.HasCollided(ghostBBoxes[i], edge))
			{
				Vec2D offset = gate.GetCollisionOffset(ghostBBoxes[i]);
				ghost.MoveBy(offset);
				ghost.Stop();
				ghostBBoxes[i] = ghost.GetBoundingBox();
			}
		}
	}


	for (const Tile& t : mTiles)
	{
		if (t.isTeleportTile)
		{
			AARectangle teleportTileAABB(t.position, t.width, static_cast<float>(mTileHeight));

			Tile* teleportToTile = GetTileForSymbol(t.teleportToSymbol);
			assert(teleportToTile);

			if (teleportToTile->isTeleportTile)
			{
				if (teleportTileAABB.Intersects(pacmanBBox))
				{
					pacman.MoveTo(teleportToTile->position + teleportToTile->offset);
					pacmanBBox = pacman.GetBoundingBox();
				}

				for (size_t i = 0; i < ghosts.size(); ++i)
				{
					if (teleportTileAABB.Intersects(ghostBBoxes[i]))
					{
						ghosts[i].MoveTo(teleportToTile->position + teleportToTile->offset);
						ghostBBoxes[i] = ghosts[i].GetBoundingBox();
					}
				}
			}
		}
	}

	AARectangle pacmanEatingBBox = pacman.GetEatingBoundingBox();
	for (auto& pellet : mPellets)
	{
		if (!pellet.isEaten)
		{
			AARectangle pelletHitbox = pellet.isPowerPellet
				? AARectangle::Inset(pellet.mBBox, Vec2D{ 3.0f, 3.0f })
				: pellet.mBBox;

			if (pacmanEatingBBox.Intersects(pelletHitbox))
			{
				pellet.isEaten = true;

				pacman.AteItem(pellet.score);

				mChompToggle = !mChompToggle;
				App::Singleton().GetSoundManager().PlaySound(mChompToggle ? "chomp_1" : "chomp_2", (SoundManager::MAX_VOLUME * 75) / 100);

				if (pellet.isPowerPellet)
				{
					pacman.ResetGhostEatenMultiplier();
                    for (auto& ghost: ghosts)
                    {
                        ghost.SetStateToVulnerable();
                    }
				}
			}
		}
	}

	if (ShouldSpawnBonusItem())
	{
		SpawnBonusItem();
	}

	if (mBonusItem.spawned && !mBonusItem.eaten)
	{
		mBonusItem.activeTimer += dt;

		AARectangle bonusHitbox = AARectangle::Inset(mBonusItem.bbox, Vec2D{ 6.0f, 6.0f });
		if (pacmanEatingBBox.Intersects(bonusHitbox))
		{
			mBonusItem.eaten = 1;
			mBonusItem.spawned = 0;
			mBonusItem.activeTimer = 0;
			mBonusItem.scoreDisplayTimer = BONUS_SCORE_DISPLAY_TIME;
			pacman.AteItem(mBonusItem.score);
			App::Singleton().GetSoundManager().PlaySound("eat_fruit");
		}
		else if (mBonusItem.activeTimer >= mBonusItem.duration)
		{
			mBonusItem.spawned = 0;
			mBonusItem.activeTimer = 0;
		}
	}

	if (mBonusItem.scoreDisplayTimer > 0)
	{
		mBonusItem.scoreDisplayTimer = (mBonusItem.scoreDisplayTimer > dt)
			? (mBonusItem.scoreDisplayTimer - dt)
			: 0;
	}

	mPowerPelletBlinkTimer += dt;
	if (mPowerPelletBlinkTimer >= POWER_PELLET_BLINK_INTERVAL)
	{
		mPowerPelletBlinkTimer -= POWER_PELLET_BLINK_INTERVAL;
		mPowerPelletVisible = !mPowerPelletVisible;
	}
}

void PacmanLevel::UpdateForPacLovers(uint32_t dt, Pacman& p1, bool p1Alive, Pacman& p2, bool p2Alive,
	std::vector<Ghost>& ghosts, std::vector<GhostAI>& ghostsAIs, uint8_t& soundEventsOut)
{
	Pacman* players[2] = { &p1, &p2 };
	bool alive[2] = { p1Alive, p2Alive };
	AARectangle playerBBoxes[2] = { p1.GetBoundingBox(), p2.GetBoundingBox() };

	std::vector<AARectangle> ghostBBoxes;
	ghostBBoxes.reserve(ghosts.size());
	for (const auto& ghost : ghosts)
	{
		ghostBBoxes.push_back(ghost.GetBoundingBox());
	}

	BoundaryEdge edge;
	for (const auto& wall : mWalls)
	{
		for (int pi = 0; pi < 2; ++pi)
		{
			if (alive[pi] && !players[pi]->IsCornering() && wall.HasCollided(playerBBoxes[pi], edge))
			{
				Vec2D offset = wall.GetCollisionOffset(playerBBoxes[pi]);
				players[pi]->MoveBy(offset);
				players[pi]->Stop();
				playerBBoxes[pi] = players[pi]->GetBoundingBox();
			}
		}

		for (size_t i = 0; i < ghosts.size(); ++i)
		{
			if (wall.HasCollided(ghostBBoxes[i], edge))
			{
				Vec2D offset = wall.GetCollisionOffset(ghostBBoxes[i]);
				ghosts[i].MoveBy(offset);
				ghosts[i].Stop();
				ghostBBoxes[i] = ghosts[i].GetBoundingBox();
			}
		}
	}

	for (const auto& gate : mGate)
	{
		for (int pi = 0; pi < 2; ++pi)
		{
			if (alive[pi] && !players[pi]->IsCornering() && gate.HasCollided(playerBBoxes[pi], edge))
			{
				Vec2D offset = gate.GetCollisionOffset(playerBBoxes[pi]);
				players[pi]->MoveBy(offset);
				players[pi]->Stop();
				playerBBoxes[pi] = players[pi]->GetBoundingBox();
			}
		}

		for (size_t i = 0; i < NUM_GHOSTS; ++i)
		{
			GhostAI& ghostAI = ghostsAIs[i];
			Ghost& ghost = ghosts[i];

			if (!(ghostAI.WantsToLeavePen() || ghostAI.IsEnteringPen()) && gate.HasCollided(ghostBBoxes[i], edge))
			{
				Vec2D offset = gate.GetCollisionOffset(ghostBBoxes[i]);
				ghost.MoveBy(offset);
				ghost.Stop();
				ghostBBoxes[i] = ghost.GetBoundingBox();
			}
		}
	}

	for (const Tile& t : mTiles)
	{
		if (t.isTeleportTile)
		{
			AARectangle teleportTileAABB(t.position, t.width, static_cast<float>(mTileHeight));

			Tile* teleportToTile = GetTileForSymbol(t.teleportToSymbol);
			assert(teleportToTile);

			if (teleportToTile->isTeleportTile)
			{
				for (int pi = 0; pi < 2; ++pi)
				{
					if (alive[pi] && teleportTileAABB.Intersects(playerBBoxes[pi]))
					{
						players[pi]->MoveTo(teleportToTile->position + teleportToTile->offset);
						playerBBoxes[pi] = players[pi]->GetBoundingBox();
					}
				}

				for (size_t i = 0; i < ghosts.size(); ++i)
				{
					if (teleportTileAABB.Intersects(ghostBBoxes[i]))
					{
						ghosts[i].MoveTo(teleportToTile->position + teleportToTile->offset);
						ghostBBoxes[i] = ghosts[i].GetBoundingBox();
					}
				}
			}
		}
	}

	AARectangle eatingBBoxes[2] = { p1.GetEatingBoundingBox(), p2.GetEatingBoundingBox() };
	for (auto& pellet : mPellets)
	{
		if (!pellet.isEaten)
		{
			AARectangle pelletHitbox = pellet.isPowerPellet
				? AARectangle::Inset(pellet.mBBox, Vec2D{ 3.0f, 3.0f })
				: pellet.mBBox;

			for (int pi = 0; pi < 2; ++pi)
			{
				if (alive[pi] && eatingBBoxes[pi].Intersects(pelletHitbox))
				{
					pellet.isEaten = true;
					players[pi]->AteItem(pellet.score);

					mChompToggle = !mChompToggle;
					App::Singleton().GetSoundManager().PlaySound(mChompToggle ? "chomp_1" : "chomp_2", (SoundManager::MAX_VOLUME * 75) / 100);
					soundEventsOut |= 0x01;

					if (pellet.isPowerPellet)
					{
						p1.ResetGhostEatenMultiplier();
						p2.ResetGhostEatenMultiplier();
						for (auto& ghost : ghosts)
						{
							ghost.SetStateToVulnerable();
						}
					}
					break;
				}
			}
		}
	}

	if (ShouldSpawnBonusItem())
	{
		SpawnBonusItem();
	}

	if (mBonusItem.spawned && !mBonusItem.eaten)
	{
		mBonusItem.activeTimer += dt;
		AARectangle bonusHitbox = AARectangle::Inset(mBonusItem.bbox, Vec2D{ 6.0f, 6.0f });

		bool bonusEaten = false;
		for (int pi = 0; pi < 2; ++pi)
		{
			if (alive[pi] && eatingBBoxes[pi].Intersects(bonusHitbox))
			{
				mBonusItem.eaten = 1;
				mBonusItem.spawned = 0;
				mBonusItem.activeTimer = 0;
				mBonusItem.scoreDisplayTimer = BONUS_SCORE_DISPLAY_TIME;
				players[pi]->AteItem(mBonusItem.score);
				App::Singleton().GetSoundManager().PlaySound("eat_fruit");
				soundEventsOut |= 0x02;
				bonusEaten = true;
				break;
			}
		}

		if (!bonusEaten && mBonusItem.activeTimer >= mBonusItem.duration)
		{
			mBonusItem.spawned = 0;
			mBonusItem.activeTimer = 0;
		}
	}

	if (mBonusItem.scoreDisplayTimer > 0)
	{
		mBonusItem.scoreDisplayTimer = (mBonusItem.scoreDisplayTimer > dt)
			? (mBonusItem.scoreDisplayTimer - dt)
			: 0;
	}

	TickPowerPelletBlink(dt);
}

void PacmanLevel::TickPowerPelletBlink(uint32_t dt)
{
	mPowerPelletBlinkTimer += dt;
	if (mPowerPelletBlinkTimer >= POWER_PELLET_BLINK_INTERVAL)
	{
		mPowerPelletBlinkTimer -= POWER_PELLET_BLINK_INTERVAL;
		mPowerPelletVisible = !mPowerPelletVisible;
	}
}

void PacmanLevel::Draw(Screen& screen, bool flashWhite)
{
    const BMPImage& bgImage = flashWhite ? mBGImageFlash : mBGImage;
    Sprite bgSprite;
    bgSprite.width = bgImage.GetWidth();
    bgSprite.height = bgImage.GetHeight();

    screen.Draw(bgImage, bgSprite, Vec2D::Zero());

	for (const auto& pellet : mPellets)
	{
		if (!pellet.isEaten)
		{
			if (!pellet.isPowerPellet)
			{
				screen.Draw(pellet.mBBox, Color::White());
			}
			else if (mPowerPelletVisible)
			{
				Circle c(pellet.mBBox.GetCenterPoint(), pellet.mBBox.GetWidth() / 2.0f);
				screen.Draw(c, Color::White(), true, Color::White());
			}
		}
	}

	if (mBonusItem.spawned && !mBonusItem.eaten)
	{
		screen.Draw(*mnoptrSpriteSheet, mBonusItemSpriteName, mBonusItem.bbox.GetTopLeftPoint());
	}
	else if (mBonusItem.scoreDisplayTimer > 0)
	{
		const auto& font = App::Singleton().GetFont();
		std::string pointsStr = std::to_string(mBonusItem.score);
		Size pointsSize = font.GetSizeOf(pointsStr);
		Vec2D itemCenter = mBonusItem.bbox.GetCenterPoint();
		Vec2D textPos(
			itemCenter.GetX() - static_cast<float>(pointsSize.width) / 2.0f,
			itemCenter.GetY() - static_cast<float>(pointsSize.height) / 2.0f
		);

		float maxX = static_cast<float>(App::Singleton().Width() - pointsSize.width);
		if (textPos.GetX() < 0.0f)
		{
			textPos.SetX(0.0f);
		}
		else if (textPos.GetX() > maxX)
		{
			textPos.SetX(maxX);
		}

		screen.Draw(font, pointsStr, textPos, Color::Pink());
	}
}

bool PacmanLevel::CollidesWithWallsOrGate(const AARectangle& bbox) const
{
	BoundaryEdge edge;
	for (const auto& wall : mWalls)
	{
		if (wall.HasCollided(bbox, edge))
		{
			return true;
		}
	}

	for (const auto& gate : mGate)
	{
		if (gate.HasCollided(bbox, edge))
		{
			return true;
		}
	}

	return false;
}

bool PacmanLevel::WillCollide(const AARectangle& aBBox, PacmanMovement direction) const
{
	AARectangle bbox = aBBox;

	bbox.MoveBy(GetMovementVector(direction));

	return CollidesWithWallsOrGate(bbox);
}

bool PacmanLevel::WillCollide(const Ghost& ghost, const GhostAI& ghostAI, PacmanMovement direction) const
{
	AARectangle bbox = ghost.GetBoundingBox();

	bbox.MoveBy(GetMovementVector(direction));

	BoundaryEdge edge;
	for (const auto& wall : mWalls)
	{
		if (wall.HasCollided(bbox, edge))
		{
			return true;
		}
	}

	for (const auto& gate : mGate)
	{
		if (!(ghostAI.IsEnteringPen() || ghostAI.WantsToLeavePen()) && gate.HasCollided(bbox, edge))
		{
			return true;
		}
	}

	if (direction == PacmanMovement::UP
		&& ghost.GetMovementDirection() != PacmanMovement::UP
		&& ghost.IsAlive()
		&& !(ghostAI.IsEnteringPen() || ghostAI.WantsToLeavePen()))
	{
		for (const auto& noUpZone : mNoUpZones)
		{
			if (noUpZone.Intersects(bbox))
			{
				return true;
			}
		}
	}

	return false;
}

bool PacmanLevel::ShouldSpawnBonusItem() const
{
	if (mBonusItem.spawned || mBonusItem.spawnCount >= 2)
	{
		return false;
	}

	size_t threshold = (mBonusItem.spawnCount == 0) ? FIRST_BONUS_ITEM_PELLETS : SECOND_BONUS_ITEM_PELLETS;
	return NumPelletsEaten() >= threshold;
}

void PacmanLevel::SpawnBonusItem()
{
	mBonusItem.spawned = 1;
	mBonusItem.eaten = 0;
	mBonusItem.spawnCount++;
	mBonusItem.activeTimer = 0;

	std::uniform_int_distribution<uint32_t> distribution(BONUS_ITEM_MIN_DURATION, BONUS_ITEM_MAX_DURATION);
	mBonusItem.duration = distribution(mGenerator);
}

void PacmanLevel::ClearActiveBonusItem()
{
	mBonusItem.spawned = 0;
	mBonusItem.activeTimer = 0;
	mBonusItem.scoreDisplayTimer = 0;
	mPowerPelletBlinkTimer = 0;
	mPowerPelletVisible = true;
}

std::string PacmanLevel::GetBonusItemSpriteNameForLevel(int level) const
{
	for (const auto& properties : mBonusItemProperties)
	{
		if (level >= static_cast<int>(properties.begin) && level <= static_cast<int>(properties.end))
		{
			return properties.spriteName;
		}
	}

	return "";
}

bool PacmanLevel::IsSecondFruitLevel() const
{
	for (const auto& properties : mBonusItemProperties)
	{
		if (mCurrentLevel >= static_cast<int>(properties.begin) && mCurrentLevel <= static_cast<int>(properties.end))
		{
			return mCurrentLevel > static_cast<int>(properties.begin);
		}
	}

	return false;
}

void PacmanLevel::WritePelletMask(uint8_t outMask[31]) const
{
	for (int i = 0; i < 31; ++i)
	{
		outMask[i] = 0;
	}

	const size_t limit = std::min(mPellets.size(), static_cast<size_t>(31 * 8));
	for (size_t i = 0; i < limit; ++i)
	{
		if (mPellets[i].isEaten)
		{
			outMask[i / 8] |= static_cast<uint8_t>(1u << (i % 8));
		}
	}
}

void PacmanLevel::ApplyPelletMask(const uint8_t inMask[31])
{
	const size_t limit = std::min(mPellets.size(), static_cast<size_t>(31 * 8));
	for (size_t i = 0; i < limit; ++i)
	{
		mPellets[i].isEaten = ((inMask[i / 8] & (1u << (i % 8))) != 0) ? 1 : 0;
	}
}

void PacmanLevel::SetLevelForSync(int level)
{
	if (level != mCurrentLevel && level >= 1)
	{
		mCurrentLevel = level;
		GetBonusItemSpriteName(mBonusItemSpriteName, mBonusItem.score);
	}
}

void PacmanLevel::GetBonusItemSyncState(int& spawned, int& eaten, uint32_t& score, uint32_t& scoreDisplayTimer) const
{
	spawned = mBonusItem.spawned;
	eaten = mBonusItem.eaten;
	score = mBonusItem.score;
	scoreDisplayTimer = mBonusItem.scoreDisplayTimer;
}

void PacmanLevel::SyncBonusItemState(int spawned, int eaten, uint32_t score, uint32_t scoreDisplayTimer)
{
	mBonusItem.spawned = spawned;
	mBonusItem.eaten = eaten;
	mBonusItem.score = score;
	mBonusItem.scoreDisplayTimer = scoreDisplayTimer;
}

void PacmanLevel::GetBonusItemSpriteName(std::string& spriteName, uint32_t& score) const
{
	for (const auto& properties : mBonusItemProperties)
	{
		if (mCurrentLevel >= static_cast<int>(properties.begin) && mCurrentLevel <= static_cast<int>(properties.end))
		{
			spriteName = properties.spriteName;
			score = properties.score;
			return;
		}
	}
}

void PacmanLevel::ResetLevel()
{
	ResetPellets();

	mBonusItem.spawned = 0;
	mBonusItem.eaten = 0;
	mBonusItem.spawnCount = 0;
	mBonusItem.activeTimer = 0;
	mBonusItem.duration = 0;
	mBonusItem.scoreDisplayTimer = 0;
	mPowerPelletBlinkTimer = 0;
	mPowerPelletVisible = true;

	GetBonusItemSpriteName(mBonusItemSpriteName, mBonusItem.score);
}

bool PacmanLevel::IsLevelOver() const
{
	return HasEatenAllPellets();
}

void PacmanLevel::IncreaseLevel()
{
	mCurrentLevel++;

	if (mCurrentLevel > NUM_LEVLES)
	{
		mCurrentLevel = 1;
	}

	ResetLevel();
}

void PacmanLevel::ResetToFirstLevel()
{
	mCurrentLevel = 1;
	ResetLevel();
}

bool PacmanLevel::HasEatenAllPellets() const
{
	return NumPelletsEaten() >= mPellets.size() - 4; // 4 Super pellets
}

size_t PacmanLevel::NumPelletsEaten() const
{
	size_t numEaten = 0;

	for (const auto& pellet : mPellets)
	{
		if (!pellet.isPowerPellet && pellet.isEaten)
		{
			++numEaten;
		}
	}

	return numEaten;
}

size_t PacmanLevel::NumPelletsRemaining() const
{
	size_t remaining = 0;

	for (const auto& pellet : mPellets)
	{
		if (!pellet.isEaten)
		{
			++remaining;
		}
	}

	return remaining;
}

void PacmanLevel::ResetPellets()
{
	mPellets.clear();

	const uint32_t PELLET_SIZE = 2;
	const uint32_t PADDING = static_cast<uint32_t>(mTileHeight);

	uint32_t startingY = mLayoutOffset.GetY() + PADDING + mTileHeight - 1;
	uint32_t startingX = PADDING + 3;

	const uint32_t LEVEL_HEIGHT = mLayoutOffset.GetY() + 32 * mTileHeight;

	Pellet p;
	p.score = 10;

	uint32_t row = 0;

	for (uint32_t y = startingY; y < LEVEL_HEIGHT; y += PADDING, ++row)
	{
		for (uint32_t x = startingX, col = 0; x < App::Singleton().Width(); x += PADDING, ++col)
		{
			if (row == 0 || row == 22)
			{
				if (col == 0 || col == 25)
				{
					p.isPowerPellet = 1;
					p.score = 50;
					p.mBBox = AARectangle(Vec2D(x - 3, y - 3), mTileHeight, mTileHeight);
					mPellets.push_back(p);

					p.isPowerPellet = 0;
					p.score = 10;

					continue;
				}
			}

			AARectangle rect = AARectangle(Vec2D(x, y), PELLET_SIZE, PELLET_SIZE);

			bool found = false;

			for (const Excluder& wall : mWalls)
			{
				if (wall.GetAARectangle().Intersects(rect))
				{
					found = true;
					break;
				}
			}

			if (!found)
			{
				for (const Tile& excludedPelletTile : mExclusionTiles)
				{
					if (excludedPelletTile.excludePelletTile)
					{
						AARectangle tileAABB(excludedPelletTile.position, excludedPelletTile.width, mTileHeight);
						if (tileAABB.Intersects(rect))
						{
							found = true;
							break;
						}
					}
				}
			}

			if (!found)
			{
				p.mBBox = rect;
				mPellets.push_back(p);
			}
		}
	}
}

bool PacmanLevel::LoadLevel(const std::string& levelPath)
{
	FileCommandLoader fileLoader;

    std::string bgImageName;

	Command bgImageCommand;
	bgImageCommand.command = "bg_image";
	bgImageCommand.parseFunc = [this, &bgImageName](ParseFuncParams params)
	{
        bgImageName = FileCommandLoader::ReadString(params);
        bool loaded = mBGImage.Load(App::Singleton().GetBasePath() + std::string("res/") + bgImageName);

        assert(loaded && "Failed to laod the BG image");
        (void)loaded;
        mBGImageFlash = mBGImage;
        mBGImageFlash.ReplaceNonBlackPixels(Color::White());
	};
	fileLoader.AddCommand(bgImageCommand);

	Command tileWidthCommand;
	tileWidthCommand.command = "tile_width";
	tileWidthCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().width = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileWidthCommand);

	Command tileHeightCommand;
	tileHeightCommand.command = "tile_height";
	tileHeightCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTileHeight = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileHeightCommand);

	Command tileCommand;
	tileCommand.command = "tile";
	tileCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.push_back(Tile());
	};
	fileLoader.AddCommand(tileCommand);

	Command tileSymbolCommand;
	tileSymbolCommand.command = "tile_symbol";
	tileSymbolCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().symbol = FileCommandLoader::ReadChar(params);
	};
	fileLoader.AddCommand(tileSymbolCommand);

	Command tileCollisionCommand;
	tileCollisionCommand.command = "tile_collision";
	tileCollisionCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().collidable = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileCollisionCommand);

	Vec2D layoutOffset;
	Command layoutOffsetCommand;
	layoutOffsetCommand.command = "layout_offset";
	layoutOffsetCommand.parseFunc = [&layoutOffset, this](ParseFuncParams params)
	{
		mLayoutOffset = FileCommandLoader::ReadSize(params);
		layoutOffset = mLayoutOffset;
	};
	fileLoader.AddCommand(layoutOffsetCommand);

	Command tileIsTeleportTileCommand;
	tileIsTeleportTileCommand.command = "tile_is_teleport_tile";
	tileIsTeleportTileCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().isTeleportTile = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileIsTeleportTileCommand);

	Command tileToTeleportToCommand;
	tileToTeleportToCommand.command = "tile_teleport_to_symbol";
	tileToTeleportToCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().teleportToSymbol = FileCommandLoader::ReadChar(params);
	};
	fileLoader.AddCommand(tileToTeleportToCommand);

	Command tileOffsetCommand;
	tileOffsetCommand.command = "tile_offset";
	tileOffsetCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().offset = FileCommandLoader::ReadSize(params);
	};
	fileLoader.AddCommand(tileOffsetCommand);

	Command tileExcludePelletCommand;
	tileExcludePelletCommand.command = "tile_exclude_pellet";
	tileExcludePelletCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().excludePelletTile = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileExcludePelletCommand);

	Command titlePacmanSpawnPointCommand;
	titlePacmanSpawnPointCommand.command = "tile_pacman_spawn_point";
	titlePacmanSpawnPointCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().isPacmanSpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(titlePacmanSpawnPointCommand);

	Command titleItemSpawnPoint;
	titleItemSpawnPoint.command = "tile_item_spawn_point";
	titleItemSpawnPoint.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().isItemSpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(titleItemSpawnPoint);

	Command tileBlinkySpawnPointCommand;
	tileBlinkySpawnPointCommand.command = "tile_blinky_spawn_point";
	tileBlinkySpawnPointCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().blinkySpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileBlinkySpawnPointCommand);

	Command tilePinkySpawnPointCommand;
	tilePinkySpawnPointCommand.command = "tile_pinky_spawn_point";
	tilePinkySpawnPointCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().pinkySpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tilePinkySpawnPointCommand);

	Command tileInkySpawnPointCommand;
	tileInkySpawnPointCommand.command = "tile_inky_spawn_point";
	tileInkySpawnPointCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().inkySpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileInkySpawnPointCommand);

	Command tileClydeSpawnPointCommand;
	tileClydeSpawnPointCommand.command = "tile_clyde_spawn_point";
	tileClydeSpawnPointCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().clydeSpawnPoint = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileClydeSpawnPointCommand);

	Command tileGateCommand;
	tileGateCommand.command = "tile_is_gate";
	tileGateCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().isGate = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileGateCommand);

	Command tileNoUpCommand;
	tileNoUpCommand.command = "tile_no_up";
	tileNoUpCommand.parseFunc = [this](ParseFuncParams params)
	{
		mTiles.back().isNoUp = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(tileNoUpCommand);

	Command layoutCommand;
	layoutCommand.command = "layout";
	layoutCommand.commandType = COMMAND_MULTI_LINE;
	layoutCommand.parseFunc = [&layoutOffset, this](ParseFuncParams params)
	{
		int startingX = layoutOffset.GetX();

		for (size_t c = 0; c < params.line.length(); ++c)
		{
			Tile* tile = GetTileForSymbol(params.line[c]);
			if (tile)
			{
				tile->position = Vec2D(startingX, layoutOffset.GetY());
				if (tile->isGate > 0)
				{
					Excluder gate;

					gate.Init(AARectangle(Vec2D(startingX, layoutOffset.GetY()), tile->width, static_cast<int>(mTileHeight)));
					mGate.push_back(gate);

				}
				else if (tile->collidable > 0)
				{
					Excluder wall;
					wall.Init(AARectangle(Vec2D(startingX, layoutOffset.GetY()), tile->width, static_cast<int>(mTileHeight)));
					mWalls.push_back(wall);
				}
				if (tile->isPacmanSpawnPoint > 0)
				{
					mPacmanSpawnLocation = Vec2D(startingX + tile->offset.GetX(), layoutOffset.GetY() + tile->offset.GetY());
				}
				else if (tile->isItemSpawnPoint > 0)
				{
					mBonusItem.bbox = AARectangle(Vec2D(startingX + tile->offset.GetX(), layoutOffset.GetY() + tile->offset.GetY()), SPRITE_WIDTH, SPRITE_HEIGHT);
				}
				else if (tile->blinkySpawnPoint > 0)
				{
					mGhostsSpawnPoints[GhostName::BLINKY] = Vec2D(startingX + tile->offset.GetX()+1, layoutOffset.GetY() + tile->offset.GetY());
				}
				else if (tile->pinkySpawnPoint > 0)
				{
					mGhostsSpawnPoints[GhostName::PINKY] = Vec2D(startingX + tile->offset.GetX(), layoutOffset.GetY() + tile->offset.GetY());
				}
				else if (tile->inkySpawnPoint > 0)
				{
					mGhostsSpawnPoints[GhostName::INKY] = Vec2D(startingX + tile->offset.GetX()+1, layoutOffset.GetY() + tile->offset.GetY());
				}
				else if (tile->clydeSpawnPoint > 0)
				{
					mGhostsSpawnPoints[GhostName::CLYDE] = Vec2D(startingX + tile->offset.GetX(), layoutOffset.GetY() + tile->offset.GetY());
				}
				if (tile->excludePelletTile > 0)
				{
					mExclusionTiles.push_back(*tile);
				}
				if (tile->isNoUp > 0)
				{
					mNoUpZones.push_back(AARectangle(Vec2D(startingX, layoutOffset.GetY()), tile->width, static_cast<int>(mTileHeight)));
				}

				startingX += tile->width;
			}
		}
		layoutOffset += Vec2D(0, mTileHeight);
	};
	fileLoader.AddCommand(layoutCommand);

	Command bonusItemCommand;
	bonusItemCommand.command = "bonus_item";
	bonusItemCommand.parseFunc = [this](ParseFuncParams params)
	{
		BonusItemLevelProperties newProperty;
		mBonusItemProperties.push_back(newProperty);
	};
	fileLoader.AddCommand(bonusItemCommand);

	Command bonusItemSpriteNameCommand;
	bonusItemSpriteNameCommand.command = "bonus_item_sprite_name";
	bonusItemSpriteNameCommand.parseFunc = [this](ParseFuncParams params)
	{
		mBonusItemProperties.back().spriteName = FileCommandLoader::ReadString(params);
	};
	fileLoader.AddCommand(bonusItemSpriteNameCommand);

	Command bonusItemScoreCommand;
	bonusItemScoreCommand.command = "bonus_item_score";
	bonusItemScoreCommand.parseFunc = [this](ParseFuncParams params)
	{
		mBonusItemProperties.back().score = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(bonusItemScoreCommand);

	Command bonusItemBeginLevelCommand;
	bonusItemBeginLevelCommand.command = "bonus_item_begin_level";
	bonusItemBeginLevelCommand.parseFunc = [this](ParseFuncParams params)
	{
		mBonusItemProperties.back().begin = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(bonusItemBeginLevelCommand);

	Command bonusItemEndLevelCommand;
	bonusItemEndLevelCommand.command = "bonus_item_end_level";
	bonusItemEndLevelCommand.parseFunc = [this](ParseFuncParams params)
	{
		mBonusItemProperties.back().end = FileCommandLoader::ReadInt(params);
	};
	fileLoader.AddCommand(bonusItemEndLevelCommand);

	return fileLoader.LoadFile(levelPath);
}

PacmanLevel::Tile* PacmanLevel::GetTileForSymbol(char symbol)
{
	for (size_t i = 0; i < mTiles.size(); ++i)
	{
		if (mTiles[i].symbol == symbol)
		{
			return &mTiles[i];
		}
	}

	return nullptr;
}
