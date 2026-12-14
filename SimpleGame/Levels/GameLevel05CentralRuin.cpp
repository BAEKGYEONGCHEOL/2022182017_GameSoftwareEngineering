#include "stdafx.h"
#include "../Game.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <random>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

ShipLevelProfile Game::Level05CentralRuinProfile() const
{
	return {2, "station", L"은하계의 중심 폐허 행성", {550.0f, 3250.0f},
		0, 0, 0, 0, "unvisited", "unknown", 0, 0, 0};
}

namespace
{
constexpr WorldPoint Control = {0.0f, 0.0f};
constexpr WorldPoint PortalEdgeDirections[] = {{0,-1}, {-1,0}, {1,0}, {0,1}};
constexpr float PurificationTime = 750.0f;
constexpr float QueenBurrowRecoverySeconds = 60.0f;
constexpr float PurifierPortalInterval = 120.0f;
constexpr int PurifierPopulationIncreasePercent = 40;
static_assert(PurificationTime > 0.0f && PurifierPortalInterval > 0.0f,
	"Purifier defense and portal interval must be positive.");
constexpr int PurifierClustersPerWave = 4;
constexpr float PurifierPortalExclusion = 23.0f;
constexpr float QueenPortalClearance = 2.0f;
constexpr float QueenBroodPodCooldown = 12.0f;
constexpr int BroodPodsPerCast = 4;
constexpr int BroodQuadrupeds = 8;
constexpr int BroodRanged = 4;
constexpr int BroodHeavy = 1;
constexpr int BroodlingsPerPod = BroodQuadrupeds + BroodRanged + BroodHeavy;
constexpr float BroodPodFallSeconds = 1.5f;
constexpr float BroodPodOpenedSeconds = 5.0f;
constexpr float BroodSpawnRadii[] = {0.0f, 1.8f, 2.8f, 3.7f, 4.6f, 5.5f};
constexpr float BroodPodMeshScale = 19.0f;
constexpr float BroodPodTiltStep = 0.17453293f;
constexpr const char* BroodPodSealedMesh = "VOID_BroodPod_Sealed";
constexpr const char* BroodPodOpenedMesh = "VOID_BroodPod_Opened";
constexpr float FullTurn = 6.2831853f;
constexpr int FinaleRecordCount = 6;
}

void Game::PopulateFinaleAftermath()
{
	std::mt19937 random(m_LevelSeed ^ 0xA67E2u);
	std::uniform_real_distribution<float> offset(0.1f, 0.9f);
	constexpr int sectorsPerAxis = 7;
	const float half = m_FirstLevelSize * 0.5f;
	const float sectorWidth = (m_FirstLevelSize - 12.0f) / sectorsPerAxis;
	const auto distance = [](WorldPoint a, WorldPoint b) {
		return std::hypot(a.x - b.x, a.y - b.y);
	};
	const WorldPoint landing = BoardingPosition();
	const auto candidate = [&](int sector) -> WorldPoint {
		return {-half + 6.0f + (sector % sectorsPerAxis + offset(random)) * sectorWidth,
			-half + 6.0f + (sector / sectorsPerAxis + offset(random)) * sectorWidth};
	};
	const auto clear = [&](WorldPoint point) {
		return IsFirstLevelAreaWalkable(point.x, point.y, 1.0f) &&
			distance(point, landing) >= 5.0f &&
			distance(point, {-4.0f, -4.0f}) >= 3.0f &&
			std::none_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), [&](const LevelSurvivor& npc) {
				return distance(point, npc.position) < 2.5f;
			}) &&
			std::none_of(m_StoryDocuments.begin(), m_StoryDocuments.end(), [&](const StoryDocument& record) {
				return distance(point, record.position) < 3.0f;
			});
	};
	const int recordSectors[] = {8, 12, 22, 26, 36, 40};
	for (int index = 0; index < FinaleRecordCount; ++index)
		for (int attempt = 0; attempt < 120; ++attempt)
		{
			const WorldPoint point = candidate(recordSectors[index]);
			if (!clear(point))
				continue;
			m_StoryDocuments.push_back({point, index, false});
			break;
		}

	int survivingGuards = 0;
	for (auto& npc : m_LevelSurvivors)
	{
		if (npc.health <= 0.0f || !npc.erebusReinforcement)
			continue;
		const int index = survivingGuards++;
		if (index % 2 == 0)
			npc.pattern = index % 4 == 0 ? LevelSurvivor::WarWearySoldierPattern :
				LevelSurvivor::DisillusionedSoldierPattern;
	}
}

