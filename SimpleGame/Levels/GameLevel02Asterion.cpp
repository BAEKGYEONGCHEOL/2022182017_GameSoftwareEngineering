#include "stdafx.h"
#include "../Game.h"
#include <algorithm>
#include <cmath>
#include <random>

void Game::GenerateAsterion()
{
	m_VoidAssaultClusterRatio = 0.25f;
	m_LevelVoidPopulationLimits = VoidPopulationLimits::PerKind(216, 108, 54);
	m_Player = {-52.0f, -57.0f};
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
		m_StoryDocuments.push_back({records[i], i, false});
	const WorldPoint encounters[] = {{-24.0f, 0.0f}, {0.0f, -55.0f}, {56.0f, 0.0f},
		{0.0f, 31.0f}, {80.0f, 32.0f}, {-80.0f, -30.0f}, {28.0f, 80.0f}, {0.0f, 72.0f}};
	for (int i = 0; i < 8; ++i)
	{
		const WorldPoint point = encounters[i];
		m_Enemies.push_back({point, 3,
			true, 0.0f, point, static_cast<float>(i), {1.0f, 0.0f}, false});
	}
	const WorldPoint clusterSites[] = {{-80.0f, -36.0f}, {0.0f, -75.0f},
		{80.0f, -30.0f}, {-80.0f, 40.0f}, {46.0f, 80.0f}, {80.0f, 49.0f},
		{-160.0f, -120.0f}, {-80.0f, -120.0f}, {40.0f, -160.0f},
		{-280.0f, -200.0f}, {-280.0f, 40.0f}, {-280.0f, 200.0f},
		{-120.0f, -280.0f}, {120.0f, -280.0f}, {200.0f, -120.0f},
		{280.0f, 120.0f}, {120.0f, 280.0f}, {-120.0f, 200.0f}};
	std::uniform_real_distribution<float> angle(0.0f, 6.2831853f);
	std::uniform_real_distribution<float> distance(5.5f, 8.0f);
	int clusterIndex = 0;
	for (const WorldPoint& site : clusterSites)
	{
		const int size = 2 + clusterIndex++ % 2;
		auto clear = [&](WorldPoint point, float radius) {
			const auto withinSpacing = [&](const auto& actor) {
				const float dx = actor.position.x - point.x;
				const float dy = actor.position.y - point.y;
				return dx * dx + dy * dy < 16.0f;
			};
			return IsFirstLevelAreaWalkable(point.x, point.y, radius) &&
				std::none_of(m_StoryDocuments.begin(), m_StoryDocuments.end(), withinSpacing) &&
				std::none_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), withinSpacing) &&
				std::none_of(m_Enemies.begin(), m_Enemies.end(), withinSpacing) &&
				std::none_of(m_VoidPortals.begin(), m_VoidPortals.end(), withinSpacing);
		};
		for (int attempt = 0; attempt < 64; ++attempt)
		{
			const WorldPoint center = attempt == 0 ? site : WorldPoint{
				site.x + jitter(random) * 2.0f, site.y + jitter(random) * 2.0f};
			if (!clear(center, 3.0f))
				continue;
			WorldPoint satellites[2];
			int found = 0;
			for (int sample = 0; sample < 32 && found < 2; ++sample)
			{
				const float direction = angle(random);
				const float radius = distance(random);
				const WorldPoint point = {center.x + std::cos(direction) * radius,
					center.y + std::sin(direction) * radius};
				if (!clear(point, 2.5f) || (found == 1 &&
					std::hypot(point.x - satellites[0].x, point.y - satellites[0].y) < 4.0f))
					continue;
				satellites[found++] = point;
			}
			if (found != 2)
				continue;
			m_VoidPortals.emplace_back(center, size, size * 8, 12.0f, m_ModelLibrary);
			m_VoidPortals.back().clusterId = clusterIndex;
			for (const WorldPoint& point : satellites)
			{
				m_VoidPortals.emplace_back(point, 1, 8, 12.0f, m_ModelLibrary);
				m_VoidPortals.back().clusterId = clusterIndex;
			}
			break;
		}
	}

	for (const WorldPoint& record : records)
		StoryCorpsePlacement::Place(*this, {record.x + 2.0f, record.y}, {1.0f, -1.0f}, 0);

	// Spread the remaining casualties along separate stretches of the city roads.
	for (int road = -160; road <= 80; road += 80)
		for (int segment = 0; segment < 7; ++segment)
		{
			const float along = -190.0f + segment * 53.0f + jitter(random);
			const float shoulder = segment % 2 == 0 ? -3.0f : 3.0f;
			StoryCorpsePlacement::Place(*this, {road + shoulder, along}, {0.5f, 1.0f}, 1);
			StoryCorpsePlacement::Place(*this, {along + 14.0f, road - shoulder}, {-1.0f, 0.5f}, 5);
		}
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
