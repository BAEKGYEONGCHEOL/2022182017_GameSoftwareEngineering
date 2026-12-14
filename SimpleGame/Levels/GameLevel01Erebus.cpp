#include "stdafx.h"
#include "../Game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>
#include <random>
#include <sstream>

namespace
{
const WorldPoint FirstLevelWeaponPosition = {-1.5f, 0.0f};
constexpr float ErebusReinforcementInterval = 30.0f;

enum SurvivorPattern
{
	SurvivorFrozen,
	SurvivorTrembling,
	SurvivorHiding,
	SurvivorSearching,
	SurvivorMedic,
	SurvivorGuard,
	SurvivorMechanic,
	SurvivorSignalAnalyst,
	SurvivorDeserter,
	SurvivorFanatic
};

float Length(float x, float y)
{
	return std::sqrt(x * x + y * y);
}

std::wstring SurvivorDialogue(const LevelSurvivor& survivor)
{
	if (survivor.confused)
	{
		return survivor.talked
			? L"무장 생존자: 방금 누구를 겨눈 거지... 헬멧 표식이 전부 적으로 보여요."
			: L"무장 생존자: 더 가까이 오지 마! 공허종이 사람 목소리를 흉내 낸다고 했어!";
	}

	switch (survivor.pattern)
	{
		case SurvivorFrozen:
			return survivor.talked ? L"충격 생존자: 문이 닫히는 소리만 계속 들립니다."
								   : L"충격 생존자: 명령을 기다렸는데 아무도 돌아오지 않았습니다.";
		case SurvivorTrembling:
			return survivor.talked ? L"난민: 총을 내리면 떨림이 조금 멎을 것 같아요."
								   : L"난민: 제발 먼저 쏘지 마세요. 누가 사람인지 구분이 안 돼요.";
		case SurvivorHiding:
			return survivor.talked ? L"승무원: 환풍구를 따라가면 봉쇄 구역을 피할 수 있어요."
								   : L"승무원: 전투보다 검문이 무서워 숨어 있었습니다.";
		case SurvivorSearching:
			return survivor.talked ? L"난민 한: 구조선이 오면 아이들부터 태워 주세요."
								   : L"난민 한: 안전 방송을 믿고 가족과 다른 갑판으로 갈라졌습니다.";
		case SurvivorMedic:
			return survivor.talked ? L"의무관 일리안: 시체는 어느 종족이 먼저 쐈는지 말해 주지 않아요."
								   : L"의무관 일리안: 감염 공포가 탄환보다 많은 사람을 죽였습니다.";
		case SurvivorGuard:
			return survivor.talked ? L"경비대원 미라: 이제 명령보다 눈앞의 생존자를 확인하겠습니다."
								   : L"경비대원 미라: 격벽을 닫으라는 명령을 따랐습니다. 사람들이 안에 있었는데...";
		case SurvivorMechanic:
			return survivor.talked ? L"정비기사 준: 동력실 우회 통로는 아직 살아 있습니다."
								   : L"정비기사 준: 공허종은 비무장 작업자를 지나쳤습니다. 이유는 모르겠어요.";
		case SurvivorSignalAnalyst:
			return survivor.talked ? L"통신 분석관: 구조 요청과 공격 명령이 같은 주파수에 섞여 있어요."
								   : L"통신 분석관: 지휘부가 공허종 신호에서 공포 반응을 지웠습니다.";
		case SurvivorDeserter:
			return survivor.talked ? L"탈영병: 살아남으면 제가 버린 사람들의 이름을 기록해 주세요."
								   : L"탈영병: 아군이 민간인을 쏘는 걸 보고 총을 들고 도망쳤습니다.";
		default:
			return survivor.talked ? L"귀환교도: 공유와 강제 결합은 다릅니다. 그 경계를 잊지 마세요."
								   : L"귀환교도: 공허종의 기억 속에서도 두려움이 들렸습니다. 괴물도 두려워합니다.";
	}
}
} // namespace
void Game::UpdateFirstLevel(float deltaSeconds)
{
	if (m_CurrentShip == 1 && !PurificationComplete())
		UpdateErebusReinforcements(deltaSeconds);
	UpdateGroundCharacters(deltaSeconds);
}

