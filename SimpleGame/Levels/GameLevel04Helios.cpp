#include "stdafx.h"
#include "../Game.h"

ShipLevelProfile Game::Level04HeliosProfile() const
{
	return {5,
		"helios",
		L"포화 속의 행성 헬리오스",
		{1450.0f, 1600.0f},
		19,
		20,
		47,
		47,
		"remote_lockdown",
		"military_lockdown",
		58,
		35,
		74};
}

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
constexpr WorldPoint Control = {0.0f, 0.0f};
constexpr WorldPoint VesperDirector = {1.5f, 0.0f};
constexpr WorldPoint Medical = {-48.0f, -54.0f};
constexpr WorldPoint RecoveryRoom = {-4.0f, -4.0f};
constexpr WorldPoint Cockpit = {-57.0f, -54.0f};
constexpr WorldPoint HeliosDirections[] = {{0,-1}, {-1,0}, {1,0}, {0,1}};
// World axes project as the four arms of an X on the isometric screen.
constexpr int HeliosMapSize = 336;
constexpr float HeliosPostDistance = HeliosMapSize / 2 - 37;
constexpr WorldPoint HeliosPosts[] = {{0,-HeliosPostDistance}, {-HeliosPostDistance,0},
	{HeliosPostDistance,0}, {0,HeliosPostDistance}};
constexpr int GuardsPerEntrance = 16;
constexpr int VesperGuards = 24;
constexpr int VesperRefugees = 180;
constexpr int PurifierGuardsPerRank = 6;
constexpr int PurifierGuardsPerEntrance = 2 * PurifierGuardsPerRank;
constexpr const wchar_t* HeliosNames[] = {L"북동", L"북서", L"남동", L"남서"};
}

WorldPoint Game::HeliosDockPosition() const
{
	const int lane = std::min(m_CampaignGround[5].entrance, 3);
	const WorldPoint post = HeliosPosts[lane];
	const WorldPoint outward = HeliosDirections[lane];
	return {post.x - outward.x * 9.0f, post.y - outward.y * 9.0f};
}

const WorldPoint* Game::ActiveHeliosDevice() const
{
	const auto& progress = m_CampaignGround[5];
	return m_Mode == FirstLevel && m_CurrentShip == 5 && progress.started &&
		!progress.complete ? &HeliosPosts[progress.entrance] : nullptr;
}

void Game::CaptureDefenseEntry()
{
	m_DefenseEntry = {m_PlayerLevel, m_Experience, m_ExperienceToNextLevel, m_StatPoints,
		m_Firepower, m_Agility, m_Vitality, m_PlayerMaxHealth, m_MedicalDroneUsed};
}

void Game::RestoreDefenseEntry()
{
	ResetKillProgress();
	m_PlayerLevel = m_DefenseEntry.level;
	m_Experience = m_DefenseEntry.experience;
	m_ExperienceToNextLevel = m_DefenseEntry.nextLevelExperience;
	m_StatPoints = m_DefenseEntry.statPoints;
	m_Firepower = m_DefenseEntry.firepower;
	m_Agility = m_DefenseEntry.agility;
	m_Vitality = m_DefenseEntry.vitality;
	m_PlayerHealth = m_PlayerMaxHealth = m_DefenseEntry.maxHealth;
	m_MedicalDroneUsed = m_DefenseEntry.medicalDroneUsed;
	m_LevelUpFlash = 0.0f;
}

void Game::RestartHelios(const wchar_t* reason)
{
	m_CampaignGround[5] = {};
	m_Enemies.clear();
	m_VoidPortals.clear();
	m_LevelSurvivors.clear();
	m_LevelInteriorProps.clear();
	m_StoryDocuments.clear();
	m_Projectiles.clear();
	m_ExperienceOrbs.clear();
	m_NextVoidPortal = 0;
	m_VoidAssaultTimer = 0.0f;
	RestoreDefenseEntry();
	m_AmmoInMagazine = MagazineCapacity();
	m_PlayerDeathTimer = m_DamageCooldown = m_DodgeTimer = m_DodgeCooldown = 0.0f;
	m_ReloadTimer = m_AttackCooldown = m_AttackFlash = m_LevelUpFlash = 0.0f;
	m_PlayerHitFlashUntil = m_DialogueTimer = 0.0f;
	m_PlayerMoving = false;
	const auto dock = HeliosDockPosition();
	m_Player = {dock.x + 5.0f, dock.y};
	GenerateCampaignGround();
	RebuildMonitoringMapCache();
	ShowEntryObjective();
	SetMessage(reason, 5.0f);
}

