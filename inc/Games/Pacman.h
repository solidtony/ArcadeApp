#pragma once

#include <string>

#include "Actor.h"

class Screen;
class SpriteSheet;

class Pacman : public Actor
{
public:
	virtual void Init(const SpriteSheet& spriteSheet, const std::string& animationPath, const Vec2D& initialPos, uint32_t movementSpeed, bool updateSpriteOnMovement);
	virtual void Update(uint32_t dt) override;
	virtual void SetMovementDirection(PacmanMovement movementDir) override;

	void ResetToFirstAnimation();
	void ResetToDirection(PacmanMovement direction);
	void EatenByGhost();
	void ResetScore();
	void AteItem(uint32_t value);
	uint32_t AteGhost(uint32_t value);

	void StartCornerTurn(PacmanMovement newDirection, const Vec2D& alignStep, int steps);
	inline bool IsCornering() const { return mIsCornering; }
	virtual void Stop() override;

	inline void ResetGhostEatenMultiplier() { mGhostMultiplier = 1; }
	inline int32_t Score() const { return mScore; }
	inline void SetScore(uint32_t score) { mScore = score; }


private:
	void AddToScore(uint32_t value);
	void ResetCornering();

	uint32_t mScore = 0;
	uint32_t mGhostMultiplier = 1;
	bool mIsDying = false; // death animation
	bool mIsCornering = false;
	Vec2D mCornerAlignStep = Vec2D::Zero();
	int mCornerStepsRemaining = 0;
};