void Game::UpdateErebusReinforcements(float deltaSeconds)
{
	constexpr int FriendlyDeploymentLimit = 24;
	constexpr int HostileDeploymentLimit = 40;
	constexpr int ActiveLimit = 20;
	constexpr int BuildingsPerWave = 5;
	m_ErebusReinforcementTimer -= deltaSeconds;
	if (m_ErebusReinforcementTimer > 0.0f)
		return;
	m_ErebusReinforcementTimer = ErebusReinforcementInterval;

	const auto active = std::count_if(m_LevelSurvivors.begin(), m_LevelSurvivors.end(),
		[](const LevelSurvivor& npc) { return npc.erebusReinforcement && npc.health > 0.0f; });
	int available = ActiveLimit - static_cast<int>(active);
	if (available < 2 || m_ErebusReinforcementSites.empty())
		return;

	std::mt19937 random(m_LevelSeed + static_cast<unsigned int>(m_ErebusReinforcementRoll++));
	std::uniform_int_distribution<int> hostilityRoll(1, 20);
	std::shuffle(m_ErebusReinforcementSites.begin(), m_ErebusReinforcementSites.end(), random);
	int buildingsUsed = 0;
	for (const ErebusReinforcementSite& site : m_ErebusReinforcementSites)
	{
		if (available < 2 || buildingsUsed == BuildingsPerWave)
			break;

		auto isFree = [&](WorldPoint point) {
			auto overlaps = [&](const auto& actor) {
				return actor.health > 0 &&
					Length(point.x - actor.position.x, point.y - actor.position.y) < 1.0f;
			};
			return Length(point.x - m_Player.x, point.y - m_Player.y) >= 2.0f &&
				std::none_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), overlaps) &&
				std::none_of(m_Enemies.begin(), m_Enemies.end(), overlaps);
		};
		if (!isFree(site.positions[0]) || !isFree(site.positions[1]))
			continue;

		const bool hostile = hostilityRoll(random) <= m_CampaignInfamyKills;
		int& deployed = hostile ? m_ErebusHostileReinforcementsDeployed : m_ErebusReinforcementsDeployed;
		const int deploymentLimit = hostile ? HostileDeploymentLimit : FriendlyDeploymentLimit;
		if (deployed + 2 > deploymentLimit)
			continue;

		for (const WorldPoint& point : site.positions)
		{
			const int id = static_cast<int>(m_LevelSurvivors.size());
			m_LevelSurvivors.push_back({point, id, false, SurvivorGuard, 3.0f, 0.0f,
				0.0f, 0.0f, point, true, hostile, {1.0f, 0.0f}, -1});
			m_LevelSurvivors.back().erebusReinforcement = true;
		}
		deployed += 2;
		available -= 2;
		++buildingsUsed;
	}
}