WorldPoint Game::HeliosGuardFacing(size_t survivorIndex) const
{
	return HeliosDirections[survivorIndex / GuardsPerEntrance];
}

void Game::GenerateCampaignGround()
{
	auto& progress = m_CampaignGround[m_CurrentShip];
	progress.hostile = m_CurrentShip == 4 && m_CampaignInfamyKills > 0;
	if (m_CurrentShip == 5)
		m_LevelVoidPopulationLimits = VoidPopulationLimits::PerKind(40, 6, 2);
	m_FirstLevelSize = m_CurrentShip == 2 ? 168 : m_CurrentShip == 5 ? HeliosMapSize : 208;
	const int districtMax = m_CurrentShip == 5 ? 160 : 80;
	const int districtMin = -districtMax;
	const int half = m_FirstLevelSize / 2;
	m_FirstLevelTiles.resize(m_FirstLevelSize * m_FirstLevelSize);
	for (int y = -half; y < half; ++y)
		for (int x = -half; x < half; ++x)
			m_FirstLevelTiles[(y + half) * m_FirstLevelSize + x + half] =
				std::abs(x % 80) <= 5 || std::abs(y % 80) <= 5 ? 3 :
				x >= districtMin && x < districtMax && y >= districtMin && y < districtMax ? 2 : 1;

	if (m_CurrentShip == 5)
		for (int lane = 0; lane < 4; ++lane)
			for (int depth = -17; depth <= 36; ++depth)
				for (int side = -13; side <= 13; ++side)
				{
					const auto post = HeliosPosts[lane];
					const auto dir = HeliosDirections[lane];
					const int x = static_cast<int>(post.x + dir.x * depth - dir.y * side) + half;
					const int y = static_cast<int>(post.y + dir.y * depth + dir.x * side) + half;
					m_FirstLevelTiles[y * m_FirstLevelSize + x] = 3;
				}

	const bool useCollapsedBuildings = m_CurrentShip == 2 || m_CurrentShip == 5;
	const char* meshes[] = {"CITY_01_TerraceHousing_Lit", "CITY_02_RoundClinic_Lit",
		"CITY_03_SkybridgeOffices_Lit", "CITY_05_CommsTower_Lit"};
	const char* ruins[] = {"CITY_01_TerraceHousing_Collapsed", "CITY_02_RoundClinic_Collapsed",
		"CITY_03_SkybridgeOffices_Collapsed", "CITY_05_CommsTower_Collapsed"};
	for (int y = districtMin; y < districtMax; y += 80)
		for (int x = districtMin; x < districtMax; x += 80)
			for (int row = 0; row < 3; ++row)
				for (int col = 0; col < 3; ++col)
				{
					const WorldPoint point = {x + 19.0f + col * 20.0f, y + 21.0f + row * 20.0f};
					if (m_CurrentShip == 2 && std::min(std::fabs(point.x), std::fabs(point.y)) <= 15.0f)
						continue;
					if (m_CurrentShip == 5)
					{
						const float across = std::min(std::fabs(point.x), std::fabs(point.y));
						const float outward = std::max(std::fabs(point.x), std::fabs(point.y));
						const bool isCentralDistrict = outward <= 65.0f;
						if (across <= (isCentralDistrict ? 15.0f : 26.0f) ||
							(outward >= HeliosPostDistance + 9.0f && across <= 44.0f))
							continue;
					}
					if (std::hypot(point.x + 52.0f, point.y + 57.0f) < 15.0f)
						continue;
					const int variant = (row + col * 2) % 4;
					m_LevelInteriorProps.push_back({point, (useCollapsedBuildings ? ruins : meshes)[variant],
						20.0f, 0.0f, 2.0f, 2.0f});
				}
	CacheBuildingCollisions(m_LevelInteriorProps);
	if (m_CurrentShip == 2)
		progress.purifierFootprint = BuildMeshCollision(Control.x, Control.y,
			"CITY_Purifier", 30.0f, 0.0f, 2.0f, 2.0f);
	const auto byRow = [](const auto& a, const auto& b) { return a.position.y < b.position.y; };
	std::stable_sort(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(), byRow);
	std::vector<InteriorPropPlacement> trees;
	for (int y = -half + 12; y < half; y += 16)
		for (int x = -half + 12; x < half; x += 16)
			if (std::abs(x % 80) > 9 && std::abs(y % 80) > 9 &&
				IsFirstLevelAreaWalkable(static_cast<float>(x), static_cast<float>(y), 2.0f))
				trees.push_back({{static_cast<float>(x), static_cast<float>(y)},
					m_CurrentShip == 2 ? "TREE_04_OpenCrown_Dead" : "TREE_03_RoundCrown_Living",
					16.0f, 0.0f, 0.26f, 0.26f});
	m_LevelInteriorProps.insert(m_LevelInteriorProps.end(), trees.begin(), trees.end());
	std::stable_sort(m_LevelInteriorProps.begin(), m_LevelInteriorProps.end(), byRow);

	if (m_CurrentShip == 5)
	{
		m_StoryDocuments.push_back({{-18.0f, 0.0f}, 0, false});
		m_StoryDocuments.push_back({{0.0f, -18.0f}, 1, false});
	}
	for (int i = 0; i < (m_CurrentShip == 4 ? VesperGuards :
		m_CurrentShip == 5 ? 4 * GuardsPerEntrance : 4 * PurifierGuardsPerEntrance); ++i)
	{
		WorldPoint point = { -4.0f + (i % 4) * 2.5f, -9.0f - (i / 4) * 3.0f };
		WorldPoint facing = {0.0f, 1.0f};
		if (m_CurrentShip == 4)
		{
			constexpr WorldPoint sides[] = {{1,0}, {0,1}, {-1,0}, {0,-1}};
			facing = sides[i / 6];
			const float lateral = (i % 6 - 2.5f) * 1.8f;
			point = {facing.x * 8.0f - facing.y * lateral, facing.y * 8.0f + facing.x * lateral};
		}
		if (m_CurrentShip == 5)
		{
			const int lane = i / GuardsPerEntrance;
			const int rank = i % GuardsPerEntrance;
			const auto post = HeliosPosts[lane];
			const auto dir = HeliosDirections[lane];
			const float side = (rank % 8 - 3.5f) * 2.5f;
			const float depth = 4.0f + (rank / 8) * 4.0f;
			point = {post.x + dir.x * depth - dir.y * side, post.y + dir.y * depth + dir.x * side};
			facing = HeliosGuardFacing(i);
		}
		if (m_CurrentShip == 2)
		{
			facing = HeliosDirections[i / PurifierGuardsPerEntrance];
			const int rank = (i % PurifierGuardsPerEntrance) / PurifierGuardsPerRank;
			const float side = (i % PurifierGuardsPerRank - (PurifierGuardsPerRank - 1) * 0.5f) * 2.5f;
			const auto& footprint = progress.purifierFootprint;
			const float depth = std::max(12.0f,
				(facing.x == 0.0f ? footprint.halfHeight : footprint.halfWidth) + 3.0f) + rank * 3.0f;
			point = {facing.x * depth - facing.y * side, facing.y * depth + facing.x * side};
		}
		const bool armed = true;
		m_LevelSurvivors.push_back({point, i, false, 5, 3.0f, 0.0f,
			0.0f, 0.0f, point, armed, progress.hostile, facing, -1});
		m_LevelSurvivors.back().erebusReinforcement = armed;
	}
	if (m_CurrentShip == 4)
	{
		m_LevelSurvivors.push_back({VesperDirector, VesperGuards, false, LevelSurvivor::VesperDirectorPattern, 3.0f, 0.0f,
			0.0f, 0.0f, VesperDirector, false, false, {0.0f, 1.0f}, -1});
		std::mt19937 random(m_LevelSeed ^ 0x5E5E2u);
		std::uniform_real_distribution<float> offset(0.0f, 1.0f);
		constexpr int sectorsPerAxis = 6;
		constexpr int refugeesPerSector = VesperRefugees / (sectorsPerAxis * sectorsPerAxis);
		const float sectorWidth = (m_FirstLevelSize - 16.0f) / sectorsPerAxis;
		for (int sector = 0; sector < sectorsPerAxis * sectorsPerAxis; ++sector)
		{
			int placed = 0;
			for (int attempt = 0; attempt < 160 && placed < refugeesPerSector; ++attempt)
			{
				const WorldPoint point = {
					-half + 8.0f + (sector % sectorsPerAxis + offset(random)) * sectorWidth,
					-half + 8.0f + (sector / sectorsPerAxis + offset(random)) * sectorWidth};
				if (!IsFirstLevelAreaWalkable(point.x, point.y, 1.2f) ||
					std::hypot(point.x + 52.0f, point.y + 57.0f) < 5.0f ||
					std::any_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(), [&](const auto& npc) {
						return std::hypot(point.x - npc.position.x, point.y - npc.position.y) < 5.0f;
					}))
					continue;
				const int id = static_cast<int>(m_LevelSurvivors.size());
				m_LevelSurvivors.push_back({point, id, false, placed % 2 == 0 ? 1 : 3, 3.0f, 0.7f,
					0.0f, 0.0f, point, progress.hostile, progress.hostile, {0.0f, 1.0f}, -1});
				++placed;
			}
		}
	}
	if (m_CurrentShip == 5)
	{
		std::mt19937 random(m_LevelSeed);
		std::uniform_real_distribution<float> jitter(-1.0f, 1.0f);
		const float depths[] = {26.0f, 30.0f, 29.0f, 32.0f, 27.0f};
		const float sides[] = {-22.0f, 5.0f, -9.0f, 20.0f, 34.0f};
		for (int lane = 0; lane < 4; ++lane)
		{
			const auto dir = HeliosDirections[lane];
			const auto post = HeliosPosts[lane];
			const float mirror = jitter(random) < 0.0f ? -1.0f : 1.0f;
			for (int cluster = 0; cluster < lane + 2; ++cluster)
			{
				const float depth = depths[cluster] + jitter(random) * 1.5f;
				const float side = sides[cluster] * mirror + jitter(random);
				const WorldPoint offsets[] = {{0,0}, {-4.5f, 3.6f}, {3.5f, 4.8f}};
				for (int member = 0; member < 3; ++member)
				{
					const float d = std::min(35.0f, depth + offsets[member].x + (member ? jitter(random) : 0.0f));
					const float w = side + offsets[member].y * mirror + (member ? jitter(random) : 0.0f);
					const WorldPoint point = {post.x + dir.x * d - dir.y * w,
						post.y + dir.y * d + dir.x * w};
					m_VoidPortals.emplace_back(point, member == 0 ? (cluster == 1 ? 3 : 2) : 1,
						2.0f + cluster * 3.0f, m_ModelLibrary, true);
					m_VoidPortals.back().defenseEntrance = lane;
					m_VoidPortals.back().clusterId = lane * 5 + cluster;
				}
			}
		}
	}
	if (m_CurrentShip == 5)
	{
		std::mt19937 random(m_LevelSeed ^ 0xC05E5u);
		std::uniform_real_distribution<float> offset(3.0f, 25.0f);
		for (int sector = 0; sector < 120; ++sector)
			for (int attempt = 0; attempt < 24; ++attempt)
			{
				const WorldPoint point = {-half + sector % 12 * 28.0f + offset(random),
					-half + sector / 12 * 33.6f + offset(random)};
				if (StoryCorpsePlacement::Place(*this, point, {1.0f, -1.0f}, sector % 10))
					break;
			}
	}
	if (m_CurrentShip == 2)
		GeneratePurifierDefense();
}