void Game::PopulatePlanetAftermath()
{
	if (m_CurrentShip == 2)
		return;
	auto& progress = m_CampaignGround[m_CurrentShip];
	if (progress.aftermathPopulationPlaced)
		return;
	progress.aftermathPopulationPlaced = true;

	const bool tutorial = m_CurrentShip == 0;
	auto& survivors = tutorial ? m_TutorialSurvivors : m_LevelSurvivors;
	const float mapWidth = tutorial ? 56.0f : static_cast<float>(m_FirstLevelSize);
	const float origin = tutorial ? -34.0f : -mapWidth * 0.5f;
	const int sectorsPerAxis = std::max(2, static_cast<int>(std::ceil(mapWidth / 64.0f)));
	const float sectorWidth = mapWidth / sectorsPerAxis;
	const auto boarding = BoardingPosition();
	std::mt19937 random(m_LevelSeed ^ (0xA67E2u + m_CurrentShip));
	std::uniform_real_distribution<float> offset(0.08f, 0.92f);
	const int roles[] = {LevelSurvivor::WarWearyRefugeePattern, LevelSurvivor::WarWearySoldierPattern,
		LevelSurvivor::DisillusionedRefugeePattern, LevelSurvivor::DisillusionedSoldierPattern};
	for (int sector = 0; sector < sectorsPerAxis * sectorsPerAxis; ++sector)
		for (int attempt = 0; attempt < 120; ++attempt)
		{
			const WorldPoint point = {origin + (sector % sectorsPerAxis + offset(random)) * sectorWidth,
				origin + (sector / sectorsPerAxis + offset(random)) * sectorWidth};
			const auto withinClearance = [&](WorldPoint other, float clearance) {
				return std::hypot(point.x - other.x, point.y - other.y) < clearance;
			};
			if (!(tutorial ? CanMoveTo(point.x, point.y, 1.0f) : IsFirstLevelAreaWalkable(point.x, point.y, 1.0f)) ||
				withinClearance(boarding, 6.0f) ||
				std::any_of(survivors.begin(), survivors.end(), [&](const auto& npc) { return withinClearance(npc.position, 2.5f); }) ||
				std::any_of(m_StoryDocuments.begin(), m_StoryDocuments.end(), [&](const auto& record) { return withinClearance(record.position, 3.0f); }) ||
				(tutorial && std::any_of(m_NeutralNpcs.begin(), m_NeutralNpcs.end(),
					[&](const auto& npc) { return withinClearance(npc.position, 2.5f); })))
				continue;
			const int id = static_cast<int>(survivors.size());
			survivors.push_back({point, id, false, roles[(sector + sector / sectorsPerAxis) % 4], 3.0f, 0.0f,
				0.0f, 0.0f, point, false, false, {0.0f, 1.0f}, -1});
			break;
		}
}

int Game::NearbyFinaleRecord() const
{
	if (m_Mode != FirstLevel || m_CurrentShip != 2 || !PurificationComplete())
		return -1;
	const auto record = std::find_if(m_StoryDocuments.begin(), m_StoryDocuments.end(),
		[this](const StoryDocument& document) { return IsNear(document.position, 1.6f); });
	return record != m_StoryDocuments.end() ? static_cast<int>(record - m_StoryDocuments.begin()) : -1;
}

void Game::ReadFinaleRecord(StoryDocument& record)
{
	const std::string filename = "FinaleRecord" + std::to_string(record.documentId + 1) + ".txt";
	const char* directories[] = {"./Data/", "./SimpleGame/Data/", "../../SimpleGame/Data/"};
	for (const char* directory : directories)
	{
		std::ifstream file(std::string(directory) + filename, std::ios::binary);
		if (!file)
			continue;
		std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		if (text.compare(0, 3, "\xEF\xBB\xBF") == 0)
			text.erase(0, 3);
		const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
			static_cast<int>(text.size()), nullptr, 0);
		if (length <= 0)
			continue;
		std::wstring dialogue(length, L'\0');
		MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
			static_cast<int>(text.size()), &dialogue[0], length);
		while (!dialogue.empty() && (dialogue.back() == L'\n' || dialogue.back() == L'\r'))
			dialogue.pop_back();
		if (dialogue.empty())
			continue;
		record.read = true;
		SetDialogue(dialogue, record.position, 14.0f);
		return;
	}
	SetMessage(L"전후 기록 파일을 열 수 없습니다.", 4.0f);
}

