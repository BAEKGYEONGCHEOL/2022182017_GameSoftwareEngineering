#include "stdafx.h"
#include "../Game.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace
{
float Length(float x, float y)
{
	return std::sqrt(x * x + y * y);
}
} // namespace
void Game::UpdateOnFoot(float deltaSeconds)
{
	UpdateGroundCharacters(deltaSeconds);
}

bool Game::CanMoveTo(float x, float y, float radius) const
{
	if (!IsTutorialAreaWalkable(x, y, radius))
		return false;
	for (size_t i = 0; i < m_Obstacles.size(); ++i)
	{
		const Obstacle obstacle = BuildObstacleCollision(m_Obstacles[i]);
		if (OverlapsObstacle(x, y, radius, obstacle))
			return false;
	}
	return !IsBlockedByInteriorFixture(x, y, radius, false);
}

bool Game::IsTutorialAreaWalkable(float x, float y, float radius) const
{
	const float diagonal = radius * 0.70710678f;
	const float sampleOffsets[9][2] = {{0.0f, 0.0f},
		{radius, 0.0f},
		{-radius, 0.0f},
		{0.0f, radius},
		{0.0f, -radius},
		{diagonal, diagonal},
		{diagonal, -diagonal},
		{-diagonal, diagonal},
		{-diagonal, -diagonal}};
	for (int sample = 0; sample < 9; ++sample)
	{
		// Match the movement boundary to the rendered ground tiles.
		const float sampleX = x + sampleOffsets[sample][0];
		const float sampleY = y + sampleOffsets[sample][1];
		const float tileCenterX = std::floor(sampleX + 0.5f);
		const float tileCenterY = std::floor(sampleY + 0.5f);
		if (!IsTutorialFloor(tileCenterX, tileCenterY))
			return false;
	}
	return true;
}

bool Game::IsTutorialFloor(float x, float y) const
{
	return x >= -34.0f && x <= 22.0f && y >= -34.0f && y <= 22.0f;
}