void Game::UpdateCampaignGround(float dt)
{
	auto& progress = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 4 && m_CampaignInfamyKills == 0 && progress.hostile)
	{
		progress.hostile = false;
		for (auto& npc : m_LevelSurvivors)
			npc.confused = false;
	}
	if (m_CurrentShip == 4)
		return;
	if (!progress.started || progress.complete || progress.failed)
		return;
	progress.elapsed += dt;
	if (m_CurrentShip == 5)
	{
		for (auto& npc : m_LevelSurvivors)
			if (npc.health > 0.0f)
				npc.health = std::min(3.0f, npc.health + dt * 0.12f);
		if (progress.elapsed >= CampaignGroundProgress::HeliosDefenseSeconds &&
			std::none_of(m_Enemies.begin(), m_Enemies.end(),
				[](const Enemy& enemy) { return enemy.health > 0; }))
		{
			progress.started = false;
			++progress.entrance;
			progress.complete = progress.entrance == 4;
			progress.heliosDeviceHealth = CampaignGroundProgress::HeliosDeviceMaxHealth;
			progress.heliosDeviceHealthBarUntil = 0.0f;
			progress.heliosDeviceHitFlashUntil = 0.0f;
			SetMessage(progress.complete ? L"네 진입로 확보. 방어 기록을 조사하십시오." :
				L"진입로 확보. 다음 방어 지점으로 이동해 보고하십시오.", 5.0f);
		}
		return;
	}
	UpdatePurifierDefense(dt);
}