void Game::GeneratePurifierDefense()
{
	m_LevelVoidPopulationLimits = {};
	SpawnPurifierPortalClusters(0);
	std::mt19937 random(m_LevelSeed ^ 0xC05E6u);
	std::uniform_real_distribution<float> offset(0.0f, 1.0f);
	std::uniform_real_distribution<float> angle(0.0f, 6.2831853f);
	constexpr int sectorsPerAxis = 10;
	const float half = m_FirstLevelSize * 0.5f;
	const float sectorWidth = (m_FirstLevelSize - 8.0f) / sectorsPerAxis;
	for (int sector = 0; sector < sectorsPerAxis * sectorsPerAxis; ++sector)
		for (int attempt = 0; attempt < 120; ++attempt)
		{
			const WorldPoint point = {-half + 4.0f + (sector % sectorsPerAxis + offset(random)) * sectorWidth,
				-half + 4.0f + (sector / sectorsPerAxis + offset(random)) * sectorWidth};
			if (std::hypot(point.x + 57.0f, point.y + 57.0f) < 5.0f ||
				std::hypot(point.x + 52.0f, point.y + 57.0f) < 2.0f ||
				std::hypot(point.x + 4.0f, point.y + 4.0f) < 3.0f ||
				std::any_of(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(),
					[&](const InteriorPropPlacement& prop) {
						return prop.meshName.compare(0, 5, "TREE_") == 0 &&
							std::hypot(point.x - prop.position.x, point.y - prop.position.y) < 2.0f;
					}))
				continue;
			const float heading = angle(random);
			if (StoryCorpsePlacement::Place(*this, point, {std::cos(heading), std::sin(heading)}, sector % 10, 0))
				break;
		}
}

Obstacle Game::QueenGroundFootprint() const
{
	return BuildMeshCollision(Control.x, Control.y, "VOID_Queen_Walk_0",
		QueenVoidMeshScale, 0.0f, 2.0f, 3.0f);
}

