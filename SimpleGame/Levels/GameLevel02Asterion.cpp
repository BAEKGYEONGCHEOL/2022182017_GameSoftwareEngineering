#include "stdafx.h"
#include "../Game.h"
#include <algorithm>
#include <cmath>
#include <random>

void Game::GenerateAsterion()
{
	m_FirstLevelSize = 720;
	const int half = m_FirstLevelSize / 2;
	m_FirstLevelTiles.resize(m_FirstLevelSize * m_FirstLevelSize);
	for (int y = -half; y < half; ++y)
		for (int x = -half; x < half; ++x)
			m_FirstLevelTiles[(y + half) * m_FirstLevelSize + x + half] =
				std::abs(x % 80) <= 5 || std::abs(y % 80) <= 5 ? 3 :
				x >= -240 && x < 160 && y >= -240 && y < 160 ? 2 : 1;

	const char* ruins[] = {"CITY_01_TerraceHousing_Collapsed", "CITY_02_RoundClinic_Collapsed",
		"CITY_03_SkybridgeOffices_Collapsed", "CITY_05_CommsTower_Collapsed"};
	std::mt19937 random(m_LevelSeed ^ 0xA57E210u);
	std::uniform_int_distribution<int> variant(0, 3);
	std::uniform_int_distribution<int> jitter(-3, 3);
	for (int y = -240; y < 160; y += 80)
		for (int x = -240; x < 160; x += 80)
			for (int row = 0; row < 3; ++row)
				for (int column = 0; column < 3; ++column)
				{
					const WorldPoint point = {x + 19.0f + column * 20.0f + jitter(random),
						y + 21.0f + row * 20.0f + jitter(random)};
					if (point.x > -70.0f && point.x < -42.0f && point.y > -70.0f && point.y < -45.0f)
						continue;
					m_LevelInteriorProps.push_back({point, ruins[variant(random)], 20.0f, 0.0f, 2.0f, 2.0f});
				}
	CacheBuildingCollisions(m_LevelInteriorProps);
	const auto byRow = [](const InteriorPropPlacement& a, const InteriorPropPlacement& b) {
		return a.position.y < b.position.y;
	};
	std::stable_sort(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(), byRow);
	std::vector<InteriorPropPlacement> trees;
	for (int y = -half + 8; y < half; y += 8)
		for (int x = -half + 8; x < half; x += 8)
		{
			const WorldPoint point = {static_cast<float>(x + jitter(random)), static_cast<float>(y + jitter(random))};
			if (variant(random) == 0 && std::abs(x % 80) > 10 && std::abs(y % 80) > 10 &&
				IsFirstLevelAreaWalkable(point.x, point.y, 1.5f))
				trees.push_back({point, "TREE_04_OpenCrown_Dead", 16.0f, 0.0f, 0.26f, 0.26f});
		}
	m_LevelInteriorProps.insert(m_LevelInteriorProps.end(), trees.begin(), trees.end());
	std::stable_sort(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(), byRow);
	const WorldPoint records[] = {{-40.0f, 0.0f}, {0.0f, -34.0f}, {35.0f, 0.0f}, {0.0f, 58.0f}};
	for (int i = 0; i < AsterionRecordCount; ++i)
	{
		m_StoryDocuments.push_back({records[i], i, false});
		const WorldPoint body = {records[i].x + 2.0f, records[i].y};
		m_LevelSurvivors.push_back({body, i, false, 0, 0.0f, 0.0f, 0.0f, 0.0f,
			body, false, false, {1.0f, 0.0f}, -1});
	}
	const WorldPoint encounters[] = {{-24.0f, 0.0f}, {0.0f, -55.0f}, {56.0f, 0.0f},
		{0.0f, 31.0f}, {80.0f, 32.0f}, {-80.0f, -30.0f}, {28.0f, 80.0f}, {0.0f, 72.0f}};
	for (int i = 0; i < 8; ++i)
	{
		const VoidKind kind = i % 3 == 0 ? VoidKind::Heavy : i % 3 == 1 ? VoidKind::Ranged : VoidKind::Quadruped;
		const WorldPoint point = encounters[i];
		m_Enemies.push_back({point, kind == VoidKind::Heavy ? 10 : kind == VoidKind::Ranged ? 5 : 3,
			true, 0.0f, point, static_cast<float>(i), {1.0f, 0.0f}, false});
		m_Enemies.back().kind = kind;
	}
	for (const WorldPoint& point : {WorldPoint{-62.0f, 0.0f}, WorldPoint{80.0f, -30.0f}, WorldPoint{46.0f, 80.0f}})
		m_VoidPortals.emplace_back(point, 2, 16, 12.0f, m_ModelLibrary);
}

ShipLevelProfile Game::Level02AsterionProfile() const
{
	return {3,
		"asterion",
		L"잠식된 거대 행성 아스테리온",
		{-950.0f, 2700.0f},
		17,
		20,
		49,
		49,
		"remote_distress",
		"quarantine_silence",
		79,
		61,
		46};
}