std::wstring Game::CampaignGroundObjective() const
{
	const auto& p = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 4)
		return p.complete ? L"베스퍼 · 우주선에서 헬리오스로 출항 [E]" :
			p.hostile ? L"베스퍼 · 적대 주민 제압 후 관제 기록 조사" : L"베스퍼 · 중앙 관제실 책임자와 대화";
	if (m_CurrentShip == 5)
		return !p.complete && !p.started ? std::wstring(L"헬리오스 · ") +
			HeliosNames[p.entrance] + L" 진입로에서 보고 [E]" :
			!p.complete ? std::wstring(HeliosNames[p.entrance]) + L" 진입로 · 장치 " +
				std::to_wstring(std::max(0, static_cast<int>(p.heliosDeviceHealth))) + L"/" +
				std::to_wstring(CampaignGroundProgress::HeliosDeviceMaxHealth) + L" · 증원 종료까지 " +
				std::to_wstring(std::max(0, static_cast<int>(CampaignGroundProgress::HeliosDefenseSeconds - p.elapsed))) + L"초 · 남은 공허종 저지" :
			p.reported ? L"헬리오스 · 우주선에서 정화 장치가 있는 폐허로 출항 [E]" :
				L"헬리오스 · 기록 2건 조사 후 방어대 보고 [E]";
	return PurifierDefenseObjective();
}

