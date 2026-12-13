#include "stdafx.h"
#include "../Game.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>

ShipLevelProfile Game::Level05CentralRuinProfile() const
{
	return {2, "station", L"은하계의 중심 폐허 행성", {550.0f, 3250.0f},
		0, 0, 0, 0, "unvisited", "unknown", 0, 0, 0};
}

namespace
{
constexpr WorldPoint Control = {0.0f, 0.0f};
constexpr WorldPoint PortalEdgeDirections[] = {{0,-1}, {-1,0}, {1,0}, {0,1}};
constexpr float PurificationTime = 600.0f;
constexpr int QueenBurrowDamageThreshold = 100;
constexpr float QueenBurrowRecoverySeconds = 60.0f;
constexpr float PurifierPortalInterval = 120.0f;
constexpr int PurifierPopulationIncreasePercent = 40;
static_assert(PurificationTime > 0.0f && PurifierPortalInterval > 0.0f,
	"Purifier defense and portal interval must be positive.");
constexpr int PurifierClustersPerWave = 4;
constexpr float PurifierPortalExclusion = 23.0f;
constexpr WorldPoint Entrances[] = {{-40.0f, 0.0f}, {0.0f, -40.0f}, {40.0f, 0.0f}, {0.0f, 40.0f}};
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

void Game::SpawnPurifierPortalClusters(int wave)
{
	std::mt19937 random(m_LevelSeed ^ (0xF17A1u + wave));
	const float half = m_FirstLevelSize * 0.5f;
	const float fraction = std::min(1.0f, wave * PurifierPortalInterval / PurificationTime);
	const float outer = half - 7.0f - 42.0f * fraction;
	const float inner = std::max(PurifierPortalExclusion + 6.0f, outer - 15.0f);
	std::uniform_real_distribution<float> coordinate(-outer, outer);
	std::uniform_real_distribution<float> edgeDepth(inner, outer);
	std::uniform_real_distribution<float> edgeSide(-outer * 0.78f, outer * 0.78f);
	std::uniform_real_distribution<float> angle(0.0f, 6.2831853f);
	const int clusterCount = wave == 0 ? 8 : PurifierClustersPerWave;
	for (int cluster = 0; cluster < clusterCount; ++cluster)
		for (int attempt = 0; attempt < 1500; ++attempt)
		{
			WorldPoint center = {coordinate(random), coordinate(random)};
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
			const auto clear = [&](WorldPoint point) {
				return std::hypot(point.x, point.y) >= PurifierPortalExclusion &&
					IsFirstLevelAreaWalkable(point.x, point.y, 2.5f) &&
					std::hypot(point.x - m_Player.x, point.y - m_Player.y) >= 4.0f &&
					std::none_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), [&](const auto& npc) {
						return std::hypot(point.x - npc.position.x, point.y - npc.position.y) < 3.0f;
					}) &&
					std::none_of(m_VoidPortals.begin(), m_VoidPortals.end(), [&](const VoidPortal& portal) {
						return std::hypot(point.x - portal.position.x, point.y - portal.position.y) < 8.0f;
					});
			};
			if (!std::all_of(std::begin(members), std::end(members), clear))
				continue;
			for (int member = 0; member < 3; ++member)
			{
				const bool heavy = wave == 0 ? cluster % 2 == 1 : cluster == PurifierClustersPerWave - 1;
				m_VoidPortals.emplace_back(members[member], member == 0 ? (heavy ? 3 : 2) : 1,
					0.0f, m_ModelLibrary, true);
				m_VoidPortals.back().clusterId = (wave == 0 ? 0 : 8 + (wave - 1) * PurifierClustersPerWave) + cluster;
			}
			break;
		}
}

