#include "Games/Pacman.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "Utils/Utils.h"

void Pacman::Init(const SpriteSheet& spriteSheet, const std::string& animationPath, const Vec2D& initialPos, uint32_t movementSpeed, bool updateSpriteOnMovement)
{
	Actor::Init(spriteSheet, animationPath, initialPos, movementSpeed, false);

	ResetToFirstAnimation();
	ResetScore();
	mIsDying = false;
	ResetCornering();
	ResetGhostEatenMultiplier();
}

void Pacman::Update(uint32_t dt)
{
	if (mIsDying)
	{
		mSprite.Update(dt);
		mIsDying = !IsFinishedAnimation();
		return;
	}

	if (mIsCornering)
	{
		Vec2D prevPos = Position();
		Actor::Update(dt);
		Vec2D newPos = Position();

		int moved = static_cast<int>(fabsf(newPos.GetX() - prevPos.GetX()) + fabsf(newPos.GetY() - prevPos.GetY()));
		if (moved > 0)
		{
			int alignSteps = std::min(moved, mCornerStepsRemaining);
			MoveBy(mCornerAlignStep * static_cast<float>(alignSteps));
			mCornerStepsRemaining -= alignSteps;

			if (mCornerStepsRemaining <= 0)
			{
				ResetCornering();
			}
		}
		return;
	}

	Actor::Update(dt); // base class update
}

void Pacman::StartCornerTurn(PacmanMovement newDirection, const Vec2D& alignStep, int steps)
{
	SetMovementDirection(newDirection);
	mIsCornering = true;
	mCornerAlignStep = alignStep;
	mCornerStepsRemaining = steps;
}

void Pacman::Stop()
{
	ResetCornering();
	Actor::Stop();
}

void Pacman::ResetCornering()
{
	mIsCornering = false;
	mCornerAlignStep = Vec2D::Zero();
	mCornerStepsRemaining = 0;
}

void Pacman::SetMovementDirection(PacmanMovement movementDir)
{
	PacmanMovement currentDirection = GetMovementDirection();
	if (movementDir == PacmanMovement::LEFT && currentDirection != PacmanMovement::LEFT)
	{
		SetAnimation("move_left", true);
		ResetDelta();
	}
	else if (movementDir == PacmanMovement::RIGHT && currentDirection != PacmanMovement::RIGHT)
	{
		SetAnimation("move_right", true);
		ResetDelta();
	}
	else if (movementDir == PacmanMovement::DOWN && currentDirection != PacmanMovement::DOWN)
	{
		SetAnimation("move_down", true);
		ResetDelta();
	}
	else if (movementDir == PacmanMovement::UP && currentDirection != PacmanMovement::UP)
	{
		SetAnimation("move_up", true);
		ResetDelta();
	}

	Actor::SetMovementDirection(movementDir);
}

void Pacman::ResetToFirstAnimation()
{
	SetAnimation("move_left", true);
	Stop();
}

void Pacman::ResetToDirection(PacmanMovement direction)
{
	if (direction == PacmanMovement::RIGHT)
	{
		SetAnimation("move_right", true);
	}
	else if (direction == PacmanMovement::UP)
	{
		SetAnimation("move_up", true);
	}
	else if (direction == PacmanMovement::DOWN)
	{
		SetAnimation("move_down", true);
	}
	else
	{
		SetAnimation("move_left", true);
	}
	Stop();
}

void Pacman::EatenByGhost()
{
	ResetCornering();
	SetAnimation("death", false);
	mIsDying = true;
	ResetGhostEatenMultiplier();
}

void Pacman::ResetScore()
{
	mScore = 0;
}

void Pacman::AteItem(uint32_t value)
{
	AddToScore(value);
}

uint32_t Pacman::AteGhost(uint32_t value)
{
	uint32_t points = value * mGhostMultiplier;
	AddToScore(points);
	mGhostMultiplier *= 2;
	return points;
}

void Pacman::AddToScore(uint32_t value)
{
	mScore += value;
}