const WorldPoint* Game::CampaignGroundObjectiveTarget() const
{
	const auto& progress = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 2)
		return progress.complete || progress.failed ? nullptr : &Control;
	if (m_CurrentShip == 4 && progress.complete)
		return &Cockpit;
	if (m_CurrentShip == 5 && progress.reported)
		return nullptr;

	const WorldPoint* nearest = nullptr;
	float nearestDistance = 0.0f;
	auto consider = [&](const WorldPoint& point) {
		const float dx = point.x - m_Player.x;
		const float dy = point.y - m_Player.y;
		const float distance = dx * dx + dy * dy;
		if (!nearest || distance < nearestDistance)
		{
			nearest = &point;
			nearestDistance = distance;
		}
	};
	if (m_CurrentShip == 4 && progress.hostile)
		for (const auto& npc : m_LevelSurvivors)
			if (npc.health > 0.0f && npc.confused)
				consider(npc.position);
	if (m_CurrentShip == 5 && progress.started && !progress.complete)
	{
		if (progress.elapsed < CampaignGroundProgress::HeliosDefenseSeconds)
			return &HeliosPosts[progress.entrance];
		for (const auto& enemy : m_Enemies)
			if (enemy.active && enemy.health > 0)
				consider(enemy.position);
	}
	if (m_CurrentShip == 5 && progress.complete)
		for (const auto& document : m_StoryDocuments)
			if (!document.read)
				consider(document.position);
	if (m_CurrentShip == 5 && !progress.complete)
		return nearest ? nearest : &HeliosPosts[progress.entrance];
	return nearest ? nearest : &Control;
}