bool Game::IsNearPurifier() const
{
	const auto& footprint = m_CampaignGround[2].purifierFootprint;
	return std::hypot(std::max(0.0f, std::fabs(m_Player.x - footprint.x) - footprint.halfWidth),
		std::max(0.0f, std::fabs(m_Player.y - footprint.y) - footprint.halfHeight)) <= 2.5f;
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
		progress.failedRestartAt = m_TotalTime + 4.0f;
		for (auto& npc : m_LevelSurvivors)
			npc.health = 0.0f;
		m_PlayerHealth = 0.0f;
		SetMessage(L"정화 장치가 파괴되었습니다. 방어선이 무너졌습니다.", 10.0f);
		return;
	}
	if (progress.elapsed >= PurificationTime)
	{
		progress.complete = true;
		for (auto& enemy : m_Enemies)
		{
			enemy.health = 0;
			enemy.active = false;
			enemy.healthBarUntil = 0.0f;
			enemy.burrowPoseTime = -1.0f;
		}
		m_Projectiles.clear();
		SetMessage(L"정화 장치 가동 완료. 공허종의 생체 신호가 사라졌습니다.", 10.0f);
		SetDialogue(L"정화 파동이 도시를 지나갔다. 누군가는 환호했고, 누군가는 말없이 무기를 내렸다.",
			Control, 15.0f);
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

	auto queen = std::find_if(m_Enemies.begin(), m_Enemies.end(),
		[](const Enemy& enemy) { return enemy.kind == VoidKind::Queen; });
	if (queen != m_Enemies.end())
	{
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
		if (queen->active)
		{
			if (queen->health > QueenVoidMaxHealth - QueenBurrowDamageThreshold)
				return;
			queen->active = false;
			queen->moving = false;
			queen->healthBarUntil = 0.0f;
			queen->hitFlashUntil = 0.0f;
			queen->burrowPoseTime = 0.0f;
			SetMessage(L"공허종 여왕이 지면 아래로 잠복합니다.", 4.0f);
			return;
		}
		if (progress.queenReturn <= 0.0f)
			return;
	}
	if (progress.elapsed < std::max(16.0f, progress.queenReturn))
		return;
	progress.queenReturn = 0.0f;
	std::mt19937 random(m_LevelSeed + static_cast<unsigned int>(progress.queenEmergences++));
	const auto body = BuildMeshCollision(0.0f, 0.0f, "VOID_Queen_Walk_0",
		QueenVoidMeshScale, 0.0f, 2.0f, 3.0f);
	const float bodyRadius = std::max(body.halfWidth, body.halfHeight);
	const int first = std::uniform_int_distribution<int>(0, 3)(random);
	const WorldPoint* spawn = nullptr;
	for (int offset = 0; offset < 4; ++offset)
	{
		const auto& candidate = Entrances[(first + offset) % 4];
		if (IsFirstLevelAreaWalkable(candidate.x, candidate.y, bodyRadius) &&
			std::hypot(candidate.x - m_Player.x, candidate.y - m_Player.y) > bodyRadius + 1.0f)
		{
			spawn = &candidate;
			break;
		}
	}
	if (!spawn)
	{
		progress.queenReturn = progress.elapsed + 1.0f;
		return;
	}
	const WorldPoint point = *spawn;
	Enemy boss{point, QueenVoidMaxHealth, true, 0.0f, point, 0.0f, {0.0f, -1.0f}, false};
	boss.kind = VoidKind::Queen;
	boss.bodyHalfWidth = body.halfWidth;
	boss.bodyHalfHeight = body.halfHeight;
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
	if (p.complete)
		return L"임무 완료 · 정화 파동이 퍼졌습니다";
	if (!p.started)
		return L"폐허 행성 · 정화 장치 방어 개시 [E]";
	return L"정화 장치 " + std::to_wstring(std::max(0, static_cast<int>(p.purifierHealth))) +
		L"/" + std::to_wstring(CampaignGroundProgress::PurifierMaxHealth) + L" · 가동까지 " +
		std::to_wstring(std::max(0, static_cast<int>(PurificationTime - p.elapsed))) + L"초";
}