void Game::GenerateFirstLevel()
{
	m_VoidAssaultClusterRatio = 0.25f;
	m_LevelVoidGatheringRules = {4, 12.0f, 4.0f};
	// Halve each axis of the original 1440-tile map without rescaling props.
	m_FirstLevelSize = 720;
	const int half = m_FirstLevelSize / 2;
	constexpr int DistrictMin = -240;
	constexpr int DistrictMax = 160;
	m_FirstLevelTiles.resize(m_FirstLevelSize * m_FirstLevelSize);
	m_FirstLevelFloorVisuals.clear();
	m_FirstLevelWallVisuals.clear();
	m_LevelInteriorProps.clear();
	m_LevelSurvivors.clear();
	m_Enemies.clear();
	m_VoidPortals.clear();
	m_NextVoidPortal = 0;
	m_StoryDocuments.clear();
	m_ErebusReinforcementSites.clear();
	m_ErebusReinforcementTimer = ErebusReinforcementInterval;
	m_ErebusReinforcementsDeployed = 0;
	m_ErebusHostileReinforcementsDeployed = 0;
	m_ErebusReinforcementRoll = 0;
	m_Projectiles.clear();
	m_ExperienceOrbs.clear();
	m_Player = {-52.0f, -57.0f};

	for (int y = -half; y < half; ++y)
		for (int x = -half; x < half; ++x)
		{
			const bool road = std::abs(x % 80) <= 5 || std::abs(y % 80) <= 5;
			const bool ruinedDistrict = x >= DistrictMin && x < DistrictMax &&
				y >= DistrictMin && y < DistrictMax;
			m_FirstLevelTiles[(y + half) * m_FirstLevelSize + x + half] =
				road ? 3 : ruinedDistrict ? 2 : 1;
		}

	const char* buildings[] = {"CITY_01_TerraceHousing_Unpowered",
		"CITY_02_RoundClinic_Collapsed", "CITY_03_SkybridgeOffices_Burning",
		"CITY_04_PowerPlant_Unpowered", "CITY_05_CommsTower_Collapsed"};
	const char* trees[] = {"TREE_01_Umbrella_Living", "TREE_02_Columnar_Dead",
		"TREE_03_RoundCrown_Living", "TREE_04_OpenCrown_Dead", "TREE_05_Weeping_Living"};
	std::mt19937 random(m_LevelSeed);
	std::uniform_int_distribution<int> variant(0, 4);
	std::uniform_int_distribution<int> jitter(-3, 3);
	for (int y = DistrictMin; y < DistrictMax; y += 80)
		for (int x = DistrictMin; x < DistrictMax; x += 80)
		{
			for (int row = 0; row < 3; ++row)
				for (int column = 0; column < 3; ++column)
				{
					const WorldPoint position = {x + 19.0f + column * 20.0f + jitter(random),
						y + 21.0f + row * 20.0f + jitter(random)};
					if (Length(position.x - m_Player.x, position.y - m_Player.y) < 10.0f)
						continue;
					const int buildingType = variant(random);
					m_LevelInteriorProps.push_back({
						position,
						buildings[buildingType], 20.0f, 0.0f, 2.0f, 2.0f});
				}
		}

	// One planting candidate per 4×4 cell. Keep a clear route around each trunk.
	std::bernoulli_distribution plantTree(0.40);
	std::uniform_real_distribution<float> treeOffset(-1.5f, 1.5f);
	std::vector<Obstacle> buildingFootprints;
	CacheBuildingCollisions(m_LevelInteriorProps);
	for (const auto& building : m_LevelInteriorProps)
		buildingFootprints.push_back(building.collision);
	for (int y = -half + 2; y < half; y += 4)
		for (int x = -half + 2; x < half; x += 4)
		{
			if (!plantTree(random))
				continue;
			const char* mesh = trees[variant(random)];
			const Obstacle crown = BuildMeshCollision(0.0f, 0.0f, mesh, 16.0f, 0.0f, 2.0f, 2.0f);
			for (int attempt = 0; attempt < 4; ++attempt)
			{
				const WorldPoint point = {x + treeOffset(random), y + treeOffset(random)};
				const float roadX = std::fabs(std::remainder(point.x, 80.0f));
				const float roadY = std::fabs(std::remainder(point.y, 80.0f));
				if (roadX <= 5.5f + crown.halfWidth || roadY <= 5.5f + crown.halfHeight ||
					Length(point.x - m_Player.x, point.y - m_Player.y) < 6.0f)
					continue;
				const bool overlapsBuilding = std::any_of(buildingFootprints.begin(),
					buildingFootprints.end(), [&](const Obstacle& building) {
						return std::fabs(point.x - building.x) <= building.halfWidth + crown.halfWidth &&
							std::fabs(point.y - building.y) <= building.halfHeight + crown.halfHeight;
					});
				if (overlapsBuilding)
					continue;
				m_LevelInteriorProps.push_back({point, mesh, 16.0f, 0.0f, 0.26f, 0.26f});
				break;
			}
		}
	std::stable_sort(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(),
		[](const InteriorPropPlacement& a, const InteriorPropPlacement& b) {
			return a.position.y < b.position.y;
		});
	for (const Obstacle& building : buildingFootprints)
	{
		if (std::fabs(building.x) > 150.0f || std::fabs(building.y) > 170.0f)
			continue;
		const float frontX = building.x + building.halfWidth + 1.0f;
		const float frontY = building.y + building.halfHeight + 1.0f;
		const ErebusReinforcementSite exits[] = {
			{{{frontX, building.y - 0.75f}, {frontX, building.y + 0.75f}}},
			{{{building.x - 0.75f, frontY}, {building.x + 0.75f, frontY}}}
		};
		for (const ErebusReinforcementSite& exit : exits)
			if (IsFirstLevelAreaWalkable(exit.positions[0].x, exit.positions[0].y, 0.5f) &&
				IsFirstLevelAreaWalkable(exit.positions[1].x, exit.positions[1].y, 0.5f))
			{
				m_ErebusReinforcementSites.push_back(exit);
				break;
			}
	}
	std::vector<WorldPoint> occupied = {m_Player, {-57.0f, -57.0f}};
	auto canPlace = [&](WorldPoint point, float clearance)
	{
		return IsFirstLevelAreaWalkable(point.x, point.y, clearance) &&
			std::none_of(occupied.begin(), occupied.end(), [&](const WorldPoint& other) {
				return Length(point.x - other.x, point.y - other.y) < 4.0f;
			});
	};
	auto place = [&](WorldPoint preferred, float clearance, const auto& add)
	{
		for (int ring = 0; ring <= 24; ++ring)
			for (int y = -ring; y <= ring; ++y)
				for (int x = -ring; x <= ring; ++x)
				{
					if (std::max(std::abs(x), std::abs(y)) != ring)
						continue;
					const WorldPoint point = {preferred.x + x, preferred.y + y};
					if (!canPlace(point, clearance))
						continue;
					if (!add(point))
						continue;
					occupied.push_back(point);
					return;
				}
	};
	auto addPortal = [&](WorldPoint point, int size)
	{
		const float initialDelay = 12.0f - size + m_VoidPortals.size() % 12;
		m_VoidPortals.emplace_back(point, size, initialDelay, m_ModelLibrary);
	};
	const WorldPoint clusterSites[] = {{-80.0f, -40.0f}, {0.0f, -40.0f},
		{80.0f, -40.0f}, {-80.0f, 40.0f}, {0.0f, 40.0f}, {80.0f, 40.0f},
		{-280.0f, -120.0f}, {-280.0f, 40.0f}, {-120.0f, -280.0f},
		{40.0f, -280.0f}, {200.0f, -120.0f}, {200.0f, 40.0f},
		{-120.0f, 200.0f}, {40.0f, 200.0f}};
	auto isGrass = [&](WorldPoint point) {
		const int x = static_cast<int>(std::floor(point.x + 0.5f)) + half;
		const int y = static_cast<int>(std::floor(point.y + 0.5f)) + half;
		return x >= 0 && x < m_FirstLevelSize && y >= 0 && y < m_FirstLevelSize &&
			m_FirstLevelTiles[y * m_FirstLevelSize + x] == 1;
	};
	std::uniform_real_distribution<float> clusterAngle(0.0f, 6.2831853f);
	std::uniform_real_distribution<float> satelliteDistance(5.5f, 8.0f);
	int clusterIndex = 0;
	for (const WorldPoint& site : clusterSites)
	{
		const int size = 2 + clusterIndex++ % 2;
		const bool outskirts = isGrass(site);
		WorldPoint satelliteOffsets[24];
		for (WorldPoint& offset : satelliteOffsets)
		{
			const float angle = clusterAngle(random);
			const float radius = satelliteDistance(random);
			offset = {std::cos(angle) * radius, std::sin(angle) * radius};
		}
		place(site, 3.0f, [&](WorldPoint center) {
			if (outskirts && !isGrass(center))
				return false;
			for (const VoidPortal& portal : m_VoidPortals)
				if (portal.size > 1 && Length(center.x - portal.position.x,
						center.y - portal.position.y) < 24.0f)
					return false;

			WorldPoint satellites[2];
			int found = 0;
			for (const WorldPoint& offset : satelliteOffsets)
			{
				const WorldPoint point = {center.x + offset.x, center.y + offset.y};
				if ((outskirts && !isGrass(point)) || !canPlace(point, 1.0f) ||
					(found == 1 && Length(point.x - satellites[0].x, point.y - satellites[0].y) < 4.0f))
					continue;
				satellites[found++] = point;
				if (found == 2)
					break;
			}
			if (found < 2)
				return false;

			addPortal(center, size);
			m_VoidPortals.back().clusterId = clusterIndex;
			for (const WorldPoint& point : satellites)
			{
				addPortal(point, 1);
				m_VoidPortals.back().clusterId = clusterIndex;
				occupied.push_back(point);
			}
			return true;
		});
	}
	const WorldPoint standaloneSites[] = {{-120.0f, 0.0f}, {-40.0f, -80.0f},
		{40.0f, -80.0f}, {120.0f, 0.0f}, {40.0f, 80.0f}, {-40.0f, 80.0f}};
	for (const WorldPoint& site : standaloneSites)
		place(site, 1.0f, [&](WorldPoint point) {
			for (const VoidPortal& portal : m_VoidPortals)
				if (Length(point.x - portal.position.x, point.y - portal.position.y) < 14.0f)
					return false;
			addPortal(point, 1);
			return true;
		});

	int survivorId = 0;
	auto addSurvivor = [&](WorldPoint point, int pattern, bool hostile, float health)
	{
		m_LevelSurvivors.push_back({point, survivorId++, false, pattern, health,
			0.7f, 0.0f, 0.0f, point, hostile, hostile, {1.0f, 0.0f}, -1});
	};
	const WorldPoint squadSites[] = {{-43.0f, -1.0f}, {-1.0f, -22.0f},
		{1.0f, 23.0f}, {58.0f, 0.0f}, {-80.0f, 38.0f}, {-21.0f, -80.0f},
		{-62.0f, -80.0f}, {1.0f, -59.0f}, {53.0f, -80.0f},
		{80.0f, 59.0f}, {40.0f, 80.0f}, {-36.0f, 80.0f},
		{-119.0f, -1.0f}, {-80.0f, -99.0f}, {-58.0f, -160.0f},
		{-20.0f, -160.0f}, {23.0f, -160.0f}, {80.0f, -98.0f},
		{98.0f, -80.0f}, {139.0f, 0.0f}, {140.0f, 80.0f},
		{80.0f, 100.0f}, {20.0f, 80.0f}, {-80.0f, 99.0f}};
	for (const WorldPoint& site : squadSites)
	{
		place(site, 0.8f, [&](WorldPoint leader) {
			const WorldPoint first = {leader.x + 4.0f, leader.y};
			const WorldPoint second = {leader.x, leader.y + 4.0f};
			if (!canPlace(first, 0.8f) || !canPlace(second, 0.8f))
				return false;
			for (const WorldPoint& member : {leader, first, second})
				for (const LevelSurvivor& existing : m_LevelSurvivors)
					if (Length(member.x - existing.position.x, member.y - existing.position.y) <= 7.0f)
						return false;
			addSurvivor(leader, SurvivorGuard, true, 3.0f);
			addSurvivor(first, SurvivorDeserter, true, 3.0f);
			addSurvivor(second, SurvivorFanatic, true, 3.0f);
			occupied.push_back(first);
			occupied.push_back(second);
			return true;
		});
	}
	AssignSurvivorSquads(m_LevelSurvivors);
	for (int i = 0; i < 128; ++i)
	{
		place({-97.0f + (i % 16) * 15.0f, -144.0f + (i / 16) * 24.0f}, 0.8f,
			[&](WorldPoint point) {
				const int civilianPatterns[] = {SurvivorFrozen, SurvivorTrembling, SurvivorHiding,
					SurvivorSearching, SurvivorMedic, SurvivorMechanic, SurvivorSignalAnalyst};
				addSurvivor(point, civilianPatterns[i % 7], false, 3.0f);
				return true;
			});
	}
	place({-34.0f, 24.0f}, 0.8f, [&](WorldPoint point) {
		addSurvivor(point, SurvivorFrozen, false, 0.0f);
		return true;
	});
	std::vector<Obstacle> portalFootprints;
	for (const VoidPortal& portal : m_VoidPortals)
		portalFootprints.push_back(BuildMeshCollision(portal.position.x, portal.position.y,
			portal.MeshName(), portal.MeshScale(), 0.0f, 3.0f, 3.0f));
	const WorldPoint recordSites[] = {{-38.0f, -15.0f}, {-13.0f, 5.0f}, {12.0f, 25.0f},
		{-80.0f, -65.0f}, {75.0f, -40.0f}, {-42.0f, 80.0f}, {80.0f, 55.0f}};
	static_assert(sizeof(recordSites) / sizeof(recordSites[0]) == ErebusRecordCount,
		"Every Erebus record needs a placement");
	for (int i = 0; i < ErebusRecordCount; ++i)
	{
		auto addRecord = [&](WorldPoint point) {
			if (std::any_of(portalFootprints.begin(), portalFootprints.end(),
					[&](const Obstacle& portal) { return OverlapsObstacle(point.x, point.y, 2.0f, portal); }))
				return false;
			// Trace toward the camera along the ground-plane viewing direction.
			for (const Obstacle& building : buildingFootprints)
			{
				const float dx = building.x - point.x;
				const float dy = building.y - point.y;
				const float entry = std::max(dx - building.halfWidth - 0.65f,
					dy - building.halfHeight - 0.65f);
				const float exit = std::min(dx + building.halfWidth + 0.65f,
					dy + building.halfHeight + 0.65f);
				if (entry <= exit && exit > 0.0f && entry < 16.0f)
					return false;
			}
			m_StoryDocuments.push_back({point, i, false});
			return true;
		};
		const size_t previousCount = m_StoryDocuments.size();
		place(recordSites[i], 0.65f, addRecord);
		if (m_StoryDocuments.size() == previousCount)
			place({-120.0f + i * 40.0f, 160.0f}, 0.65f, addRecord);
	}
	const WorldPoint guardSites[] = {{-47.0f, -52.0f}, {-62.0f, -47.0f},
		{-20.0f, -41.0f}, {-42.0f, 3.0f}, {5.0f, 37.0f}, {50.0f, -5.0f}};
	for (const WorldPoint& site : guardSites)
		place(site, 0.8f, [&](WorldPoint point) {
			addSurvivor(point, SurvivorGuard, false, 3.0f);
			LevelSurvivor& guard = m_LevelSurvivors.back();
			guard.armed = true;
			guard.erebusReinforcement = true;
			return true;
		});
	RebuildMonitoringMapCache();
}