std::wstring Game::CampaignGroundPrompt() const
{
	const auto& p = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 2 && IsNear(RecoveryRoom, 2.0f))
		return L"[E] 회복실 확인";
	if (m_CurrentShip == 5 && !p.complete && !p.started && IsNear(HeliosPosts[p.entrance], 2.5f))
		return L"[E] 진입로 방어 보고";
	if (((m_CurrentShip == 2 ? IsNearPurifier() : IsNear(Control, 2.5f)) ||
		(m_CurrentShip == 4 && !p.hostile && IsNear(VesperDirector, 2.0f))) &&
		!p.failed && (m_CurrentShip != 5 || p.complete))
		return m_CurrentShip == 4 ? (p.hostile ? L"[E] 중앙 관제실" : L"[E] 도시 책임자와 대화") :
			!p.started ? L"[E] 방어 개시" :
			m_CurrentShip == 5 && p.complete && !p.reported ? L"[E] 방어대 보고" : L"";
	if (m_CurrentShip != 2 && IsNear(Medical, 2.0f))
		return L"[E] 의료 장치";
	if (m_CurrentShip == 5 && p.complete)
		for (const auto& document : m_StoryDocuments)
			if (IsNear(document.position, 1.6f))
				return L"[E] 방어 기록 읽기";
	if (IsNear(m_CurrentShip == 5 ? WorldPoint{HeliosDockPosition().x, HeliosDockPosition().y + 3.0f} : Cockpit, 1.6f) && (!p.started || p.complete))
		return L"[E] 개인 우주선 출항";
	return L"";
}

void Game::InteractCampaignGround()
{
	auto& p = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 2 && IsNear(RecoveryRoom, 2.0f))
	{
		SetDialogue(m_CampaignInfamyKills == 0 ?
			L"방어대: 쓰러지면 착륙장의 우주선에서 복귀하십시오. 그동안 정화 장치는 우리가 지킵니다." :
			L"회복실: 의료 비콘이 작동 중입니다.", RecoveryRoom, 6.0f);
		return;
	}
	if (m_CurrentShip != 2 && IsNear(Medical, 2.0f))
	{
		if (m_TotalTime >= p.recovery)
		{
			m_PlayerHealth = m_PlayerMaxHealth;
			p.recovery = m_TotalTime + 25.0f;
			SetMessage(L"전투복 내구도를 회복했습니다.", 3.0f);
		}
		else
			SetMessage(L"의료 장치 충전 중입니다.", 2.0f);
		return;
	}
	if (m_CurrentShip == 5 && p.complete)
	{
		const wchar_t* records[] = {
			L"방어대 보고: 공허종은 침략에 쓰였던 수송 기지부터 공격했다. 그들의 기습은 보복이었다.",
			L"지휘부 명령: 은하계 중심 폐허의 정화 장치를 가동하라. 현지 방어대와 합류하라."};
		for (auto& document : m_StoryDocuments)
			if (IsNear(document.position, 1.6f))
			{
				ReadFieldRecord(document, records);
				return;
			}
	}
	if (m_CurrentShip == 5 && !p.complete && !p.started && IsNear(HeliosPosts[p.entrance], 2.5f))
	{
		p.started = true;
		p.elapsed = 0.0f;
		SetMessage(std::wstring(HeliosNames[p.entrance]) + L" 진입로 방어 개시.", 4.0f);
		return;
	}
	if (((m_CurrentShip == 2 ? IsNearPurifier() : IsNear(Control, 2.5f)) ||
		(m_CurrentShip == 4 && !p.hostile && IsNear(VesperDirector, 2.0f))) &&
		(m_CurrentShip != 5 || p.complete))
	{
		if (m_CurrentShip == 4)
		{
			if (p.hostile && std::any_of(m_LevelSurvivors.begin(), m_LevelSurvivors.end(),
					[](const LevelSurvivor& npc) { return npc.health > 0.0f && npc.confused; }))
				SetMessage(L"적대 주민이 관제실을 지키고 있습니다.", 3.0f);
			else
			{
				p.complete = true;
				SetDialogue(p.hostile ? L"관제 기록: 헬리오스 진입로가 기습당했다. 지원이 필요하다." :
					L"도시 책임자: 헬리오스가 기습당했습니다. 현지 방어대에 합류하십시오.",
					p.hostile ? Control : VesperDirector, 10.0f);
			}
		}
		else if (m_CurrentShip == 2 && !p.started && !p.failed && !p.complete)
		{
			p.started = true;
			SetMessage(m_CurrentShip == 5 ? L"헬리오스 방어 개시." : L"정화 장치 충전 개시.", 4.0f);
		}
		else if (m_CurrentShip == 5 && p.complete &&
			std::all_of(m_StoryDocuments.begin(), m_StoryDocuments.end(), [](const StoryDocument& d) { return d.read; }))
		{
			p.reported = true;
			SetDialogue(L"방어대: 기록을 확보했군요. 폐허 행성의 정화 장치로 이동하십시오.", Control, 8.0f);
		}
		else if (m_CurrentShip == 5 && p.complete)
			SetMessage(L"방어 기록 2건을 모두 조사한 뒤 보고하십시오.", 3.0f);
		return;
	}
	if (IsNear(m_CurrentShip == 5 ? WorldPoint{HeliosDockPosition().x, HeliosDockPosition().y + 3.0f} : Cockpit, 1.6f) && (!p.started || p.complete))
	{
		const int destination = m_CurrentShip == 4 ? (p.complete ? 5 : 3) :
			m_CurrentShip == 5 ? (p.reported ? 2 : 4) : 5;
		BeginPersonalShipTravel(destination);
	}
}