void Game::SpawnPurifierPortalClusters(int wave)
{
	const auto queenBody = QueenGroundFootprint();
	const float approachHalfWidth = std::max(queenBody.halfWidth, queenBody.halfHeight) + QueenPortalClearance;
	const WorldPoint portalHalfExtents[] = {
		VoidPortal(Control, 1, 0.0f, m_ModelLibrary, true).GroundHalfExtents(),
		VoidPortal(Control, 2, 0.0f, m_ModelLibrary, true).GroundHalfExtents(),
		VoidPortal(Control, 3, 0.0f, m_ModelLibrary, true).GroundHalfExtents()};
	std::mt19937 random(m_LevelSeed ^ (0xF17A1u + wave));
	const float half = m_FirstLevelSize * 0.5f;
	const float fraction = std::min(1.0f, wave * PurifierPortalInterval / PurificationTime);
	const float mapPlacementLimit = half - 7.0f;
	const float outer = mapPlacementLimit - 42.0f * fraction;
	const float inner = std::max(PurifierPortalExclusion + 6.0f, outer - 15.0f);
	std::uniform_real_distribution<float> coordinate(-1.0f, 1.0f);
	std::uniform_real_distribution<float> edgeDepth(inner, outer);
	std::uniform_real_distribution<float> edgeSide(-outer * 0.78f, outer * 0.78f);
	std::uniform_real_distribution<float> angle(0.0f, 6.2831853f);
	const auto clear = [&](WorldPoint point, int portalSize, float clusterSpacing) {
		const auto extent = portalHalfExtents[portalSize - 1];
		// The two world axes form the four straight approaches in the isometric view.
		return std::fabs(point.x - Control.x) - extent.x >= approachHalfWidth &&
			std::fabs(point.y - Control.y) - extent.y >= approachHalfWidth &&
			std::hypot(point.x, point.y) >= PurifierPortalExclusion &&
			IsFirstLevelAreaWalkable(point.x, point.y, std::max(2.5f, std::max(extent.x, extent.y))) &&
			std::hypot(point.x - m_Player.x, point.y - m_Player.y) >= 4.0f &&
			std::none_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), [&](const auto& npc) {
				return std::hypot(point.x - npc.position.x, point.y - npc.position.y) < 3.0f;
			}) &&
			std::none_of(m_VoidPortals.begin(), m_VoidPortals.end(), [&](const VoidPortal& portal) {
				const auto otherExtent = portal.GroundHalfExtents();
				const float meshSpacing = std::max(extent.x, extent.y) + std::max(otherExtent.x, otherExtent.y) + 1.0f;
				return std::hypot(point.x - portal.position.x, point.y - portal.position.y) <
					std::max(clusterSpacing, meshSpacing);
			});
	};
	const int clusterCount = wave == 0 ? 8 : PurifierClustersPerWave;
	constexpr int attemptsPerBand = 500;
	for (int cluster = 0; cluster < clusterCount; ++cluster)
	{
		const bool heavy = wave == 0 ? cluster % 2 == 1 : cluster == 0;
		const int portalSizes[] = {heavy ? 3 : 2, 1, 1};
		for (int attempt = 0; attempt < attemptsPerBand * 3; ++attempt)
		{
			// Expand outward before reducing spacing between clusters in crowded waves.
			const int band = attempt / attemptsPerBand;
			const float searchLimit = std::min(mapPlacementLimit, outer + 22.0f * band);
			const float clusterSpacing = wave > 0 && band == 2 ? 5.0f : 8.0f;
			WorldPoint center = {coordinate(random) * searchLimit, coordinate(random) * searchLimit};
			if (wave == 0)
			{
				const WorldPoint direction = PortalEdgeDirections[cluster / 2];
				const float depth = edgeDepth(random);
				const float side = edgeSide(random);
				center = {direction.x * depth - direction.y * side, direction.y * depth + direction.x * side};
			}
			if (std::max(std::fabs(center.x), std::fabs(center.y)) < inner)
				continue;
			const float heading = angle(random);
			const WorldPoint members[] = {center,
				{center.x + 5.5f * std::cos(heading), center.y + 5.5f * std::sin(heading)},
				{center.x - 6.5f * std::sin(heading), center.y + 6.5f * std::cos(heading)}};
			if (!clear(members[0], portalSizes[0], clusterSpacing) ||
				!clear(members[1], portalSizes[1], clusterSpacing) ||
				!clear(members[2], portalSizes[2], clusterSpacing))
				continue;
			for (int member = 0; member < 3; ++member)
			{
				m_VoidPortals.emplace_back(members[member], portalSizes[member],
					0.0f, m_ModelLibrary, true);
				m_VoidPortals.back().clusterId = (wave == 0 ? 0 : 8 + (wave - 1) * PurifierClustersPerWave) + cluster;
			}
			break;
		}
	}
}

bool Game::IsNearPurifier() const
{
	const auto& footprint = m_CampaignGround[2].purifierFootprint;
	return std::hypot(std::max(0.0f, std::fabs(m_Player.x - footprint.x) - footprint.halfWidth),
		std::max(0.0f, std::fabs(m_Player.y - footprint.y) - footprint.halfHeight)) <= 2.5f;
}

bool Game::LaunchQueenBroodPods(const Enemy& queen)
{
	auto& progress = m_CampaignGround[2];
	auto& pods = progress.queenBroodPods;
	std::mt19937 random(m_LevelSeed ^ (0xB200Du + progress.broodPodCasts++));
	std::uniform_real_distribution<float> angle(0.0f, FullTurn);
	const float sectorWidth = FullTurn / BroodPodsPerCast;
	std::uniform_real_distribution<float> jitter(-sectorWidth * 0.35f, sectorWidth * 0.35f);
	const float headingOffset = std::atan2(queen.facingDirection.y, queen.facingDirection.x) + jitter(random);
	std::uniform_real_distribution<float> radius(5.0f, 17.0f);
	std::uniform_real_distribution<float> drift(4.0f, 7.5f);
	std::uniform_real_distribution<float> height(340.0f, 420.0f);
	const auto footprint = BuildMeshCollision(0.0f, 0.0f, BroodPodOpenedMesh,
		BroodPodMeshScale, 0.0f, 2.5f, 2.5f);
	const float clearance = std::max(footprint.halfWidth, footprint.halfHeight);
	std::vector<CampaignGroundProgress::BroodPod> volley;
	volley.reserve(BroodPodsPerCast);
	for (int podIndex = 0; podIndex < BroodPodsPerCast; ++podIndex)
	{
		for (int attempt = 0; attempt < 256; ++attempt)
		{
			const float heading = headingOffset + podIndex * sectorWidth + jitter(random);
			const float distance = radius(random);
			const WorldPoint landing = {queen.position.x + std::cos(heading) * distance,
				queen.position.y + std::sin(heading) * distance};
			const auto overlaps = [&](const auto& pod) {
				return std::hypot(landing.x - pod.landing.x, landing.y - pod.landing.y) < 2.0f * clearance;
			};
			if (!IsFirstLevelAreaWalkable(landing.x, landing.y, clearance) ||
				std::any_of(m_VoidPortals.begin(), m_VoidPortals.end(), [&](const VoidPortal& portal) {
					return std::hypot(landing.x - portal.position.x, landing.y - portal.position.y) < 3.5f;
				}) ||
				std::any_of(pods.begin(), pods.end(), overlaps) ||
				std::any_of(volley.begin(), volley.end(), overlaps))
				continue;
			const float approachAngle = angle(random);
			const float approachDistance = drift(random);
			WorldPoint approach = {std::cos(approachAngle) * approachDistance,
				std::sin(approachAngle) * approachDistance};
			if (std::fabs(approach.x - approach.y) < 1.75f)
				approach.y = -approach.y;
			volley.push_back({landing, approach, height(random)});
			break;
		}
		if (volley.size() != static_cast<size_t>(podIndex + 1))
			return false;
	}
	pods.insert(pods.end(), volley.begin(), volley.end());
	return true;
}