bool Game::IsFirstLevelConnected(const std::vector<int>& tiles) const
{
	int startIndex = -1;
	int walkableCount = 0;
	for (int index = 0; index < static_cast<int>(tiles.size()); ++index)
	{
		if (tiles[index] > 0)
		{
			++walkableCount;
			if (startIndex < 0)
				startIndex = index;
		}
	}

	if (startIndex < 0)
		return false;

	std::vector<bool> visited(tiles.size(), false);
	std::queue<int> openTiles;
	openTiles.push(startIndex);
	visited[startIndex] = true;
	int visitedCount = 0;
	const int directions[] = {-1, 1, -m_FirstLevelSize, m_FirstLevelSize};

	while (!openTiles.empty())
	{
		int current = openTiles.front();
		openTiles.pop();
		++visitedCount;
		int currentX = current % m_FirstLevelSize;

		for (int directionIndex = 0; directionIndex < 4; ++directionIndex)
		{
			int next = current + directions[directionIndex];
			if (next < 0 || next >= static_cast<int>(tiles.size()))
				continue;
			if ((directionIndex == 0 && currentX == 0) ||
				(directionIndex == 1 && currentX == m_FirstLevelSize - 1))
				continue;
			if (tiles[next] > 0 && !visited[next])
			{
				visited[next] = true;
				openTiles.push(next);
			}
		}
	}

	return visitedCount == walkableCount;
}