void Game::DrawCampaignGroundObjects()
{
	auto draw = [this](const char* mesh, WorldPoint point, float scale, const wchar_t* label,
		float hitFlashUntil = 0.0f) {
		CreateSceneActor(mesh, point.x, point.y, 0.0f, 1, point.x + point.y,
			[this, mesh, scale, label, hitFlashUntil](const ActorTransform& transform) {
				const auto screen = WorldToScreen(transform.x, transform.y);
				if (hitFlashUntil > m_TotalTime)
					DrawDefenseDeviceMesh(mesh, screen.x, screen.y, scale, hitFlashUntil);
				else
					m_ModelLibrary.DrawMesh(m_Renderer, mesh, screen.x, screen.y, scale);
				m_Renderer->DrawString(screen.x - 55.0f, screen.y + 48.0f,
					label, 0.70f, 0.88f, 1.0f, 1.0f);
			});
	};
	if (m_CurrentShip == 2)
	{
		DrawPurifierBuilding();
		CreateSceneActor("PurifierLabel", Control.x, Control.y, 0.0f, 1, Control.x + Control.y,
			[this](const ActorTransform& transform) {
				const auto screen = WorldToScreen(transform.x, transform.y);
				m_Renderer->DrawString(screen.x - 55.0f, screen.y + 48.0f,
					L"정화 장치", 0.70f, 0.88f, 1.0f, 1.0f);
			});
	}
	else
		draw("ship_console", Control, 24.0f, m_CurrentShip == 4 ? L"중앙 관제실" : L"진입로 방어대");
	if (m_CurrentShip == 5)
		for (int lane = 0; lane < 4; ++lane)
			draw("ship_console", HeliosPosts[lane], 18.0f, HeliosNames[lane],
				ActiveHeliosDevice() == &HeliosPosts[lane] ? m_CampaignGround[5].heliosDeviceHitFlashUntil : 0.0f);
	draw("replacement_medical_terminal", m_CurrentShip == 2 ? RecoveryRoom : Medical,
		18.0f, m_CurrentShip == 2 ? L"회복실" : L"의료 장치");
}