void Game::ChargeQueenBroodPods(const Enemy& queen, float dt)
{
	if (queen.QueenAppearance() < 6)
		return;
	auto& progress = m_CampaignGround[2];
	progress.broodPodAttackTime = std::min(QueenBroodPodCooldown, progress.broodPodAttackTime + dt);
	if (progress.broodPodAttackTime < QueenBroodPodCooldown || m_TotalTime < progress.broodPodRetryAt)
		return;
	if (LaunchQueenBroodPods(queen))
		progress.broodPodAttackTime = 0.0f;
	else
		progress.broodPodRetryAt = m_TotalTime + 0.5f;
}

void Game::UpdateQueenBroodPods(float dt)
{
	auto& pods = m_CampaignGround[2].queenBroodPods;
	for (auto& pod : pods)
	{
		pod.age += dt;
		if (pod.age < BroodPodFallSeconds || pod.hatchlings == BroodlingsPerPod)
			continue;
		// Live brood counts toward later portal waves after bypassing the portal limit at impact.
		const float startAngle = std::atan2(pod.approach.y, pod.approach.x);
		for (float radius : BroodSpawnRadii)
		{
			if (pod.hatchlings == BroodlingsPerPod)
				break;
			const int slots = radius == 0.0f ? 1 : 16;
			for (int slot = 0; slot < slots && pod.hatchlings < BroodlingsPerPod; ++slot)
			{
				const float angle = startAngle + radius * 0.35f + FullTurn * slot / slots;
				const WorldPoint point = {pod.landing.x + std::cos(angle) * radius,
					pod.landing.y + std::sin(angle) * radius};
				const int index = pod.hatchlings;
				const VoidKind kind = index < BroodHeavy ? VoidKind::Heavy :
					index < BroodHeavy + BroodQuadrupeds ? VoidKind::Quadruped : VoidKind::Ranged;
				const float bodyRadius = kind == VoidKind::Heavy ?
					std::max(m_HeavyVoidFootprint.halfWidth, m_HeavyVoidFootprint.halfHeight) : 0.4f;
				const float spacing = std::max(1.1f, bodyRadius + 0.4f);
				const auto crowded = [&](const auto& actor) {
					return actor.health > 0 && std::hypot(point.x - actor.position.x, point.y - actor.position.y) < spacing;
				};
				if (!IsFirstLevelAreaWalkable(point.x, point.y, bodyRadius) ||
					IsBlockedByLargeVoid(point.x, point.y, bodyRadius) ||
					std::hypot(point.x - m_Player.x, point.y - m_Player.y) < spacing ||
					std::any_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), crowded) ||
					std::any_of(m_Enemies.begin(), m_Enemies.end(), [&](const Enemy& enemy) {
						return enemy.active && crowded(enemy);
					}))
					continue;
				const int health = kind == VoidKind::Quadruped ? 3 :
					kind == VoidKind::Ranged ? RangedVoidMaxHealth : HeavyVoidMaxHealth;
				Enemy brood{point, health, true, 0.0f, point, angle, {std::cos(angle), std::sin(angle)}, false};
				brood.kind = kind;
				if (kind == VoidKind::Heavy)
				{
					brood.bodyHalfWidth = m_HeavyVoidFootprint.halfWidth;
					brood.bodyHalfHeight = m_HeavyVoidFootprint.halfHeight;
				}
				brood.raidRemaining = 180.0f;
				m_Enemies.push_back(brood);
				++pod.hatchlings;
			}
		}
	}
	pods.erase(std::remove_if(pods.begin(), pods.end(), [](const auto& pod) {
		return pod.age >= BroodPodFallSeconds + BroodPodOpenedSeconds;
	}), pods.end());
}