bool Game::IsFirstLevelWalkable(float x, float y) const
{
	int halfSize = m_FirstLevelSize / 2;
	int tileX = static_cast<int>(std::floor(x + 0.5f)) + halfSize;
	int tileY = static_cast<int>(std::floor(y + 0.5f)) + halfSize;

	if (tileX < 0 || tileX >= m_FirstLevelSize || tileY < 0 || tileY >= m_FirstLevelSize)
		return false;

	return m_FirstLevelTiles[tileY * m_FirstLevelSize + tileX] > 0;
}

bool Game::IsFirstLevelAreaWalkable(float x, float y, float radius) const
{
	if (m_CurrentShip == 2)
	{
		// The rectangular ground footprint projects as a diamond in the isometric view.
		const auto& footprint = m_CampaignGround[2].purifierFootprint;
		if (footprint.halfWidth > 0.0f && footprint.halfHeight > 0.0f &&
			std::fabs(x - footprint.x) < footprint.halfWidth + radius &&
			std::fabs(y - footprint.y) < footprint.halfHeight + radius)
			return false;
	}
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
		if (!IsFirstLevelWalkable(x + sampleOffsets[sample][0],
				y + sampleOffsets[sample][1]))
		{
			return false;
		}
	}
	return !IsBlockedByInteriorFixture(x, y, radius, true);
}