void Game::DrawQueenBroodPods()
{
	if (m_CampaignGround[2].queenBroodPods.empty())
		return;
	const float sealedCenterHeight = BroodPodMeshScale *
		m_ModelLibrary.GetGroundedMeshHeight(BroodPodSealedMesh, 0.0f);
	for (const auto& pod : m_CampaignGround[2].queenBroodPods)
	{
		const float t = std::min(1.0f, pod.age / BroodPodFallSeconds);
		const bool airborne = t < 1.0f;
		const float height = pod.initialHeight * (1.0f - t * t);
		const WorldPoint ground = {pod.landing.x + pod.approach.x * (1.0f - t),
			pod.landing.y + pod.approach.y * (1.0f - t)};
		float tilt = 0.0f;
		if (airborne)
		{
			// Project the descent tangent, including the changing vertical velocity.
			const auto projectedGround = WorldToScreen(ground.x, ground.y);
			const auto forward = WorldToScreen(ground.x - pod.approach.x, ground.y - pod.approach.y,
				-2.0f * pod.initialHeight * t);
			tilt = std::atan2(forward.x - projectedGround.x, projectedGround.y - forward.y);
			// Nearby tilt angles reuse the same cached mesh projection.
			tilt = std::round(tilt / BroodPodTiltStep) * BroodPodTiltStep;
			CreateSceneActor("BroodPodShadow", ground.x, ground.y, 0.0f, 1, ground.x + ground.y,
				[this, t](const ActorTransform& transform) {
					const auto floor = WorldToScreen(transform.x, transform.y);
					m_Renderer->DrawSoftShadow(floor.x, floor.y, 72.0f, 26.0f, 0.25f + 0.55f * t);
				});
		}
		const float drawHeight = airborne ? height + sealedCenterHeight : 0.0f;
		CreateSceneActor("QueenBroodPod", ground.x, ground.y, drawHeight, airborne ? 2 : 1, ground.x + ground.y,
			[this, airborne, tilt](const ActorTransform& transform) {
				const auto screen = WorldToScreen(transform.x, transform.y, transform.height);
				if (airborne)
					m_ModelLibrary.DrawMesh(m_Renderer, BroodPodSealedMesh, screen.x, screen.y,
						BroodPodMeshScale, 0.0f, tilt, 1.0f, 0.0f, 0.0f, 0.0f, true);
				else
					m_ModelLibrary.DrawMesh(m_Renderer, BroodPodOpenedMesh, screen.x, screen.y, BroodPodMeshScale);
			});
	}
}

void Game::UpdatePurifierDefense(float dt)
{
	auto& progress = m_CampaignGround[2];
	if (m_PlayerHealth > 0.0f && m_PlayerHealth < 35.0f &&
		m_CampaignInfamyKills == 0 && progress.recovery <= m_TotalTime &&
		std::any_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), [&](const LevelSurvivor& npc) {
			return npc.health > 0.0f &&
				std::hypot(npc.position.x - m_Player.x, npc.position.y - m_Player.y) <= 4.0f;
		}))
	{
		m_PlayerHealth = std::min(m_PlayerMaxHealth, m_PlayerHealth + 25.0f);
		progress.recovery = m_TotalTime + 20.0f;
		SetMessage(L"가까운 방어대원이 전투복을 응급 복구했습니다.", 3.0f);
	}
	if (m_CampaignInfamyKills >= 5 && m_PlayerHealth > 0.0f && m_PlayerHealth < 35.0f)
		for (auto& npc : m_LevelSurvivors)
			npc.FleeFrom(m_Player, m_TotalTime);
	if (progress.purifierHealth <= 0.0f)
	{
		progress.failed = true;
		progress.queenBroodPods.clear();
		progress.failedRestartAt = m_TotalTime + 4.0f;
		for (auto& npc : m_LevelSurvivors)
			npc.health = 0.0f;
		m_PlayerHealth = 0.0f;
		SetMessage(L"정화 장치가 파괴되었습니다. 방어선이 무너졌습니다.", 10.0f);
		return;
	}
	if (progress.elapsed >= PurificationTime)
	{
		UpdatePurificationWave(dt);
		return;
	}

	for (auto& guard : m_LevelSurvivors)
	{
		if (!guard.erebusReinforcement)
			continue;
		if (guard.health > 0.0f)
		{
			if (guard.guardReportAt > 0.0f && m_TotalTime >= guard.guardReportAt)
			{
				guard.position = guard.homePosition;
				guard.guardReportAt = 0.0f;
			}
			else if (guard.guardReportAt > 0.0f)
			{
				const float fraction = std::min(1.0f, dt / (guard.guardReportAt - m_TotalTime + dt));
				const WorldPoint next = {guard.position.x + (guard.homePosition.x - guard.position.x) * fraction,
					guard.position.y + (guard.homePosition.y - guard.position.y) * fraction};
				if (IsFirstLevelAreaWalkable(next.x, next.y, 0.28f))
					guard.position = next;
			}
			continue;
		}
		if (guard.guardReplacementAt <= 0.0f)
		{
			guard.guardReportAt = 0.0f;
			guard.guardReplacementAt = m_TotalTime + 15.0f;
		}
		if (m_TotalTime + 2.0f < guard.guardReplacementAt)
			continue;
		const WorldPoint post = guard.homePosition;
		const float reportAt = guard.guardReplacementAt;
		WorldPoint spawn = post;
		float nearest = 1.0e9f;
		for (const auto& prop : m_LevelInteriorProps)
		{
			if (prop.meshName.find("_Collapsed") == std::string::npos)
				continue;
			const auto& bounds = prop.collision;
			const float x = post.x - bounds.x;
			const float y = post.y - bounds.y;
			const float distance = std::hypot(x, y);
			if (distance >= nearest || distance <= 0.01f)
				continue;
			const WorldPoint candidate = {bounds.x + x / distance * (std::hypot(bounds.halfWidth, bounds.halfHeight) + 1.0f),
				bounds.y + y / distance * (std::hypot(bounds.halfWidth, bounds.halfHeight) + 1.0f)};
			if (IsFirstLevelAreaWalkable(candidate.x, candidate.y, 0.4f))
			{
				spawn = candidate;
				nearest = distance;
			}
		}
		guard = {spawn, guard.survivorId, false, guard.pattern, 3.0f, 0.0f,
			0.0f, 0.0f, post, true, false, guard.aimDirection, -1};
		guard.erebusReinforcement = true;
		guard.guardReportAt = reportAt;
	}

	while (progress.elapsed >= (progress.purifierPortalWave + 1) * PurifierPortalInterval)
	{
		const auto portalCount = m_VoidPortals.size();
		SpawnPurifierPortalClusters(++progress.purifierPortalWave);
		if (m_VoidPortals.size() > portalCount)
		{
			auto& limits = m_LevelVoidPopulationLimits;
			const auto grow = [](int limit) { return (limit * (100 + PurifierPopulationIncreasePercent) + 99) / 100; };
			if (limits.perKind)
			{
				limits.quadruped = grow(limits.quadruped);
				limits.ranged = grow(limits.ranged);
				limits.heavy = grow(limits.heavy);
			}
			else
				limits.shared = grow(limits.shared);
		}
	}

	UpdateQueenBroodPods(dt);
	auto queen = std::find_if(m_Enemies.begin(), m_Enemies.end(),
		[](const Enemy& enemy) { return enemy.kind == VoidKind::Queen; });
	if (queen != m_Enemies.end())
	{
		if (queen->emergePoseTime >= 0.0f)
		{
			queen->emergePoseTime += dt;
			if (queen->emergePoseTime < QueenEmergeDuration)
				return;
			queen->emergePoseTime = -1.0f;
			queen->active = true;
		}
		if (queen->burrowPoseTime >= 0.0f)
		{
			queen->burrowPoseTime += dt;
			if (queen->burrowPoseTime >= QueenBurrowDuration)
			{
				queen->burrowPoseTime = -1.0f;
				progress.queenReturn = progress.elapsed + QueenBurrowRecoverySeconds;
			}
			return;
		}
		if (queen->active || progress.queenReturn <= 0.0f)
			return;
	}
	if (progress.elapsed < std::max(16.0f, progress.queenReturn))
		return;
	progress.queenReturn = 0.0f;
	std::mt19937 random(m_LevelSeed + static_cast<unsigned int>(progress.queenEmergences));
	const auto body = QueenGroundFootprint();
	const float bodyRadius = std::max(body.halfWidth, body.halfHeight);
	const int entranceCount = static_cast<int>(std::end(PortalEdgeDirections) - std::begin(PortalEdgeDirections));
	const int first = std::uniform_int_distribution<int>(0, entranceCount - 1)(random);
	const float edge = m_FirstLevelSize * 0.5f - bodyRadius - 2.0f;
	const auto& purifier = progress.purifierFootprint;
	WorldPoint point{};
	WorldPoint facing{};
	int entrance = -1;
	for (int offset = 0; offset <= entranceCount && entrance < 0; ++offset)
	{
		const int index = offset == entranceCount ? progress.queenEntrance : (first + offset) % entranceCount;
		if (index < 0 || (offset < entranceCount && index == progress.queenEntrance))
			continue;
		const WorldPoint outward = PortalEdgeDirections[index];
		const WorldPoint candidate = {Control.x + outward.x * edge, Control.y + outward.y * edge};
		if (std::hypot(candidate.x - m_Player.x, candidate.y - m_Player.y) <= bodyRadius + 1.0f ||
			std::any_of(m_VoidPortals.begin(), m_VoidPortals.end(), [&](const VoidPortal& portal) {
				return std::hypot(candidate.x - portal.position.x, candidate.y - portal.position.y) <
					bodyRadius + QueenPortalClearance;
			}))
			continue;

		const float purifierEdge = outward.x != 0.0f ? purifier.halfWidth : purifier.halfHeight;
		const float approachEnd = purifierEdge + bodyRadius + 0.5f;
		bool clearApproach = approachEnd < edge;
		for (float distance = edge; clearApproach && distance >= approachEnd; distance -= 0.5f)
		{
			clearApproach = IsFirstLevelAreaWalkable(Control.x + outward.x * distance,
				Control.y + outward.y * distance, bodyRadius);
		}
		if (!clearApproach)
			continue;

		point = candidate;
		facing = {-outward.x, -outward.y};
		entrance = index;
	}
	if (entrance < 0)
	{
		progress.queenReturn = progress.elapsed + 1.0f;
		return;
	}
	progress.queenEntrance = entrance;
	Enemy boss{point, QueenBaseHealth, false, 0.0f, point, 0.0f, facing, false};
	boss.queenRevivals = progress.queenEmergences++;
	boss.health = boss.QueenMaxHealth();
	boss.kind = VoidKind::Queen;
	boss.bodyHalfWidth = body.halfWidth;
	boss.bodyHalfHeight = body.halfHeight;
	boss.emergePoseTime = 0.0f;
	if (queen == m_Enemies.end())
		m_Enemies.push_back(boss);
	else
		*queen = boss;
	progress.queenAnnouncementUntil = m_TotalTime + 4.0f;
	SetMessage(L"공허종 여왕이 출현했습니다.", 4.0f);
}

std::wstring Game::PurifierDefenseObjective() const
{
	const auto& p = m_CampaignGround[2];
	if (p.failed)
		return L"패배 · 정화 장치 파괴 · 재시작까지 " +
			std::to_wstring(std::max(0, static_cast<int>(std::ceil(p.failedRestartAt - m_TotalTime)))) + L"초";
	if (m_PlayerHealth <= 0.0f && m_PlayerDeathTimer > 0.0f)
		return L"우주선 부활까지 " + std::to_wstring(static_cast<int>(std::ceil(m_PlayerDeathTimer))) + L"초";
	if (p.waveRadius >= 0.0f)
		return L"정화 파동 확산 중";
	if (p.complete)
		return L"임무 완료 · 정화 파동이 퍼졌습니다";
	if (!p.started)
		return L"폐허 행성 · 정화 장치 방어 개시 [E]";
	return L"정화 장치 " + std::to_wstring(std::max(0, static_cast<int>(p.purifierHealth))) +
		L"/" + std::to_wstring(CampaignGroundProgress::PurifierMaxHealth) + L" · 가동까지 " +
		std::to_wstring(std::max(0, static_cast<int>(PurificationTime - p.elapsed))) + L"초";
}