int Game::ExperienceRequiredForNextLevel() const
{
	return 100 + (m_PlayerLevel - 1) * 50;
}

void Game::AwardExperience(int amount, const WorldPoint& position)
{
	m_Experience += amount;
	if (m_Mode == FirstLevel)
		m_ExperienceOrbs.push_back({position, 1.2f});

	std::wostringstream message;
	message << L"경험치 +" << amount;
	SetMessage(message.str(), 1.6f);

	while (m_Experience >= m_ExperienceToNextLevel)
	{
		m_Experience -= m_ExperienceToNextLevel;
		++m_PlayerLevel;
		m_ExperienceToNextLevel = ExperienceRequiredForNextLevel();
		m_StatPoints += StatPointsPerLevel;
		m_LevelUpFlash = 3.2f;
		SetMessage(L"레벨 상승! 1: 화력, 2: 기동, 3: 생존에 스탯 포인트를 배분하십시오.", 5.0f);
	}
}

void Game::ApplyStatInput()
{
	if (m_StatPoints <= 0)
		return;

	if (m_KeyPressed['1'])
	{
		++m_Firepower;
		--m_StatPoints;
		SetMessage(L"화력 증가: 탄환 피해량이 상승합니다.", 1.5f);
	}
	else if (m_KeyPressed['2'])
	{
		++m_Agility;
		--m_StatPoints;
		SetMessage(L"기동 증가: 이동, 연사, 재장전, 회피 성능이 상승합니다.", 1.5f);
	}
	else if (m_KeyPressed['3'])
	{
		++m_Vitality;
		--m_StatPoints;
		m_PlayerMaxHealth += 15.0f;
		m_PlayerHealth = std::min(m_PlayerMaxHealth, m_PlayerHealth + 15.0f);
		SetMessage(L"생존 증가: 최대 전투복 내구도가 상승합니다.", 1.5f);
	}
}
