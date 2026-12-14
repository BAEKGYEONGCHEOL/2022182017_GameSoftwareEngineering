#include "stdafx.h"
#include "Game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <queue>
#include <random>
#include <sstream>
#include <utility>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include "LocalMonitoringServer.h"

namespace
{
constexpr float HitFlashDuration = 0.16f;

class ScopedHitFlash
{
public:
	ScopedHitFlash(PrototypeRenderer* renderer, float until, float now,
		float red, float green, float blue)
		: m_Renderer(until > now ? renderer : nullptr)
	{
		if (m_Renderer)
			m_Renderer->SetMeshFlash(red, green, blue, 0.88f * (until - now) / HitFlashDuration);
	}

	~ScopedHitFlash()
	{
		if (m_Renderer)
			m_Renderer->SetMeshFlash(0.0f, 0.0f, 0.0f, 0.0f);
	}

private:
	PrototypeRenderer* m_Renderer;
};

const float Pi = 3.1415926535f;
const float ModelForwardAxisCorrection = Pi * 0.5f;
const float ShipMeshYaw = Pi * 0.25f;
// Present the cockpit at a symmetric angle to the isometric camera.
const float PlayerShipUpMeshYaw = -Pi * 0.25f;
const char* const PersonalShipMesh = "replacement_docked_player_ship";
const float ShipUpHeading = Pi * 0.5f;
const float TileWidth = 64.0f;
constexpr float VoidDeathDissolveSeconds = 1.2f;
constexpr float VoidCombatCorpseSeconds = 3.0f;
const float TileHeight = 32.0f;
constexpr float RoadBrightness = 0.80f;
bool IsNoctisForestPath(int x, int y)
{
	return x >= -25 && x <= -20 && y >= -29 && y <= -14;
}

const float WallMeshScale = (TileWidth - 1.0f) * 0.25f;
struct NoctisBuilding
{
	WorldPoint center;
	const char* unpoweredMesh;
	const char* poweredMesh;
	float halfWidth;
	float halfHeight;
};

const float NoctisBuildingScale = 20.0f;
const WorldPoint NoctisRelayCenter = {5.5f, 14.0f};
// Turn the authored -Y door toward the open street on the camera-facing side.
const WorldPoint NoctisRelayEntrance = {5.5f, 19.3f};
const NoctisBuilding NoctisBuildings[] = {
	{{-8.0f, -9.0f}, "CITY_01_TerraceHousing_Unpowered", "CITY_01_TerraceHousing_Lit", 2.0f, 3.0f},
	{{-25.0f, -10.0f}, "CITY_02_RoundClinic_Unpowered", "CITY_02_RoundClinic_Lit", 2.0f, 2.0f},
	{{-7.0f, 5.0f}, "CITY_03_SkybridgeOffices_Unpowered", "CITY_03_SkybridgeOffices_Lit", 2.0f, 2.0f},
	{NoctisRelayCenter, "CITY_04_PowerPlant_Unpowered", "CITY_04_PowerPlant_Lit", 2.0f, 2.0f},
	{{15.0f, -4.0f}, "CITY_05_CommsTower_Unpowered", "CITY_05_CommsTower_Lit", 2.0f, 3.0f}
};

struct NoctisTreePlacement
{
	WorldPoint position;
	const char* mesh;
	float scale;
	float yaw = 0.0f;
};

const NoctisTreePlacement NoctisTrees[] = {
	{{-32.0f, -23.0f}, "TREE_01_Umbrella_Living", 17.0f},
	{{-28.0f, -22.0f}, "TREE_03_RoundCrown_Living", 16.0f},
	{{-31.0f, -18.0f}, "TREE_02_Columnar_Living", 17.0f},
	{{-27.0f, -17.0f}, "TREE_04_OpenCrown_Living", 18.0f},
	{{-30.0f, -13.0f}, "TREE_05_Weeping_Living", 15.0f},
	{{-24.0f, -12.0f}, "TREE_03_RoundCrown_Living", 16.0f},
	{{-18.0f, -24.0f}, "TREE_02_Columnar_Living", 17.0f},
	{{-16.0f, -21.0f}, "TREE_01_Umbrella_Living", 17.0f},
	{{-12.0f, -23.0f}, "TREE_04_OpenCrown_Living", 18.0f},
	{{-21.0f, -8.0f}, "TREE_05_Weeping_Living", 15.0f},
	{{-24.0f, -4.0f}, "TREE_04_OpenCrown_Living", 18.0f},
	{{-22.0f, 3.0f}, "TREE_02_Columnar_Living", 17.0f},
	// Forest patches outside the landing pad, trail, and city blocks.
	{{-32.0f, -8.0f}, "TREE_01_Umbrella_Living", 16.0f},
	{{-28.0f, -5.0f}, "TREE_03_RoundCrown_Living", 15.0f},
	{{-31.0f, 0.0f}, "TREE_04_OpenCrown_Living", 17.0f},
	{{-26.0f, 5.0f}, "TREE_05_Weeping_Living", 15.0f},
	{{-32.0f, 8.0f}, "TREE_02_Columnar_Living", 17.0f},
	{{-28.0f, 12.0f}, "TREE_01_Umbrella_Living", 18.0f},
	{{-23.0f, 10.0f}, "TREE_03_RoundCrown_Living", 16.0f},
	{{-31.0f, 17.0f}, "TREE_05_Weeping_Living", 16.0f},
	{{-25.0f, 18.0f}, "TREE_04_OpenCrown_Living", 17.0f},
	{{-9.0f, -29.0f}, "TREE_03_RoundCrown_Living", 17.0f},
	{{-5.0f, -24.0f}, "TREE_05_Weeping_Living", 16.0f},
	{{-1.0f, -30.0f}, "TREE_01_Umbrella_Living", 18.0f},
	{{4.0f, -26.0f}, "TREE_02_Columnar_Living", 16.0f},
	{{8.0f, -30.0f}, "TREE_04_OpenCrown_Living", 17.0f},
	{{11.0f, -24.0f}, "TREE_03_RoundCrown_Living", 16.0f},
	{{16.0f, -29.0f}, "TREE_05_Weeping_Living", 15.0f},
	{{18.0f, -23.0f}, "TREE_01_Umbrella_Living", 17.0f},
	{{-32.0f, -15.5f}, "TREE_04_OpenCrown_Living", 13.0f, Pi * 0.5f},
	{{-30.5f, -10.5f}, "TREE_02_Columnar_Living", 20.0f, Pi},
	{{-27.5f, -7.5f}, "TREE_05_Weeping_Living", 12.0f, Pi * 1.5f},
	{{-32.0f, -3.5f}, "TREE_03_RoundCrown_Living", 19.0f, Pi},
	{{-29.0f, 2.5f}, "TREE_01_Umbrella_Living", 13.0f, Pi * 0.5f},
	{{-24.5f, 7.5f}, "TREE_02_Columnar_Living", 20.0f, Pi},
	{{-29.5f, 10.0f}, "TREE_04_OpenCrown_Living", 14.0f, Pi * 1.5f},
	{{-26.0f, 14.5f}, "TREE_03_RoundCrown_Living", 13.0f, Pi * 0.5f},
	{{-29.0f, 19.0f}, "TREE_02_Columnar_Living", 18.0f, Pi},
	{{-21.5f, 18.5f}, "TREE_05_Weeping_Living", 14.0f, Pi * 0.5f},
	{{-16.0f, -28.5f}, "TREE_03_RoundCrown_Living", 18.0f, Pi * 1.5f},
	{{-13.0f, -31.0f}, "TREE_02_Columnar_Living", 13.0f, Pi},
	{{-10.0f, -25.5f}, "TREE_01_Umbrella_Living", 15.0f, Pi * 0.5f},
	{{-7.0f, -31.5f}, "TREE_04_OpenCrown_Living", 16.0f, Pi},
	{{-3.5f, -27.0f}, "TREE_02_Columnar_Living", 19.0f, Pi * 1.5f},
	{{0.5f, -24.0f}, "TREE_05_Weeping_Living", 12.0f, Pi * 0.5f},
	{{3.0f, -31.5f}, "TREE_03_RoundCrown_Living", 15.0f, Pi},
	{{6.5f, -23.5f}, "TREE_01_Umbrella_Living", 18.0f, Pi * 1.5f},
	{{10.5f, -27.0f}, "TREE_05_Weeping_Living", 14.0f, Pi},
	{{14.5f, -24.5f}, "TREE_04_OpenCrown_Living", 16.0f, Pi * 0.5f},
	{{19.5f, -28.0f}, "TREE_02_Columnar_Living", 20.0f, Pi},
	{{17.5f, -19.5f}, "TREE_03_RoundCrown_Living", 13.0f, Pi * 1.5f},
	{{-22.0f, -32.0f}, "TREE_01_Umbrella_Living", 12.0f, Pi * 0.5f},
	{{-2.0f, -18.0f}, "TREE_02_Columnar_Living", 19.0f, Pi * 1.0f},
	{{10.0f, -18.0f}, "TREE_03_RoundCrown_Living", 17.0f, Pi * 1.5f},
	{{-8.0f, -18.0f}, "TREE_04_OpenCrown_Living", 15.0f, Pi * 0.5f},
	{{4.0f, -18.0f}, "TREE_05_Weeping_Living", 13.0f, Pi * 1.0f},
	{{-20.0f, 14.0f}, "TREE_01_Umbrella_Living", 20.0f, Pi * 1.5f},
	{{12.0f, -32.0f}, "TREE_02_Columnar_Living", 18.0f, Pi * 0.5f},
	{{-20.0f, -2.0f}, "TREE_03_RoundCrown_Living", 16.0f, Pi * 1.0f},
	{{20.0f, -32.0f}, "TREE_04_OpenCrown_Living", 14.0f, Pi * 1.5f},
	{{-12.0f, -18.0f}, "TREE_05_Weeping_Living", 12.0f, Pi * 0.5f},
	{{-18.0f, -32.0f}, "TREE_01_Umbrella_Living", 19.0f, Pi * 1.0f},
	{{-26.0f, 0.0f}, "TREE_02_Columnar_Living", 17.0f, Pi * 1.5f},
	{{14.0f, -18.0f}, "TREE_03_RoundCrown_Living", 15.0f, Pi * 0.5f},
	{{-8.0f, -22.0f}, "TREE_04_OpenCrown_Living", 13.0f, Pi * 1.0f},
	{{-18.0f, -18.0f}, "TREE_05_Weeping_Living", 20.0f, Pi * 1.5f},
	{{-20.0f, 6.0f}, "TREE_01_Umbrella_Living", 18.0f, Pi * 0.5f},
	{{-32.0f, 4.0f}, "TREE_02_Columnar_Living", 16.0f, Pi * 1.0f},
	{{-14.0f, -26.0f}, "TREE_03_RoundCrown_Living", 14.0f, Pi * 1.5f},
	{{-2.0f, -22.0f}, "TREE_04_OpenCrown_Living", 12.0f, Pi * 0.5f},
	{{-32.0f, 12.0f}, "TREE_05_Weeping_Living", 19.0f, Pi * 1.0f},
	{{-32.0f, 20.0f}, "TREE_01_Umbrella_Living", 17.0f, Pi * 1.5f},
	{{-10.0f, -32.0f}, "TREE_02_Columnar_Living", 15.0f, Pi * 0.5f},
	{{-4.0f, -32.0f}, "TREE_03_RoundCrown_Living", 13.0f, Pi * 1.0f},
	{{16.0f, -32.0f}, "TREE_04_OpenCrown_Living", 20.0f, Pi * 1.5f},
	{{-20.0f, 10.0f}, "TREE_05_Weeping_Living", 18.0f, Pi * 0.5f},
	{{4.0f, -22.0f}, "TREE_01_Umbrella_Living", 16.0f, Pi * 1.0f},
	{{20.0f, -18.0f}, "TREE_02_Columnar_Living", 14.0f, Pi * 1.5f},
	{{-12.0f, -28.0f}, "TREE_03_RoundCrown_Living", 12.0f, Pi * 0.5f},
	{{-28.0f, -2.0f}, "TREE_04_OpenCrown_Living", 19.0f, Pi * 1.0f},
	{{-22.0f, 0.0f}, "TREE_05_Weeping_Living", 17.0f, Pi * 1.5f},
	{{2.0f, -20.0f}, "TREE_01_Umbrella_Living", 15.0f, Pi * 0.5f},
	{{6.0f, -20.0f}, "TREE_02_Columnar_Living", 13.0f, Pi * 1.0f},
	{{-6.0f, -20.0f}, "TREE_03_RoundCrown_Living", 20.0f, Pi * 1.5f},
	{{-10.0f, -20.0f}, "TREE_04_OpenCrown_Living", 18.0f, Pi * 0.5f},
	{{12.0f, -20.0f}, "TREE_05_Weeping_Living", 16.0f, Pi * 1.0f},
	{{6.0f, -32.0f}, "TREE_01_Umbrella_Living", 14.0f, Pi * 1.5f},
	{{2.0f, -28.0f}, "TREE_02_Columnar_Living", 12.0f, Pi * 0.5f},
	{{6.0f, -28.0f}, "TREE_03_RoundCrown_Living", 19.0f, Pi * 1.0f},
	{{-30.0f, 6.0f}, "TREE_04_OpenCrown_Living", 17.0f, Pi * 1.5f},
	{{-26.0f, 10.0f}, "TREE_05_Weeping_Living", 15.0f, Pi * 0.5f},
	{{-30.0f, 14.0f}, "TREE_01_Umbrella_Living", 13.0f, Pi * 1.0f},
	{{-6.0f, -28.0f}, "TREE_02_Columnar_Living", 20.0f, Pi * 1.5f},
	{{8.0f, -26.0f}, "TREE_03_RoundCrown_Living", 18.0f, Pi * 0.5f},
	{{14.0f, -22.0f}, "TREE_04_OpenCrown_Living", 16.0f, Pi * 1.0f},
	{{-22.0f, 16.0f}, "TREE_05_Weeping_Living", 14.0f, Pi * 1.5f},
	{{18.0f, -26.0f}, "TREE_01_Umbrella_Living", 12.0f, Pi * 0.5f},
	{{-28.0f, 8.0f}, "TREE_02_Columnar_Living", 19.0f, Pi * 1.0f},
	{{-28.0f, 16.0f}, "TREE_03_RoundCrown_Living", 17.0f, Pi * 1.5f},
	{{0.0f, -32.0f}, "TREE_04_OpenCrown_Living", 15.0f, Pi * 0.5f},
	{{14.0f, -30.0f}, "TREE_05_Weeping_Living", 13.0f, Pi * 1.0f},
	{{18.0f, -30.0f}, "TREE_01_Umbrella_Living", 20.0f, Pi * 1.5f},
};

bool IsNoctisUrban(float x, float y)
{
	return x >= -19.0f && y >= -17.0f;
}

// Keep the small interactables on open streets outside the building sight lines.
const WorldPoint TerminalPosition = {-17.0f, 12.0f};
const WorldPoint TutorialRecordPositions[] = {
	{19.0f, -13.0f}, {-11.0f, 12.0f}, {14.0f, 11.0f}};
const WorldPoint SignalPosition = {-12.0f, 16.0f};
const WorldPoint CorePosition = {16.0f, 15.0f};
const WorldPoint TutorialPersonalShipDockPosition = {-28.0f, -28.0f};
const WorldPoint FirstLevelPersonalShipDockPosition = {-57.0f, -57.0f};
const WorldPoint TutorialPersonalShipCockpitPosition = {-28.0f, -25.0f};
const WorldPoint FirstLevelPersonalShipCockpitPosition = {-57.0f, -54.0f};
const WorldPoint AsterionWitnessPosition = {0.0f, 16.0f};
const WorldPoint NoctisSpacePosition = {-650.0f, 300.0f};
const WorldPoint ErebusSpacePosition = {-950.0f, 1600.0f};
// Campaign region IDs are shared by travel, landing, and quest progression.
const struct CampaignPlanetVisual
{
	const char* mesh;
	float scale;
} CampaignPlanets[] = {
	{"PLANET_noctis", 42.0f}, {"PLANET_erebus", 50.0f},
	{"PLANET_galactic_center", 56.0f}, {"PLANET_asterion", 50.0f},
	{"PLANET_vesper", 44.0f}, {"PLANET_helios", 46.0f}
};
// Match the length of the horizontal projection axis (1, -1, 0).
const float CampaignPlanetHeightScale = 1.22474487f;
const float CampaignPlanetSizeMultiplier = 3.0f;
const float SpaceViewScale = 0.72f;

float PlanetVisualRadiusInWorld(int index)
{
	return CampaignPlanets[index].scale * CampaignPlanetSizeMultiplier *
		1.41421356f / SpaceViewScale;
}
const WorldPoint FirstLevelWeaponPosition = {-1.5f, 0.0f};
const WorldPoint SpaceBoundaryCenter = {0.0f, 1625.0f};
const float SpaceBoundaryHalfWidth = 3100.0f;
const float SpaceBoundaryHalfHeight = 3600.0f;
const size_t SpaceAsteroidCount = 75;
const bool SpaceAsteroidsEnabled = false;
const float AsteroidMeshScale = 0.85f;

const char* AsteroidMesh(float radius)
{
	const char* meshes[] = {"asteroid_a", "asteroid_b", "asteroid_c", "asteroid_d"};
	return meshes[static_cast<int>(std::fabs(radius)) % 4];
}

float QuantizeMeshFacing(float angle)
{
	const float directionStep = Pi / 8.0f;
	return std::round(angle / directionStep) * directionStep;
}

float EstimatedGlyphWidth(wchar_t character)
{
	if (character == L' ' || character == L'\t')
		return 6.0f;
	if (character == L'M' || character == L'W' || character == L'm' || character == L'w')
		return 17.0f;
	return character < 128 ? 11.0f : 18.0f;
}

float EstimatedTextWidth(const std::wstring& text)
{
	float width = 0.0f;
	for (size_t characterIndex = 0; characterIndex < text.size(); ++characterIndex)
		width += EstimatedGlyphWidth(text[characterIndex]);
	return width;
}

std::vector<std::wstring> WrapTextToWidth(const std::wstring& text, float maximumWidth)
{
	std::vector<std::wstring> lines;
	std::wstring currentLine;
	float currentWidth = 0.0f;
	for (size_t characterIndex = 0; characterIndex < text.size(); ++characterIndex)
	{
		const wchar_t character = text[characterIndex];
		if (character == L'\n')
		{
			lines.push_back(currentLine);
			currentLine.clear();
			currentWidth = 0.0f;
			continue;
		}

		const float glyphWidth = EstimatedGlyphWidth(character);
		if (!currentLine.empty() && currentWidth + glyphWidth > maximumWidth)
		{
			lines.push_back(currentLine);
			currentLine.clear();
			currentWidth = 0.0f;
			if (character == L' ' || character == L'\t')
				continue;
		}
		currentLine.push_back(character);
		currentWidth += glyphWidth;
	}
	if (!currentLine.empty() || lines.empty())
		lines.push_back(currentLine);
	return lines;
}

std::string ToUtf8(const std::wstring& text)
{
	if (text.empty())
		return std::string();
	const int requiredBytes =
		WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), NULL, 0, NULL, NULL);
	if (requiredBytes <= 0)
		return std::string();
	std::string utf8(static_cast<size_t>(requiredBytes), '\0');
	WideCharToMultiByte(CP_UTF8,
		0,
		text.c_str(),
		static_cast<int>(text.size()),
		&utf8[0],
		requiredBytes,
		NULL,
		NULL);
	return utf8;
}

std::string JsonEscape(const std::string& value)
{
	std::ostringstream escaped;
	for (size_t index = 0; index < value.size(); ++index)
	{
		const unsigned char character = static_cast<unsigned char>(value[index]);
		switch (character)
		{
			case '"': escaped << "\\\""; break;
			case '\\': escaped << "\\\\"; break;
			case '\b': escaped << "\\b"; break;
			case '\f': escaped << "\\f"; break;
			case '\n': escaped << "\\n"; break;
			case '\r': escaped << "\\r"; break;
			case '\t': escaped << "\\t"; break;
			default:
				if (character < 0x20)
				{
					const char hex[] = "0123456789abcdef";
					escaped << "\\u00" << hex[(character >> 4) & 0x0f] << hex[character & 0x0f];
				}
				else
					escaped << static_cast<char>(character);
		}
	}
	return escaped.str();
}

std::string JsonString(const std::string& value)
{
	return "\"" + JsonEscape(value) + "\"";
}

std::string JsonString(const std::wstring& value)
{
	return JsonString(ToUtf8(value));
}

enum ProjectileOwnerType
{
	ProjectileOwnerPlayer,
	ProjectileOwnerSurvivor,
	ProjectileOwnerVoid
};

enum MuzzleFlashType
{
	MuzzleBallistic,
	MuzzleArmorPiercing,
	MuzzlePlasma
};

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

const wchar_t* SurvivorRoleName(int pattern, bool afterVictory)
{
	switch (pattern)
	{
	case LevelSurvivor::WarWearyRefugeePattern: return L"전쟁에 지친 난민";
	case LevelSurvivor::WarWearySoldierPattern: return L"살육에 지친 병사";
	case LevelSurvivor::DisillusionedRefugeePattern: return L"승전에 환멸을 느낀 난민";
	case LevelSurvivor::DisillusionedSoldierPattern: return L"전쟁의 허상을 깨달은 병사";
	}
	if (pattern == LevelSurvivor::VesperDirectorPattern)
		return L"도시 책임자";
	if (afterVictory)
	{
		if (pattern == SurvivorFrozen)
			return L"생존자";
		if (pattern == SurvivorTrembling || pattern == SurvivorSearching)
			return L"난민";
		if (pattern == SurvivorHiding)
			return L"승무원";
	}
	const wchar_t* names[] = {
		L"충격 생존자",
		L"공포에 떠는 난민",
		L"은신한 승무원",
		L"가족을 찾는 난민",
		L"의무관",
		L"경비대원",
		L"정비기사",
		L"통신 분석관",
		L"탈영병",
		L"귀환교도",
	};
	return names[pattern % 10];
}

std::wstring PostwarDialogue(int ship, const LevelSurvivor& npc)
{
	static const wchar_t* aftermath[][3] = {
		{L"이 전쟁으로 얻은 게 뭐죠? 우리 집은 지도에서 사라졌어요.", L"배급소에서 돌아오는 배에 빈자리가 많더군요.", L"내일도 그 자리를 그냥 비워 둘 겁니다."},
		{L"총을 내려놨는데 아직도 손이 저려요.", L"명령이 바뀔 때마다 어제 지키던 사람에게 총을 겨눴습니다.", L"다음 점호에는 무기 대신 돌아오지 못한 대원들의 이름을 들고 갈 겁니다."},
		{L"수많은 사람과 생명이 죽었어요. 광장에선 승전가를 틀더군요.", L"그 방송을 끄고 실종자 이름을 한 번만 읽어 줬으면 해요.", L"공허종이 남긴 소리도 기록에 남겨 주세요. 그들도 누군가를 부르고 있었어요."},
		{L"우리에게 먼저 발포하라고 한 사람이 오늘 승리 선언을 읽었습니다.", L"그날 무전 원본을 아직 갖고 있어요.", L"다음에 같은 명령이 내려오면, 이번에는 아무도 모른 척할 수 없게 할 겁니다."}
	};
	if (npc.pattern >= LevelSurvivor::WarWearyRefugeePattern &&
		npc.pattern <= LevelSurvivor::DisillusionedSoldierPattern)
		return aftermath[npc.pattern - LevelSurvivor::WarWearyRefugeePattern][npc.postwarLine % 3];
	struct Exchange
	{
		const wchar_t* greeting;
		const wchar_t* followUp;
		const wchar_t* reflection;
	};
	static const Exchange lines[][3] = {
		{ // Noctis
			{L"불이 들어왔어요! 저기, 언덕 위 집까지 전부요!",
				L"어머니가 길을 찾을 수 있게 현관등은 밤새 켜 둘 거예요.",
				L"어머니는 아직 피난선 명단에 없어요. 그래도 오늘은 불 켜진 창문 사진을 찍어 보냈어요."},
			{L"오늘은 식량 배급 줄에서 누가 노래를 시작했어요. 다들 후렴을 알더라고요.",
				L"가사를 가르쳐 준 친구가 빠졌어요. 그 애 몫은 제가 불렀어요.",
				L"어제는 혼자 그 노래를 끝까지 불러 봤어요. 그 애 목소리가 벌써 잘 기억이 안 나요."},
			{L"대피소 문을 다 열었어요. 이제 마음대로 나가도 된대요.",
				L"집이 있던 자리에 가 봤어요. 우편함이 아직 서 있더군요.",
				L"우편함에 딸애가 입학할 학교에서 온 편지가 있었어요. 아직 봉투를 못 뜯었어요."}},
		{ // Erebus
			{L"소방차가 돌아왔어요! 저 물줄기 좀 봐요. 애들이 그 밑에서 뛰어놀아요.",
				L"저 애들, 오늘 처음으로 사이렌 소리를 듣고 밖으로 뛰어나왔어요.",
				L"저도 같이 뛰어가고 싶은데, 새 의족으로는 아직 저 턱을 못 넘어요. 오늘은 여기서 볼래요."},
			{L"승전 방송이 나올 때 병동에선 퇴원할 사람 이름을 불렀습니다.",
				L"명부 한 장이면 되더군요. 입원할 때는 열두 장이었는데.",
				L"퇴원한 뒤에도 밤마다 없어진 왼손이 아파요. 손을 좀 펴고 싶은데, 그게 안 돼요."},
			{L"다들 광장에 갔어요. 난 저 벽에 붙은 실종 전단부터 떼려고요.",
				L"비가 오면 얼굴이 번져요. 안에서 말렸다가 다시 붙여야죠.",
				L"아들이 실종된 지 벌써 네 해예요. 전단에 있는 얼굴로 알아볼 수 있을까요?"}},
		{ // Central ruin
			{L"해냈다! 우리가 지켰어! 전 대원, 이제 집에 가도 된다!",
				L"교대조가 올 때까지 기다리던 버릇이 남았나 봐요. 발이 안 떨어지네요.",
				L"집에 간다고 아내한테 메시지를 썼어요. 보낼 곳이 없다는 걸 다 쓰고 나서야 깨달았어요."},
			{L"다들 환호하길래 나도 소리쳤어요. 옆에서 늘 더 크게 소리치던 녀석이 있었는데.",
				L"그 녀석 무전기는 아직 켜 뒀어요. 잠깐만 더요.",
				L"그 녀석 어머니한테 뭐라고 하죠? 마지막으로 한 말이 엄마 좀 불러 달라는 거였어요."},
			{L"파동이 닿기 직전에 한 마리가 작은 놈들 위에 몸을 덮었어요.",
				L"보고서에 적을 칸이 없더군요. 그래서 뒷장에 그렸습니다.",
				L"눈을 감으면 그 작은 놈들이 보여요. 그래서 요 며칠은 해가 뜰 때까지 그림만 그렸어요."}},
		{ // Asterion
			{L"복구반입니다. 첫 교전 영상에서 잘려 나간 앞부분을 찾았어요.",
				L"먼저 발포한 쪽은 우리였어요. 내일 광장에서 원본을 상영할 겁니다.",
				L"영상 첫머리에 들리는 노크 소리, 제 동료예요. 제가 문을 열어 줬다면 살았을까요?"},
			{L"기록실에 공허종의 교신이 남아 있어요. 같은 음절이 열일곱 번 반복돼요.",
				L"마지막에 작은 목소리가 한 번 답해요. 그 뒤로는 아무 소리도 없어요.",
				L"저도 피난선에 탄 동생을 밤새 저렇게 불렀어요. 저는 끝내 답을 못 들었고요."},
			{L"진료소에서 사람 이름이 적힌 팔찌를 수습하고 있어요.",
				L"글자가 지워진 건 따로 뒀어요. 안쪽에 날짜가 남은 것도 있거든요.",
				L"오늘 아침엔 제가 채워 준 팔찌가 나왔어요. 그 애한테 내일 보자고 했는데."}},
		{ // Vesper
			{L"검문소를 걷어 냈어요. 오늘은 신분증 없이도 다리를 건널 수 있어요.",
				L"강 건너 사는 누나가 저녁 먹으러 오래요. 걸어서 십 분인데 삼 년이 걸렸네요.",
				L"누나가 우리 막내 몫까지 수저를 놨대요. 다리가 막힌 동안 무슨 일이 있었는지 아직 말 못 했어요."},
			{L"광장에 승전 깃발이 모자라서 침대 시트까지 꺼냈어요.",
				L"남은 천으로는 돌아오지 못한 사람들 이름을 걸 거예요.",
				L"남편 이름을 다 꿰맸는데도 바늘을 못 놓겠어요. 한 땀만 더 뜨면 될 것 같아서요."},
			{L"그때는 소문만 듣고 당신이 탄 배를 돌려보내라고 했어요.",
				L"이번엔 내가 직접 본 것만 증언하려고요. 당신이 한 일도, 우리가 한 일도.",
				L"내가 밀고한 이웃은 아직 안 돌아왔어요. 그 집 아이가 매일 나한테 아버지 소식을 물어요."}},
		{ // Helios
			{L"네 진입로 전부 개방! 첫 차가 들어옵니다. 빵을 가득 실었어요!",
				L"저 냄새 맡아 봐요. 화약 냄새 말고 다른 게 다 나네요.",
				L"한 조각만 먹고 나머지는 주머니에 넣었어요. 내일도 빵이 온다는 말을 아직은 못 믿겠어요."},
			{L"오늘 저녁 점호는 내가 맡았어요. 대답이 없는 이름도 끝까지 불렀습니다.",
				L"마지막엔 다 같이 대답했어요. 여기 있다고.",
				L"제 이름을 부를 차례가 오면 목이 막힙니다. 그날 저만 걸어서 돌아왔거든요."},
			{L"방어벽을 허물고 있어요. 돌 하나마다 동료들 낙서가 나와요.",
				L"이 돌은 학교 계단에 쓸 겁니다. 이름이 보이는 쪽을 위로 놓고요.",
				L"저기 삐뚤어진 글씨가 제 동생 거예요. 어제는 그 돌 앞에 앉아 한참을 울었어요."}}
	};
	const auto& exchange = lines[ship][static_cast<size_t>(npc.survivorId) % 3];
	const wchar_t* line = exchange.greeting;
	if (npc.postwarLine == 1)
		line = exchange.followUp;
	else if (npc.postwarLine == 2)
		line = exchange.reflection;
	return std::wstring(SurvivorRoleName(npc.pattern, true)) + L" · " + line;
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
								   : L"귀환교도: 공허종의 기억 속에서도 우리와 같은 공포를 느꼈습니다.";
	}
}

float Clamp(float value, float minimum, float maximum)
{
	return value < minimum ? minimum : (value > maximum ? maximum : value);
}

float Length(float x, float y)
{
	return std::sqrt(x * x + y * y);
}

std::string ElitePoseMesh(const Enemy& enemy)
{
	if (enemy.kind == VoidKind::Queen)
	{
		if (enemy.emergePoseTime >= 0.0f)
			return "VOID_Queen_Emerge_" + std::to_string(std::min(QueenEmergeFrameCount - 1,
				static_cast<int>(enemy.emergePoseTime * QueenBurrowFrameRate)));
		if (enemy.burrowPoseTime >= 0.0f)
			return "VOID_Queen_Burrow_" + std::to_string(std::min(QueenBurrowFrameCount - 1,
				static_cast<int>(enemy.burrowPoseTime * QueenBurrowFrameRate)));
		if (enemy.attackPoseTime >= 0.0f)
			return "VOID_Queen_Attack_" + std::to_string(std::min(16, static_cast<int>(enemy.attackPoseTime * 15.001f)));
		return "VOID_Queen_Walk_" + std::to_string(enemy.moving ?
			std::min(15, static_cast<int>(enemy.walkPoseTime * 15.0f)) : 0);
	}
	const bool heavy = enemy.kind == VoidKind::Heavy;
	const std::string name = heavy ? "VOID_Shellbreaker" : "VOID_Quillcaster";
	if (enemy.health <= 0)
		return name;
	if (enemy.attackPoseTime >= 0.0f)
	{
		const float strike = heavy ? 15.0f : 11.0f;
		const float frames[] = {1.0f, 4.0f, 7.0f, (7.0f + strike) * 0.5f,
			strike, strike + 3.0f, strike + 7.0f, 26.0f, 30.0f};
		const float frame = 1.0001f + enemy.attackPoseTime * 30.0f;
		size_t pose = 0;
		while (pose < 8 && frame >= frames[pose + 1])
			++pose;
		return name + "_Attack_" + std::to_string(pose);
	}
	if (enemy.moving)
	{
		const float duration = heavy ? 1.2f : 0.8f;
		const int pose = static_cast<int>(std::fmod(enemy.walkPoseTime, duration) * 12.0f / duration);
		return name + "_Walk_" + std::to_string(std::min(11, pose));
	}
	return name;
}

std::string QuadrupedRunMesh(const Enemy& enemy)
{
	return "void_run_" + std::to_string(std::min(11, static_cast<int>(enemy.walkPoseTime * 30.0f)));
}

bool HasNearbyLivingVoidCount(const std::vector<Enemy>& enemies, WorldPoint center,
	float radius, int requiredCount)
{
	const float radiusSquared = radius * radius;
	int count = 0;
	for (const Enemy& enemy : enemies)
	{
		const float dx = enemy.position.x - center.x;
		const float dy = enemy.position.y - center.y;
		if (enemy.active && enemy.health > 0 && dx * dx + dy * dy <= radiusSquared &&
			++count == requiredCount)
			return true;
	}
	return false;
}

float DistanceToSegment(
	const WorldPoint& point, const WorldPoint& segmentStart, const WorldPoint& segmentEnd)
{
	float segmentX = segmentEnd.x - segmentStart.x;
	float segmentY = segmentEnd.y - segmentStart.y;
	float lengthSquared = segmentX * segmentX + segmentY * segmentY;
	if (lengthSquared <= 0.0001f)
		return Length(point.x - segmentStart.x, point.y - segmentStart.y);

	float projection =
		((point.x - segmentStart.x) * segmentX + (point.y - segmentStart.y) * segmentY) /
		lengthSquared;
	projection = Clamp(projection, 0.0f, 1.0f);
	float closestX = segmentStart.x + segmentX * projection;
	float closestY = segmentStart.y + segmentY * projection;
	return Length(point.x - closestX, point.y - closestY);
}

float VoidBodyYaw(WorldPoint direction)
{
	return QuantizeMeshFacing(std::atan2(direction.y, direction.x) + ModelForwardAxisCorrection);
}

bool HitsVoidBody(const Enemy& enemy, WorldPoint start, WorldPoint end, float padding = 0.0f)
{
	const float yaw = VoidBodyYaw(enemy.facingDirection);
	const float cosine = std::cos(yaw);
	const float sine = std::sin(yaw);
	const auto local = [&](WorldPoint point) {
		const float x = point.x - enemy.position.x;
		const float y = point.y - enemy.position.y;
		return WorldPoint{(x * cosine + y * sine) / (enemy.bodyHalfWidth + padding),
			(-x * sine + y * cosine) / (enemy.bodyHalfHeight + padding)};
	};
	return DistanceToSegment({0.0f, 0.0f}, local(start), local(end)) <= 1.0f;
}

bool HitsEnemy(const Enemy& enemy, const Projectile& projectile)
{
	if (enemy.bodyHalfWidth > 0.0f && enemy.bodyHalfHeight > 0.0f)
		return HitsVoidBody(enemy, projectile.previousPosition, projectile.position);
	return Length(projectile.position.x - enemy.position.x, projectile.position.y - enemy.position.y) < 0.55f;
}

bool ResolveObstacleMesh(InteriorObjectType type, const char*& meshName, float& scale)
{
	meshName = NULL;
	scale = 19.0f;
	switch (type)
	{
		case HullWall:
			meshName = "ship_wall_clean";
			scale = WallMeshScale;
			break;
		case ControlConsole:
			meshName = "ship_console";
			scale = 24.0f;
			break;
		case MedicalPod:
			meshName = "ship_medbed";
			scale = 23.0f;
			break;
		case PowerRelay:
			meshName = "ship_power";
			scale = 21.0f;
			break;
		case EngineModule:
			meshName = "ship_engine";
			scale = 23.0f;
			break;
		case CoolantPipe:
			meshName = "ship_prop_pipe_rack";
			scale = 9.1f;
			break;
		case CargoCrate:
			meshName = "ship_prop_cargo";
			scale = 13.4f;
			break;
	}
	return meshName != NULL;
}

ScreenPoint Rotate(float x, float y, float angle, float centerX, float centerY)
{
	const float cosine = std::cos(angle);
	const float sine = std::sin(angle);
	ScreenPoint point = {centerX + x * cosine - y * sine, centerY + x * sine + y * cosine};
	return point;
}

void DrawRotatedRect(PrototypeRenderer* renderer,
	float x,
	float y,
	float width,
	float height,
	float angle,
	float r,
	float g,
	float b,
	float alpha)
{
	ScreenPoint p0 = Rotate(-width * 0.5f, -height * 0.5f, angle, x, y);
	ScreenPoint p1 = Rotate(width * 0.5f, -height * 0.5f, angle, x, y);
	ScreenPoint p2 = Rotate(width * 0.5f, height * 0.5f, angle, x, y);
	ScreenPoint p3 = Rotate(-width * 0.5f, height * 0.5f, angle, x, y);
	renderer->DrawQuad(p0, p1, p2, p3, r, g, b, alpha);
}

void DrawMuzzleSparks(PrototypeRenderer* renderer,
	float x,
	float y,
	float angle,
	MuzzleFlashType flashType,
	float progress)
{
	const float directionX = std::cos(angle);
	const float directionY = std::sin(angle);
	const float perpendicularX = -directionY;
	const float perpendicularY = directionX;
	float red = 1.0f;
	float green = 0.68f;
	float blue = 0.16f;
	if (flashType == MuzzleArmorPiercing)
	{
		green = 0.20f;
		blue = 0.06f;
	}
	else if (flashType == MuzzlePlasma)
	{
		red = 0.18f;
		green = 0.88f;
		blue = 1.0f;
	}

	const float clampedProgress = Clamp(progress, 0.0f, 1.0f);
	const float fade = 1.0f - clampedProgress;
	const float flameLength = 24.0f + fade * 7.0f;
	const float flameWidth = 6.0f + fade * 3.0f;
	const ScreenPoint flameBaseA = {
		x + perpendicularX * flameWidth, y + perpendicularY * flameWidth};
	const ScreenPoint flameBaseB = {
		x - perpendicularX * flameWidth, y - perpendicularY * flameWidth};
	const ScreenPoint flameTip = {
		x + directionX * flameLength, y + directionY * flameLength};
	renderer->DrawTriangle(
		flameBaseA, flameBaseB, flameTip, red, green, blue, 0.82f * fade);

	const float sparkOffsets[] = {-0.62f, -0.34f, -0.14f, 0.18f, 0.39f, 0.67f};
	for (int sparkIndex = 0; sparkIndex < 6; ++sparkIndex)
	{
		const float sparkAngle = angle + sparkOffsets[sparkIndex];
		const float sparkDirectionX = std::cos(sparkAngle);
		const float sparkDirectionY = std::sin(sparkAngle);
		const float sparkPerpendicularX = -sparkDirectionY;
		const float sparkPerpendicularY = sparkDirectionX;
		const float sparkLength = 11.0f + static_cast<float>((sparkIndex * 7) % 9) + fade * 8.0f;
		const float sparkWidth = sparkIndex % 2 == 0 ? 1.8f : 1.2f;
		const float sparkTravel =
			clampedProgress * (8.0f + static_cast<float>(sparkIndex % 3) * 4.0f);
		const float sparkX = x + sparkDirectionX * sparkTravel;
		const float sparkY = y + sparkDirectionY * sparkTravel;
		const ScreenPoint sparkBaseA = {sparkX + sparkPerpendicularX * sparkWidth,
			sparkY + sparkPerpendicularY * sparkWidth};
		const ScreenPoint sparkBaseB = {sparkX - sparkPerpendicularX * sparkWidth,
			sparkY - sparkPerpendicularY * sparkWidth};
		const ScreenPoint sparkTip = {sparkX + sparkDirectionX * sparkLength,
			sparkY + sparkDirectionY * sparkLength};
		renderer->DrawTriangle(sparkBaseA,
			sparkBaseB,
			sparkTip,
			std::min(1.0f, red + 0.18f),
			std::min(1.0f, green + 0.12f),
			std::min(1.0f, blue + 0.10f),
			0.74f * fade);
	}
}

const char* ProjectileMesh(const Projectile& projectile)
{
	if (projectile.ownerType == ProjectileOwnerVoid)
		return "void_venom_quill";
	return projectile.charged ? "projectile_plasma_bolt" :
		(projectile.ownerType == ProjectileOwnerSurvivor
			? "projectile_armor_piercing" : "projectile_ballistic");
}

float ProjectileMeshScale(const Projectile& projectile)
{
	if (projectile.ownerType == ProjectileOwnerVoid)
		return 44.0f;
	return projectile.charged ? 95.0f :
		(projectile.ownerType == ProjectileOwnerSurvivor ? 125.0f : 140.0f);
}

float ProjectileMeshYaw(const Projectile& projectile)
{
	if (projectile.ownerType == ProjectileOwnerVoid)
	{
		// The authored quill tip points along local -Y.
		return std::atan2(projectile.velocity.x, -projectile.velocity.y);
	}
	return std::atan2(projectile.velocity.y, projectile.velocity.x) + ModelForwardAxisCorrection;
}

void DrawProjectileVisual(const ModelLibrary& modelLibrary,
	PrototypeRenderer* renderer,
	const Projectile& projectile,
	float x,
	float y)
{
	modelLibrary.DrawMesh(renderer, ProjectileMesh(projectile), x, y,
		ProjectileMeshScale(projectile), ProjectileMeshYaw(projectile));
}
} // namespace

Game::Game(PrototypeRenderer* renderer)
	: m_Renderer(renderer),
	  m_MonitoringServer(new LocalMonitoringServer()),
	  m_MonitoringPublishTimer(0.0f),
	  m_MonitoringSequence(0),
	  m_MonitoringMapRevision(0),
	  m_EnemyAiTimeMs(0.0),
	  m_SurvivorAiTimeMs(0.0),
	  m_ProjectileCollisionTimeMs(0.0),
	  m_MonitoringJsonTimeMs(0.0),
	  m_MonitoringPayloadBytes(0)
{
	Reset();
	if (m_MonitoringServer->Start(8787))
	{
		m_MonitoringServer->SetMapJson(m_MonitoringMapJson);
		PublishMonitoringState(0.0f, true);
	}
}

Game::~Game()
{
	if (m_MonitoringServer != NULL)
	{
		m_MonitoringServer->Stop();
		delete m_MonitoringServer;
		m_MonitoringServer = NULL;
	}
}

void Game::Reset()
{
	m_VoidAssaultClusterRatio = 0.25f;
	m_VoidAssaultTimer = 0.0f;
	m_NextVoidPortal = 0;
	m_NoctisCombatCleared = false;
	for (GroundState& state : m_GroundStates)
		state = {};
	m_AsterionWitnessHeard = false;
	m_AsterionRouteComplete = false;
	ResetKillProgress();
	for (auto& progress : m_CampaignGround)
		progress = {};
	m_Mode = OnFoot;
	m_LevelVoidGatheringRules = {};
	m_LevelVoidPopulationLimits = {};
	m_Quest = FindCore;
	m_Paused = false;
	m_CoreRecovered = false;
	m_NoctisSystemsOnline = false;
	m_ErebusSystemsOnline = false;
	for (int recordIndex = 0; recordIndex < 3; ++recordIndex)
		m_TutorialRecordOrder[recordIndex] = -1;
	m_SignalChecked = false;
	m_MedicalDroneUsed = false;
	std::memset(m_Keys, 0, sizeof(m_Keys));
	std::memset(m_KeyPressed, 0, sizeof(m_KeyPressed));
	std::memset(m_SpecialKeys, 0, sizeof(m_SpecialKeys));
	m_MousePressed = false;
	m_MouseX = m_Renderer->Width() / 2;
	m_MouseY = m_Renderer->Height() / 2;
	m_Player = {-23.0f, -28.0f};
	m_LastMoveDirection = {1.0f, 0.0f};
	m_PlayerHealth = 100.0f;
	m_PlayerDeathTimer = 0.0f;
	m_AttackCooldown = 0.0f;
	m_AttackFlash = 0.0f;
	m_LastPlayerShotCharged = false;
	m_DodgeCooldown = 0.0f;
	m_DodgeTimer = 0.0f;
	m_DamageCooldown = 0.0f;
	m_TotalTime = 0.0f;
	m_PlayerHitFlashUntil = 0.0f;
	m_PlayerMoving = false;
	m_ReloadTimer = 0.0f;
	m_Projectiles.clear();
	m_ExperienceOrbs.clear();
	m_LevelWeaponCollected = true;
	m_ShotsFired = 0;
	m_PlayerLevel = 1;
	m_AmmoInMagazine = MagazineCapacity();
	m_Experience = 0;
	m_ExperienceToNextLevel = ExperienceRequiredForNextLevel();
	m_StatPoints = (m_PlayerLevel - 1) * StatPointsPerLevel;
	m_Firepower = 1;
	m_Agility = 1;
	m_Vitality = 1;
	m_PlayerMaxHealth = 100.0f;
	m_LevelUpFlash = 0.0f;
	for (int engineIndex = 0; engineIndex < ErebusEngineCount; ++engineIndex)
		m_LevelEngineActive[engineIndex] = false;
	m_LevelControlPosition = {0.0f, 0.0f};
	// 127 x 127 is approximately eight times the walkable design area of the old 45 x 45 map.
	m_FirstLevelSize = 0;
	m_LevelSeed = static_cast<unsigned int>(std::time(NULL));
	m_FirstLevelTiles.clear();
	m_FirstLevelFloorVisuals.clear();
	m_FirstLevelWallVisuals.clear();
	m_StoryDocuments.clear();
	m_LevelSurvivors.clear();
	if (!m_ModelLibrary.IsLoaded() && m_ModelLibrary.Load())
		PrecacheGameplayMeshes();
	m_HeavyVoidFootprint = BuildMeshCollision(0.0f, 0.0f, "VOID_Shellbreaker",
		EliteVoidMeshScale, 0.0f, 2.0f, 2.0f);
	CacheNoctisBuildingCollisions();
	m_ShipPosition = {0.0f, 0.0f};
	m_PreviousShipPosition = m_ShipPosition;
	m_ShipVelocity = {0.0f, 0.0f};
	m_ShipAngle = ShipUpHeading;
	m_ShipHealth = 100.0f;
	m_ShipImpactFlash = 0.0f;
	m_TransitionTimer = 0.0f;
	m_AsteroidSpawnCounter = 0;
	m_CurrentShip = 0;
	m_TravelDestinationShip = 1;
	m_Message = L"노크티스 착륙장 · 숲길을 지나 정전된 도시를 조사하십시오.";
	m_MessageTimer = 6.0f;
	m_Dialogue.clear();
	m_DialogueSpeakerPosition = m_Player;
	m_MonitoringPublishTimer = 0.0f;
	m_DialogueTimer = 0.0f;

	m_Obstacles.clear();

	m_LevelInteriorProps.clear();

	m_Enemies.clear();
	const WorldPoint voidSpawns[] = {
		{-21.0f, -18.0f}, {1.0f, -2.0f}, {13.0f, 8.0f},
		{19.0f, 17.0f}, {-15.0f, 5.0f}
	};
	for (const WorldPoint& spawn : voidSpawns)
		m_Enemies.push_back({spawn, 2, false, 0.0f, spawn,
			static_cast<float>(m_Enemies.size()) * 1.05f});

	m_NeutralNpcs.clear();
	m_NeutralNpcs.push_back({{-11.0f, -10.0f}, true, 0.0f, -1, false, 0.0f});
	m_NeutralNpcs.push_back({{11.0f, -10.0f}, true, 1.7f, -1, false, 0.0f});
	m_NeutralNpcs.push_back({{-11.0f, 10.0f}, false, 0.8f, 0, false, 3.0f});
	m_NeutralNpcs.push_back({{16.5f, -16.0f}, false, 2.4f, 1, false, 3.0f});

	// Survivors are scattered across the streets and outskirts.
	m_TutorialSurvivors.clear();
	m_TutorialSurvivors.push_back(
		{{-14.0f, -10.0f}, 100, false, SurvivorFrozen, 3, 0.35f, 0.0f, 0.0f, {-14.0f, -10.0f}, false, false, {1.0f, 0.0f}, -1});
	m_TutorialSurvivors.push_back(
		{{-3.0f, -13.0f}, 101, false, SurvivorTrembling, 3, 0.70f, 0.0f, 0.0f, {-3.0f, -13.0f}, false, false, {1.0f, 0.0f}, -1});
	m_TutorialSurvivors.push_back(
		{{13.0f, -10.0f}, 102, false, SurvivorSearching, 3, 0.48f, 0.0f, 0.0f, {13.0f, -10.0f}, false, false, {1.0f, 0.0f}, -1});
	m_TutorialSurvivors.push_back(
		{{-10.0f, 14.0f}, 103, false, SurvivorMedic, 3, 0.42f, 0.0f, 0.0f, {-10.0f, 14.0f}, false, false, {1.0f, 0.0f}, -1});
	m_TutorialSurvivors.push_back(
		{{10.0f, 13.0f}, 104, false, SurvivorMechanic, 3, 0.55f, 0.0f, 0.0f, {10.0f, 13.0f}, false, false, {1.0f, 0.0f}, -1});
	m_TutorialSurvivors.push_back(
		{{13.5f, 17.0f}, 105, false, SurvivorGuard, 3, 0.82f, 0.0f, 1.2f, {13.5f, 17.0f}, false, false, {1.0f, 0.0f}, -1});
	std::vector<WorldPoint> reserved = {m_Player, TerminalPosition, SignalPosition,
		CorePosition, NoctisRelayEntrance, TutorialPersonalShipCockpitPosition};
	for (const WorldPoint& record : TutorialRecordPositions)
		reserved.push_back(record);
	auto placeOnStreet = [this, &reserved](WorldPoint origin)
	{
		for (int ring = 0; ring <= 56; ++ring)
		{
			for (int dy = -ring; dy <= ring; ++dy)
			{
				for (int dx = -ring; dx <= ring; ++dx)
				{
					if (std::max(std::abs(dx), std::abs(dy)) != ring)
						continue;
					const WorldPoint candidate = {origin.x + dx, origin.y + dy};
					if (!CanMoveTo(candidate.x, candidate.y, 0.85f))
						continue;
					const bool overlaps = std::any_of(reserved.begin(), reserved.end(),
						[&candidate](const WorldPoint& point) {
							return Length(candidate.x - point.x, candidate.y - point.y) < 2.0f;
						});
					if (overlaps)
						continue;
					reserved.push_back(candidate);
					return candidate;
				}
			}
		}
		reserved.push_back(origin);
		return origin;
	};
	for (NeutralNpc& npc : m_NeutralNpcs)
		npc.position = placeOnStreet(npc.position);
	for (LevelSurvivor& npc : m_TutorialSurvivors)
		npc.homePosition = npc.position = placeOnStreet(npc.position);
	for (Enemy& enemy : m_Enemies)
		enemy.homePosition = enemy.position = placeOnStreet(enemy.position);
	CreateVoidPortals();
	AssignSurvivorSquads(m_TutorialSurvivors);

	m_Asteroids.clear();
	if (SpaceAsteroidsEnabled)
	{
		m_Asteroids.resize(SpaceAsteroidCount);
		for (size_t i = 0; i < m_Asteroids.size(); ++i)
			RespawnAsteroid(m_Asteroids[i], i);
	}
	m_CurrentShip = 0;
	m_TravelDestinationShip = m_CurrentShip;
	m_ShipPosition = FixedShipPosition(m_CurrentShip);
	m_PreviousShipPosition = m_ShipPosition;
	m_GroundStates[0].visited = true;
	RebuildMonitoringMapCache();
	ShowEntryObjective();
}

void Game::Resize(int width, int height)
{
	m_Renderer->Resize(width, height);
}

void Game::KeyDown(unsigned char key)
{
	if (!m_Keys[key])
		m_KeyPressed[key] = true;
	m_Keys[key] = true;
}

void Game::KeyUp(unsigned char key)
{
	m_Keys[key] = false;
}

void Game::SpecialDown(int key)
{
	if (key >= 0 && key < 512)
		m_SpecialKeys[key] = true;
}

void Game::SpecialUp(int key)
{
	if (key >= 0 && key < 512)
		m_SpecialKeys[key] = false;
}

void Game::MouseMove(int x, int y)
{
	m_MouseX = x;
	m_MouseY = y;
}

void Game::MouseButton(int button, int state)
{
	if (button == GameMouseLeftButton && state == GameMouseButtonDown)
		m_MousePressed = true;
}

class Game::BuildingRenderer
{
public:
	static bool IsBuilding(const std::string& mesh)
	{
		return mesh.compare(0, 5, "CITY_") == 0;
	}

	static float Yaw(const std::string& mesh)
	{
		return mesh.compare(0, sizeof("CITY_04_PowerPlant_") - 1, "CITY_04_PowerPlant_") == 0 ? Pi : 0.0f;
	}

	static void Draw(Game& game, const InteriorPropPlacement& prop, float hitFlashUntil = 0.0f)
	{
		const float yaw = Yaw(prop.meshName) + prop.rotation;
		float halfWidth = 0.0f, halfHeight = 0.0f;
		if (!game.m_ModelLibrary.GetMeshHalfExtents(prop.meshName, yaw, halfWidth, halfHeight))
			return;
		const Obstacle footprint = game.BuildMeshCollision(prop.position.x, prop.position.y,
			prop.meshName, prop.scale, yaw, prop.halfWidth, prop.halfHeight);
		const auto ground = game.WorldToScreen(prop.position.x, prop.position.y);
		const float span = footprint.halfWidth + footprint.halfHeight;
		const float roof = prop.scale * game.m_ModelLibrary.GetGroundedMeshHeight(prop.meshName, 62.0f / prop.scale);
		const float horizontal = game.m_Renderer->Width() * 0.5f + TileWidth;
		const float vertical = game.m_Renderer->Height() * 0.5f + TileWidth;
		if (std::fabs(ground.x) > horizontal + span * TileWidth * 0.5f ||
			ground.y - span * TileHeight * 0.5f > vertical ||
			ground.y + span * TileHeight * 0.5f + roof < -vertical)
			return;
		game.m_VisibleScenery.push_back({prop.position, prop.meshName, prop.scale, yaw,
			footprint.halfWidth, footprint.halfHeight});
		game.CreateSceneActor("CityBuilding", prop.position.x, prop.position.y, 0.0f, 1,
			prop.position.x + prop.position.y + span,
			[&game, prop, yaw, hitFlashUntil](const ActorTransform& transform)
			{
				const ScopedHitFlash flash(game.m_Renderer, hitFlashUntil, game.m_TotalTime, 0.93f, 1.0f, 0.72f);
				const auto groundPoint = game.WorldToScreen(transform.x, transform.y);
				game.m_ModelLibrary.DrawMesh(game.m_Renderer, prop.meshName,
					groundPoint.x, groundPoint.y, prop.scale, yaw);
			})->SetVisible(true);
	}
};

void Game::DrawPurifierBuilding()
{
	const auto& progress = m_CampaignGround[2];
	BuildingRenderer::Draw(*this, {{0.0f, 0.0f}, "CITY_Purifier", 30.0f, 0.0f,
		progress.purifierFootprint.halfWidth, progress.purifierFootprint.halfHeight},
		progress.purifierHitFlashUntil);
}

void Game::PrecacheGameplayMeshes()
{
	for (const CampaignPlanetVisual& planet : CampaignPlanets)
		m_ModelLibrary.PrecacheMesh(planet.mesh, planet.scale * CampaignPlanetSizeMultiplier,
			0.0f, 0.0f, CampaignPlanetHeightScale);
	for (const NoctisTreePlacement& tree : NoctisTrees)
		m_ModelLibrary.PrecacheMesh(tree.mesh, tree.scale, tree.yaw);
	for (const NoctisBuilding& building : NoctisBuildings)
	{
		m_ModelLibrary.PrecacheMesh(building.unpoweredMesh, NoctisBuildingScale,
			BuildingRenderer::Yaw(building.unpoweredMesh));
		m_ModelLibrary.PrecacheMesh(building.poweredMesh, NoctisBuildingScale,
			BuildingRenderer::Yaw(building.poweredMesh));
	}
	const float directionStep = Pi / 8.0f;
	for (int directionIndex = -8; directionIndex <= 12; ++directionIndex)
	{
		const float direction = static_cast<float>(directionIndex) * directionStep;
		m_ModelLibrary.PrecacheMesh("humanoid_soldier", 18.0f, direction);
		m_ModelLibrary.PrecacheMesh("humanoid_armed_body", 18.0f, direction);
		m_ModelLibrary.PrecacheMesh("void_quadruped", 17.0f, direction);
	}
	for (int directionIndex = -8; directionIndex < 8; ++directionIndex)
	{
		m_ModelLibrary.PrecacheMesh("replacement_weapon_arms",
			18.0f,
			0.0f,
			static_cast<float>(directionIndex) * directionStep);
	}

	m_ModelLibrary.PrecacheMesh("ship_console", 24.0f);
	m_ModelLibrary.PrecacheMesh("ship_prop_cargo", 13.4f);
	m_ModelLibrary.PrecacheMesh("ship_prop_locker", 9.2f);
	m_ModelLibrary.PrecacheMesh("ship_prop_workbench", 10.3f);
	m_ModelLibrary.PrecacheMesh("ship_prop_bunk", 8.6f);
	m_ModelLibrary.PrecacheMesh("ship_prop_galley", 8.9f);
	m_ModelLibrary.PrecacheMesh("ship_prop_air_scrubber", 10.3f);
	m_ModelLibrary.PrecacheMesh("ship_prop_vent", 11.2f);
	m_ModelLibrary.PrecacheMesh("ship_prop_pipe_rack", 9.1f);
	m_ModelLibrary.PrecacheMesh("ship_prop_emergency", 9.9f);
	m_ModelLibrary.PrecacheMesh("ship_prop_shelf", 8.9f);
	m_ModelLibrary.PrecacheMesh("ship_prop_cable_reel", 22.3f);
	m_ModelLibrary.PrecacheMesh("ship_prop_ceiling_light", 22.2f);
	m_ModelLibrary.PrecacheMesh("replacement_medical_terminal", 18.0f);
	m_ModelLibrary.PrecacheMesh("replacement_medical_hologram", 16.0f);
	m_ModelLibrary.PrecacheMesh("replacement_aux_engine", 35.0f);
	m_ModelLibrary.PrecacheMesh("replacement_magazine", 25.0f);
	m_ModelLibrary.PrecacheMesh("replacement_magazine_effect", 32.0f);
	m_ModelLibrary.PrecacheMesh("replacement_document_unread", 25.0f);
	m_ModelLibrary.PrecacheMesh("replacement_document_read", 25.0f);
	m_ModelLibrary.DrawMesh(nullptr, PersonalShipMesh, 0.0f, 0.0f, 26.0f,
		PlayerShipUpMeshYaw, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, false, nullptr, true);
	m_ModelLibrary.PrecacheMesh("replacement_tutorial_record_0", 18.0f);
	m_ModelLibrary.PrecacheMesh("replacement_tutorial_record_1", 18.0f);
	m_ModelLibrary.PrecacheMesh("replacement_tutorial_record_2", 18.0f);
	m_ModelLibrary.PrecacheMesh("replacement_nav_core_marker", 24.0f);
	m_ModelLibrary.PrecacheMesh("replacement_rescue_signal", 22.0f);
	m_ModelLibrary.PrecacheMesh("replacement_warning_effect", 24.0f);
	m_ModelLibrary.PrecacheMesh("replacement_cockpit_status_active", 34.0f);
	m_ModelLibrary.PrecacheMesh("replacement_cockpit_status_infected", 34.0f);
	m_ModelLibrary.PrecacheMesh("humanoid_soldier", 18.0f, 1.57f);
}

void Game::Update(float deltaSeconds)
{
	m_EnemyAiTimeMs = 0.0;
	m_SurvivorAiTimeMs = 0.0;
	m_ProjectileCollisionTimeMs = 0.0;
	m_MonitoringJsonTimeMs = 0.0;
	m_MonitoringPayloadBytes = 0;
	deltaSeconds = Clamp(deltaSeconds, 0.0f, 0.05f);
	if (m_KeyPressed[27])
		m_Paused = !m_Paused;
	if (m_Mode == Complete && (m_KeyPressed['r'] || m_KeyPressed['R']))
	{
		Reset();
		return;
	}

	if (!m_Paused)
	{
		m_TotalTime += deltaSeconds;
		if ((m_Mode == OnFoot || m_Mode == FirstLevel) && !PurificationComplete())
			m_Enemies.erase(std::remove_if(m_Enemies.begin(), m_Enemies.end(), [&](const Enemy& enemy) {
				return (enemy.corpseExpiresAt >= 0.0f && m_TotalTime >= enemy.corpseExpiresAt) ||
					(enemy.dissolveStartedAt >= 0.0f &&
						m_TotalTime - enemy.dissolveStartedAt >= VoidDeathDissolveSeconds);
			}), m_Enemies.end());
		for (ExperienceOrb& orb : m_ExperienceOrbs)
			orb.life -= deltaSeconds;
		m_ExperienceOrbs.erase(
			std::remove_if(m_ExperienceOrbs.begin(), m_ExperienceOrbs.end(),
				[](const ExperienceOrb& orb) { return orb.life <= 0.0f; }),
			m_ExperienceOrbs.end());
		m_AttackCooldown = std::max(0.0f, m_AttackCooldown - deltaSeconds);
		m_AttackFlash = std::max(0.0f, m_AttackFlash - deltaSeconds);
		m_DodgeCooldown = std::max(0.0f, m_DodgeCooldown - deltaSeconds);
		m_DodgeTimer = std::max(0.0f, m_DodgeTimer - deltaSeconds);
		m_DamageCooldown = std::max(0.0f, m_DamageCooldown - deltaSeconds);
		m_ShipImpactFlash = std::max(0.0f, m_ShipImpactFlash - deltaSeconds);
		m_LevelUpFlash = std::max(0.0f, m_LevelUpFlash - deltaSeconds);
		m_MessageTimer = std::max(0.0f, m_MessageTimer - deltaSeconds);
		m_DialogueTimer = std::max(0.0f, m_DialogueTimer - deltaSeconds);
		if (m_ReloadTimer > 0.0f)
		{
			m_ReloadTimer -= deltaSeconds;
			if (m_ReloadTimer <= 0.0f)
			{
				m_AmmoInMagazine = MagazineCapacity();
				SetMessage(L"탄창 교체 완료.", 1.2f);
			}
		}

		bool waitingForPlayerRespawn = false;
		if (m_PlayerHealth <= 0.0f && (m_Mode == OnFoot || m_Mode == FirstLevel))
		{
			waitingForPlayerRespawn = true;
			if (m_Mode == FirstLevel && m_CurrentShip == 5 && !PurificationComplete())
				RestartHelios(L"패배 · 플레이어가 사망했습니다. 첫 진입로부터 다시 시작합니다.");
			else if (m_CurrentShip == 2 && m_CampaignGround[2].failed)
			{
				if (m_TotalTime >= m_CampaignGround[2].failedRestartAt)
				{
					m_CampaignGround[2] = {};
					m_Enemies.clear();
					m_VoidPortals.clear();
					m_LevelSurvivors.clear();
					m_LevelInteriorProps.clear();
					m_Projectiles.clear();
					m_ExperienceOrbs.clear();
					m_NextVoidPortal = 0;
					m_VoidAssaultTimer = 0.0f;
					m_PlayerDeathTimer = 0.0f;
					RestoreDefenseEntry();
					m_DamageCooldown = m_ReloadTimer = m_DodgeTimer = m_AttackFlash = 0.0f;
					m_DialogueTimer = 0.0f;
					m_AmmoInMagazine = MagazineCapacity();
					m_Player = {FirstLevelPersonalShipDockPosition.x + 5.0f, FirstLevelPersonalShipDockPosition.y};
					GenerateCampaignGround();
					RebuildMonitoringMapCache();
					ShowEntryObjective();
				}
			}
			else if (m_PlayerDeathTimer <= 0.0f)
			{
				m_PlayerDeathTimer = m_CurrentShip == 2 ? 15.0f : 1.35f;
				SetMessage(m_CurrentShip == 2 ? L"전투복 생체 신호 소실. 15초 후 우주선에서 복귀합니다." :
					L"전투복 생체 신호 소실. 의료 비콘이 회수 중입니다.", 4.0f);
			}
			else
			{
				m_PlayerDeathTimer -= deltaSeconds;
				if (m_PlayerDeathTimer <= 0.0f && !(m_CurrentShip == 2 && m_CampaignGround[2].failed))
				{
					const WorldPoint dock = m_CurrentShip == 5 ? HeliosDockPosition() :
						m_Mode == FirstLevel ? FirstLevelPersonalShipDockPosition :
						TutorialPersonalShipDockPosition;
					m_Player = {dock.x + 5.0f, dock.y};
					ResetKillProgress();
					m_PlayerHealth = m_PlayerMaxHealth;
					if (m_CurrentShip == 2)
					{
						m_CampaignGround[2].respawnNoticeUntil = m_TotalTime + 4.0f;
						m_DamageCooldown = 1.0f;
					}
					if (m_Mode != FirstLevel)
					{
						for (size_t i = 0; i < m_Enemies.size(); ++i)
						{
							if (m_Enemies[i].health <= 0)
								continue;
							if (m_Enemies[i].health != 2)
								m_Enemies[i].healthBarUntil = m_TotalTime + 3.0f;
							m_Enemies[i].health = 2;
							m_Enemies[i].active = true;
						}
					}
					SetMessage(L"의료 비콘이 전투복을 복구했습니다.", 2.5f);
				}
			}
		}

		if (!waitingForPlayerRespawn && m_Mode == OnFoot)
			UpdateOnFoot(deltaSeconds);
		else if (!waitingForPlayerRespawn && m_Mode == ShipControl)
			UpdateShip(deltaSeconds);
		else if (!waitingForPlayerRespawn && m_Mode == Transition)
		{
			m_TransitionTimer += deltaSeconds;
			if (m_TransitionTimer >= 1.4f)
			{
				m_CurrentShip = m_TravelDestinationShip;
				m_ShipPosition = FixedShipPosition(m_CurrentShip);
				m_PreviousShipPosition = m_ShipPosition;
				m_ShipVelocity = {0.0f, 0.0f};

				if (m_CurrentShip != 0)
				{
					m_Mode = FirstLevel;
					m_Quest = PurificationComplete() ? QuestComplete : ExploreErebus;
					if (m_GroundStates[m_CurrentShip].visited)
						SwapGroundState(m_CurrentShip);
					else if (m_CurrentShip == 1)
						GenerateFirstLevel();
					else if (m_CurrentShip == 3)
						GenerateAsterion();
					else
						GenerateCampaignGround();
					if (PurificationComplete() && m_CurrentShip != 2)
					{
						if (!m_GroundStates[m_CurrentShip].visited)
						{
							PurifyRegion(m_Enemies, m_VoidPortals);
							PrepareLiberatedRegion(m_CurrentShip, m_LevelSurvivors, m_StoryDocuments);
						}
						PlacePortalRemains();
						PopulatePlanetAftermath();
					}
					m_GroundStates[m_CurrentShip].visited = true;
					const WorldPoint dock = m_CurrentShip == 5 ? HeliosDockPosition() :
						FirstLevelPersonalShipDockPosition;
					m_Player = {dock.x + 5.0f, dock.y};
					RebuildMonitoringMapCache();
					m_LevelWeaponCollected = true;
					if (m_CurrentShip == 2 || m_CurrentShip == 5)
						CaptureDefenseEntry();
					ShowEntryObjective();
				}
				else if (!PurificationComplete() && m_CurrentShip == 0 && m_Quest == ReturnToNoctis)
				{
					m_Mode = OnFoot;
					SwapGroundState(0);
					m_LevelVoidGatheringRules = {};
					m_Quest = BoardPersonalShipToStation;
					m_Player = {-23.0f, -28.0f};
					SetMessage(L"노크티스 착륙장으로 귀환했습니다. 개인 우주선으로 은하계의 중심 폐허 행성 항로를 선택하십시오.", 5.0f);
				}
				else if (m_CurrentShip == 0)
				{
					m_Mode = OnFoot;
					SwapGroundState(0);
					if (PurificationComplete())
					{
						PlacePortalRemains();
						PopulatePlanetAftermath();
					}
					m_GroundStates[0].visited = true;
					m_Player = {-23.0f, -28.0f};
					m_Quest = PurificationComplete() ? QuestComplete :
						m_NoctisSystemsOnline ? BoardPersonalShipToErebus :
						m_CoreRecovered ? ActivateNoctisSystems : FindCore;
					RebuildMonitoringMapCache();
					ShowEntryObjective();
				}
			}
		}
		else if (m_Mode == FirstLevel && (!waitingForPlayerRespawn ||
			(m_CurrentShip == 2 && !m_CampaignGround[2].failed)))
			UpdateFirstLevel(deltaSeconds);
	}

	PublishMonitoringState(deltaSeconds);
	unsigned int activeEnemyCount = 0;
	for (size_t index = 0; index < m_Enemies.size(); ++index)
		if (m_Enemies[index].active && m_Enemies[index].health > 0)
			++activeEnemyCount;
	const std::vector<LevelSurvivor>& activeSurvivorSet =
		m_Mode == FirstLevel ? m_LevelSurvivors : m_TutorialSurvivors;
	unsigned int activeSurvivorCount = 0;
	for (size_t index = 0; index < activeSurvivorSet.size(); ++index)
		if (activeSurvivorSet[index].health > 0.0f)
			++activeSurvivorCount;
	m_Renderer->SetGameUpdateMetrics(m_EnemyAiTimeMs,
		m_SurvivorAiTimeMs,
		m_ProjectileCollisionTimeMs,
		m_MonitoringJsonTimeMs,
		m_MonitoringPayloadBytes,
		static_cast<unsigned int>(m_Projectiles.size()),
		activeEnemyCount,
		activeSurvivorCount);

	std::memset(m_KeyPressed, 0, sizeof(m_KeyPressed));
	m_MousePressed = false;
}

WorldPoint Game::FixedShipPosition(int shipIndex) const
{
	if (shipIndex == 1)
		return ErebusSpacePosition;
	if (shipIndex == 2)
		return Level05CentralRuinProfile().spacePosition;
	if (shipIndex == 3)
		return Level02AsterionProfile().spacePosition;
	if (shipIndex == 4)
		return Level03VesperProfile().spacePosition;
	if (shipIndex == 5)
		return Level04HeliosProfile().spacePosition;
	return NoctisSpacePosition;
}

const wchar_t* Game::FixedShipName(int shipIndex) const
{
	if (shipIndex == 1)
		return L"에레보스";
	if (shipIndex == 2)
		return Level05CentralRuinProfile().name;
	if (shipIndex == 3)
		return Level02AsterionProfile().name;
	if (shipIndex == 4)
		return Level03VesperProfile().name;
	if (shipIndex == 5)
		return Level04HeliosProfile().name;
	return L"노크티스";
}

void Game::ShowEntryObjective()
{
	m_EntryObjective = ObjectiveText();
	m_EntryObjectiveUntil = m_TotalTime + 5.0f;
}

void Game::ReadFieldRecord(StoryDocument& document, const wchar_t* const* records)
{
	if (!document.read)
	{
		document.readingOrder = static_cast<int>(std::count_if(m_StoryDocuments.begin(),
			m_StoryDocuments.end(), [](const StoryDocument& record) { return record.read; }));
		document.read = true;
	}
	SetDialogue(records[document.readingOrder], document.position, 14.0f);
}

void Game::InteractWithErebus()
{
	if (m_CurrentShip == 2 || m_CurrentShip >= 4)
	{
		InteractCampaignGround();
		return;
	}
	if (m_CurrentShip == 3)
	{
		const wchar_t* records[] = {
			L"대피 명단 · 봉쇄 첫날: 제2병동 환자 열일곱 명이 착륙장까지 왔다. 구조선은 군 수송 화물을 싣고 떠났고, 명단에는 환자 전원이 탑승했다고 적혔다.",
			L"진료 일지 · 봉쇄 사흘째: 보라색 조직이 폐광 배수로를 따라 병동까지 번졌다. 환자들은 침식이 시작되기 전부터 밤마다 채굴 장비 소리를 들었다고 했다.",
			L"복구된 현장 영상: 정찰대가 경계 표식을 치운 뒤 둥지에 들어갔다. 영상 속 공허종은 알을 옮기고 있었다. 첫 발포음 직전에 인간 측 무전에서 진입 승인 암호가 들린다.",
			L"송신기 메모: 영상 사본과 환자 증언을 베스퍼 관제소에 보냈다. 영상이 끊긴 뒤 살아남은 공허종 한 개체가 피난로에 머물고 있다. 그날의 나머지는 그 개체가 봤을 것이다."};
		static_assert(sizeof(records) / sizeof(records[0]) == AsterionRecordCount,
			"Every Asterion record needs text");
		for (StoryDocument& document : m_StoryDocuments)
			if (IsNear(document.position, 1.6f))
			{
				ReadFieldRecord(document, records);
				return;
			}
		if (!PurificationComplete() && IsNear(AsterionWitnessPosition, 2.0f))
		{
			m_AsterionWitnessHeard = true;
			SetDialogue(L"공허종 증언자: 너희는 경계 너머를 빈 땅이라 불렀다. 그곳에는 우리 새끼들이 있었다.",
				AsterionWitnessPosition, 8.0f);
			return;
		}
		return;
	}
	for (auto& document : m_StoryDocuments)
	{
		if (!IsNear(document.position, 1.6f))
			continue;
		const wchar_t* records[] = {
			L"경비 교대 일지: 새벽 교대 직전 외곽 녹지에 공허종이 모였다. 관제는 첫 교전이 시내에서 시작됐다고 했지만, 경비대가 들은 첫 총성은 항로 경계 너머에서 났다.",
			L"피난민 구술: 봉쇄선에서 손을 들었는데 경비대가 발포했다. 내 앞에 있던 사람은 우리 도시의 정비복을 입고 있었다.",
			L"의무 기록: 가장 이른 부상 접수는 공허종 침입 경보보다 40분 앞선다. 첫 환자 셋에게서 아군 표준탄 파편을 제거했다.",
			L"수송 명세: 경계를 넘어갔던 정찰대가 냉장 화물 두 상자를 들여왔다. 내용물은 공허종 표본이었다. 출처 칸은 긁혀 있고 수령 서명만 남아 있다.",
			L"관제 음성 복원: 철수 지시로 분류된 전파에서 진입 허가 암호가 복원됐다. 목적 좌표는 당시 지도에 공허종 영역으로 표시돼 있었다.",
			L"기록 담당자 메모: 전투 시작 시각을 침입 경보 이후로 고치라는 지시가 왔다. 수정 전 영상과 부상자 명부를 복사했지만, 현지 단말에서는 영상이 열리지 않는다.",
			L"긴급 통신: 아스테리온 의료 시설이 원본 영상과 명부를 수신했다. 이곳의 기록만으로 선제 공격을 확정할 수 없다. 원본을 찾으려면 아스테리온으로 가야 한다."};
		static_assert(sizeof(records) / sizeof(records[0]) == ErebusRecordCount,
			"Every Erebus record needs text");
		ReadFieldRecord(document, records);
		return;
	}
	for (auto& npc : m_LevelSurvivors)
		if (npc.health > 0 && !npc.confused && IsNear(npc.position, 1.4f))
		{
			SetDialogue(L"생존자: 불길이 번지고 있어요. 저 사람들은 우리까지 적으로 봐요.",
				npc.position, 4.0f);
			return;
		}
}

int Game::NearbyPostwarSpeaker() const
{
	if (!PurificationComplete() || (m_Mode != FirstLevel && m_Mode != OnFoot))
		return -1;
	const auto& people = m_Mode == OnFoot ? m_TutorialSurvivors : m_LevelSurvivors;
	float closest = 1.6f;
	int speaker = -1;
	for (size_t i = 0; i < people.size(); ++i)
	{
		const auto& npc = people[i];
		if (npc.health <= 0.0f || npc.guardReportAt > m_TotalTime)
			continue;
		const float distance = Length(npc.position.x - m_Player.x, npc.position.y - m_Player.y);
		if (distance <= closest)
		{
			closest = distance;
			speaker = static_cast<int>(i);
		}
	}
	return speaker;
}

void Game::PrepareLiberatedRegion(int ship, std::vector<LevelSurvivor>& survivors,
	std::vector<StoryDocument>& documents)
{
	int next = static_cast<int>(std::count_if(documents.begin(), documents.end(),
		[](const StoryDocument& record) { return record.readingOrder >= 0; }));
	for (auto& record : documents)
	{
		if (record.readingOrder < 0)
			record.readingOrder = next++;
		record.read = true;
	}

	// Asterion has no living human residents before the recovery team arrives.
	if (ship == 3)
	{
		for (int i = 0; i < 3; ++i)
		{
			const WorldPoint point = {-50.0f, -60.0f + i * 3.0f};
			survivors.push_back({point, 900 + i, false,
				i == 2 ? SurvivorMedic : SurvivorSignalAnalyst, 3.0f, 0.0f, 0.0f, 0.0f,
				point, false, false, {-1.0f, 0.0f}, -1});
		}
	}
	for (auto& npc : survivors)
	{
		npc.postwarLine = 0;
		npc.fear = npc.fleeUntil = npc.fireCooldown = 0.0f;
		npc.confused = false;
		npc.squadId = -1;
	}
}

void Game::CompleteCampaign()
{
	m_Quest = QuestComplete;
	m_NoctisCombatCleared = m_CoreRecovered = m_NoctisSystemsOnline = true;
	m_ErebusSystemsOnline = m_SignalChecked = true;
	m_AsterionRouteComplete = m_AsterionWitnessHeard = true;
	for (bool& active : m_LevelEngineActive)
		active = true;
	int next = static_cast<int>(std::count_if(m_TutorialRecordOrder, m_TutorialRecordOrder + 3,
		[](int order) { return order >= 0; }));
	for (int& order : m_TutorialRecordOrder)
		if (order < 0)
			order = next++;
	for (auto& npc : m_NeutralNpcs)
	{
		npc.talked = false;
		npc.hostileFireCooldown = 0.0f;
	}
	ResetKillProgress();
	m_CampaignGround[5].entrance = 4;
	m_CampaignGround[5].reported = true;
	for (int ship = 0; ship < 6; ++ship)
	{
		auto& progress = m_CampaignGround[ship];
		progress.complete = true;
		progress.started = false;
		progress.hostile = false;
		if (ship == 2)
		{
			PrepareLiberatedRegion(ship, m_LevelSurvivors, m_StoryDocuments);
			PopulateFinaleAftermath();
			continue;
		}
		auto& state = m_GroundStates[ship];
		if (!state.visited)
			continue;
		PurifyRegion(state.enemies, state.portals);
		PrepareLiberatedRegion(ship, ship == 0 ? m_TutorialSurvivors : state.survivors,
			state.documents);
	}
}

WorldPoint Game::BoardingPosition() const
{
	if (m_CurrentShip == 0)
		return TutorialPersonalShipCockpitPosition;
	if (m_CurrentShip == 5)
	{
		const WorldPoint dock = HeliosDockPosition();
		return {dock.x, dock.y + 3.0f};
	}
	return FirstLevelPersonalShipCockpitPosition;
}

void Game::PurifyRegion(std::vector<Enemy>& enemies, std::vector<VoidPortal>& portals)
{
	enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](const Enemy& enemy) {
		return enemy.corpseExpiresAt >= 0.0f || enemy.dissolveStartedAt >= 0.0f;
	}), enemies.end());
	for (Enemy& enemy : enemies)
	{
		enemy.active = false;
		enemy.health = 0;
		enemy.moving = false;
		enemy.healthBarUntil = enemy.hitFlashUntil = 0.0f;
	}
	for (VoidPortal& portal : portals)
	{
		portal.health = 0;
		portal.healthBarUntil = portal.hitFlashUntil = 0.0f;
		portal.rebuildRemaining = 0.0f;
	}
}

void Game::PlacePortalRemains()
{
	// Some regions have only portals until their first spawn timer expires.
	if (!m_Enemies.empty())
		return;
	for (const VoidPortal& portal : m_VoidPortals)
	{
		for (int i = 0; i < 8; ++i)
		{
			const float angle = (i + portal.size) * Pi * 0.25f;
			const WorldPoint facing = {std::cos(angle), std::sin(angle)};
			const float offset = 2.0f + portal.size;
			const WorldPoint point = {portal.position.x + facing.x * offset,
				portal.position.y + facing.y * offset};
			const bool walkable = m_Mode == FirstLevel ?
				IsFirstLevelAreaWalkable(point.x, point.y, 0.5f) : CanMoveTo(point.x, point.y, 0.5f);
			if (!walkable)
				continue;
			Enemy corpse{point, 0, false, 0.0f, point, angle, facing, false};
			corpse.kind = portal.size == 3 ? VoidKind::Heavy :
				portal.size == 2 ? VoidKind::Ranged : VoidKind::Quadruped;
			m_Enemies.push_back(corpse);
			break;
		}
	}
}

int Game::DepartureDestination() const
{
	if (PurificationComplete())
		return m_CurrentShip;
	switch (m_CurrentShip)
	{
	case 0:
		return m_Quest == BoardPersonalShipToStation ? 2 : 1;
	case 1:
		return AllStoryDocumentsRead() ? 3 : 0;
	case 3:
		return AllStoryDocumentsRead() && m_AsterionWitnessHeard ? 4 : 1;
	case 4:
		return m_CampaignGround[4].complete ? 5 : 3;
	case 5:
		return m_CampaignGround[5].reported ? 2 : 4;
	default:
		return -1;
	}
}

void Game::BeginPersonalShipTravel(int destinationShip)
{
	if (destinationShip < 0)
	{
		SetMessage(L"정화 장치 방어를 완료한 뒤 출항할 수 있습니다.", 3.0f);
		return;
	}
	if (m_CurrentShip == 3 && destinationShip == 4)
		m_AsterionRouteComplete = true;
	m_DialogueTimer = 0.0f;
	SwapGroundState(m_CurrentShip);
	m_GroundStates[m_CurrentShip].visited = true;
	m_Projectiles.clear();
	m_ExperienceOrbs.clear();
	m_TravelDestinationShip = destinationShip;
	m_ShipPosition = FixedShipPosition(m_CurrentShip);
	m_PreviousShipPosition = m_ShipPosition;
	m_ShipVelocity = {0.0f, 0.0f};
	m_ShipAngle = ShipUpHeading;
	m_Mode = ShipControl;
	SetMessage(PurificationComplete() ?
		L"자유 비행 · 방향키로 이동하고 원하는 행성 근처에서 E를 누르십시오." :
		L"개인 우주선 출항. 방향키로 조종하고 목적지 근처에서 E를 누르십시오.", 5.0f);
}

void Game::SwapGroundState(int ship)
{
	auto& state = m_GroundStates[ship];
	std::swap(state.size, m_FirstLevelSize);
	std::swap(state.nextPortal, m_NextVoidPortal);
	std::swap(state.assaultTimer, m_VoidAssaultTimer);
	std::swap(state.assaultClusterRatio, m_VoidAssaultClusterRatio);
	std::swap(state.gathering, m_LevelVoidGatheringRules);
	std::swap(state.populationLimits, m_LevelVoidPopulationLimits);
	state.tiles.swap(m_FirstLevelTiles);
	state.props.swap(m_LevelInteriorProps);
	state.enemies.swap(m_Enemies);
	state.portals.swap(m_VoidPortals);
	state.survivors.swap(m_LevelSurvivors);
	state.documents.swap(m_StoryDocuments);
}

bool Game::StoryCorpsePlacement::Place(Game& game, WorldPoint preferred, WorldPoint facing, int role, int searchRadius)
{
	const bool usesLevelMap = game.m_Mode == FirstLevel;
	auto& survivors = usesLevelMap ? game.m_LevelSurvivors : game.m_TutorialSurvivors;
	for (int ring = 0; ring <= searchRadius; ++ring)
		for (int y = -ring; y <= ring; ++y)
			for (int x = -ring; x <= ring; ++x)
			{
				if (std::max(std::abs(x), std::abs(y)) != ring)
					continue;
				const WorldPoint point = {preferred.x + x, preferred.y + y};
				const auto withinSpacing = [&](WorldPoint other, float spacing) {
					return Length(point.x - other.x, point.y - other.y) < spacing;
				};
				const auto nearActor = [&](const auto& actor) { return withinSpacing(actor.position, 1.6f); };
				const bool walkable = usesLevelMap ?
					game.IsFirstLevelAreaWalkable(point.x, point.y, 0.8f) :
					game.CanMoveTo(point.x, point.y, 0.8f);
				if (!walkable || withinSpacing(game.m_Player, 2.0f) ||
					std::any_of(survivors.begin(), survivors.end(), nearActor) ||
					std::any_of(game.m_Enemies.begin(), game.m_Enemies.end(), nearActor) ||
					std::any_of(game.m_StoryDocuments.begin(), game.m_StoryDocuments.end(), nearActor) ||
					(!usesLevelMap && std::any_of(game.m_NeutralNpcs.begin(), game.m_NeutralNpcs.end(), nearActor)) ||
					std::any_of(game.m_VoidPortals.begin(), game.m_VoidPortals.end(),
						[&](const VoidPortal& portal) { return withinSpacing(portal.position, 4.0f); }))
					continue;
				const int id = static_cast<int>(survivors.size());
				survivors.push_back({point, id, false, role, 0.0f, 0.0f, 0.0f, 0.0f,
					point, false, false, facing, -1});
				return true;
			}
	return false;
}

int Game::NearbyLandingPlanet() const
{
	int nearest = -1;
	float closest = 1.0e9f;
	for (int ship = 0; ship < 6; ++ship)
	{
		if (!PurificationComplete() && ship != m_TravelDestinationShip &&
			!m_GroundStates[ship].visited &&
			!(ship == 4 && m_AsterionRouteComplete))
			continue;
		const WorldPoint point = FixedShipPosition(ship);
		const float distance = Length(point.x - m_ShipPosition.x, point.y - m_ShipPosition.y);
		if (distance < closest && distance <= PlanetVisualRadiusInWorld(ship))
		{
			nearest = ship;
			closest = distance;
		}
	}
	return nearest;
}

void Game::CreateVoidPortals()
{
	m_VoidPortals.clear();
	if (m_Mode != FirstLevel)
	{
		m_VoidPortals.emplace_back(WorldPoint{13.0f, 5.0f}, 2, 8.0f, m_ModelLibrary);
		m_Enemies.clear();
		return;
	}
	const size_t stride = m_Mode == FirstLevel ? 8 : 1;
	for (size_t i = 0; i < m_Enemies.size(); i += stride)
	{
		const int size = 1 + static_cast<int>((i / stride) % 3);
		const WorldPoint position = m_Enemies[i].position;
		if (m_Mode == FirstLevel &&
			!IsFirstLevelAreaWalkable(position.x, position.y, 1.36f))
			continue;
		m_VoidPortals.emplace_back(position, size,
			2.0f * (6.0f - size + static_cast<float>(i % 5) * 0.35f), m_ModelLibrary);
	}
	m_Enemies.clear();
}

void Game::UpdateVoidPortals(float deltaSeconds)
{
	if (m_CurrentShip == 2 && (!m_CampaignGround[2].started ||
		m_CampaignGround[2].complete || m_CampaignGround[2].failed))
		return;
	VoidPortal::UpdateAll(*this, deltaSeconds, m_Mode == FirstLevel && m_CurrentShip != 1);
}

void Game::VoidPortal::UpdateAll(Game& game, float deltaSeconds, bool advancedComposition)
{
	auto remaining = game.m_LevelVoidPopulationLimits;
	for (const Enemy& enemy : game.m_Enemies)
		if (enemy.active && enemy.health > 0)
			--remaining.SlotsFor(enemy.kind);
	const size_t firstPortal = game.m_NextVoidPortal;
	for (size_t offset = 0; offset < game.m_VoidPortals.size(); ++offset)
	{
		const size_t index = (firstPortal + offset) % game.m_VoidPortals.size();
		VoidPortal& portal = game.m_VoidPortals[index];
		if (portal.defenseEntrance >= 0)
		{
			const auto& defense = game.m_CampaignGround[5];
			if (!defense.started || defense.entrance != portal.defenseEntrance ||
				defense.elapsed >= CampaignGroundProgress::HeliosDefenseSeconds)
				continue;
		}
		if (portal.health <= 0)
		{
			portal.rebuildRemaining -= deltaSeconds;
			if (portal.rebuildRemaining > 0.0f)
				continue;
			portal.health = portal.MaxHealth();
			portal.timer = 2.0f;
		}
		if (!remaining.perKind && remaining.shared <= 0)
			continue;
		portal.timer -= deltaSeconds;
		if (portal.timer > 0.0f)
			continue;
		bool spawned = false;
		bool hadCapacity = false;
		const int quadrupeds = portal.size + (advancedComposition ? 1 : 0);
		const unsigned int wave = portal.spawnWaves + 1;
		int elites = 0;
		if (advancedComposition && portal.size == 2 && wave % 2 == 0)
			elites = 2;
		if (advancedComposition && portal.size == 3 && wave % 3 == 0)
			elites = 1;
		const int waveSize = quadrupeds + elites;
		for (int i = 0; i < waveSize; ++i)
		{
			const VoidKind kind = i >= elites ? VoidKind::Quadruped :
				portal.size == 2 ? VoidKind::Ranged : VoidKind::Heavy;
			int& slots = remaining.SlotsFor(kind);
			if (slots <= 0)
				continue;
			hadCapacity = true;
			const float angle = game.m_TotalTime + i * (2.0f * Pi / waveSize);
			const float bodyRadius = kind == VoidKind::Heavy ?
				std::max(game.m_HeavyVoidFootprint.halfWidth, game.m_HeavyVoidFootprint.halfHeight) : 0.36f;
			const float radius = (waveSize > 3 ? 2.0f : 1.0f) +
				(kind == VoidKind::Heavy ? bodyRadius : 0.0f);
			const WorldPoint spawn = {portal.position.x + std::cos(angle) * radius,
				portal.position.y + std::sin(angle) * radius};
			const bool walkable = game.m_Mode == FirstLevel
				? game.IsFirstLevelAreaWalkable(spawn.x, spawn.y, bodyRadius)
				: game.CanMoveTo(spawn.x, spawn.y, bodyRadius);
			const float spacing = std::max(0.85f, bodyRadius + 0.36f);
			const auto nearby = [&](const auto& actor) {
				return actor.health > 0 && Length(spawn.x - actor.position.x,
					spawn.y - actor.position.y) < spacing;
			};
			const auto& survivors = game.m_Mode == FirstLevel ? game.m_LevelSurvivors : game.m_TutorialSurvivors;
			if (walkable && !game.IsBlockedByLargeVoid(spawn.x, spawn.y, bodyRadius) &&
				Length(spawn.x - game.m_Player.x, spawn.y - game.m_Player.y) >= spacing &&
				!std::any_of(game.m_Enemies.begin(), game.m_Enemies.end(), nearby) &&
				!std::any_of(survivors.begin(), survivors.end(), nearby) &&
				(game.m_Mode == FirstLevel || !std::any_of(game.m_NeutralNpcs.begin(), game.m_NeutralNpcs.end(), nearby)))
			{
				const int health = kind == VoidKind::Heavy ? HeavyVoidMaxHealth :
					kind == VoidKind::Ranged ? RangedVoidMaxHealth : game.m_Mode == FirstLevel ? 3 : 2;
				game.m_Enemies.push_back({spawn, health, true,
					0.0f, spawn, angle});
				game.m_Enemies.back().kind = kind;
				if (kind == VoidKind::Heavy)
				{
					game.m_Enemies.back().bodyHalfWidth = game.m_HeavyVoidFootprint.halfWidth;
					game.m_Enemies.back().bodyHalfHeight = game.m_HeavyVoidFootprint.halfHeight;
				}
				if (portal.defenseEntrance >= 0)
					game.m_Enemies.back().raidRemaining = 180.0f;
				game.m_Enemies.back().sourcePortal = static_cast<int>(index);
				--slots;
				spawned = true;
				game.m_NextVoidPortal = (index + 1) % game.m_VoidPortals.size();
			}
		}
		// A capped wave still counts toward the portal's next elite rotation.
		if (spawned || !hadCapacity)
		{
			portal.spawnWaves = wave;
			portal.timer = 24.0f - portal.size * 4.0f;
		}
		else
			portal.timer = 1.0f;
	}
}

void Game::VoidPortal::Damage(int amount, float now)
{
	if (invulnerable)
		return;
	health -= amount;
	healthBarUntil = now + 3.0f;
	hitFlashUntil = now + HitFlashDuration;
	if (health <= 0)
		rebuildRemaining = 60.0f;
}

void Game::VoidPortal::DispatchAssault(Game& game, float deltaSeconds)
{
	const float ratio = Clamp(game.m_VoidAssaultClusterRatio, 0.0f, 1.0f);
	if (game.m_VoidAssaultInterval <= 0.0f || ratio <= 0.0f)
		return;
	game.m_VoidAssaultTimer += deltaSeconds;
	if (game.m_VoidAssaultTimer < game.m_VoidAssaultInterval)
		return;
	game.m_VoidAssaultTimer = std::fmod(game.m_VoidAssaultTimer, game.m_VoidAssaultInterval);

	// The first portal registered for each cluster is its center.
	std::vector<size_t> centers;
	for (size_t index = 0; index < game.m_VoidPortals.size(); ++index)
	{
		const auto& portal = game.m_VoidPortals[index];
		if (portal.clusterId < 0 || std::none_of(centers.begin(), centers.end(), [&](size_t center) {
				return game.m_VoidPortals[center].clusterId == portal.clusterId;
			}))
			centers.push_back(index);
	}
	constexpr float rallyRadius = 36.0f;
	std::vector<std::vector<Enemy*>> recruits(centers.size());
	for (Enemy& enemy : game.m_Enemies)
	{
		if (!enemy.active || enemy.health <= 0 || enemy.raidRemaining > 0.0f ||
			enemy.sourcePortal < 0 || static_cast<size_t>(enemy.sourcePortal) >= game.m_VoidPortals.size())
			continue;
		const auto& source = game.m_VoidPortals[enemy.sourcePortal];
		for (size_t i = 0; i < centers.size(); ++i)
		{
			const size_t index = centers[i];
			const auto& center = game.m_VoidPortals[index];
			const bool sameCluster = source.clusterId >= 0 ? source.clusterId == center.clusterId :
				static_cast<size_t>(enemy.sourcePortal) == index;
			if (!sameCluster)
				continue;
			const float dx = enemy.position.x - center.position.x;
			const float dy = enemy.position.y - center.position.y;
			if (dx * dx + dy * dy <= rallyRadius * rallyRadius)
				recruits[i].push_back(&enemy);
			break;
		}
	}

	std::vector<size_t> eligible;
	for (size_t i = 0; i < recruits.size(); ++i)
		if (!recruits[i].empty())
			eligible.push_back(i);
	if (eligible.empty())
		return;

	std::mt19937 random(game.m_LevelSeed ^ static_cast<unsigned int>(game.m_TotalTime * 60.0f));
	const double expected = static_cast<double>(centers.size()) * ratio;
	size_t count = static_cast<size_t>(expected);
	if (std::bernoulli_distribution(expected - static_cast<double>(count))(random))
		++count;
	count = std::min(eligible.size(), std::max<size_t>(1, count));
	std::shuffle(eligible.begin(), eligible.end(), random);
	size_t dispatched = 0;
	for (size_t i = 0; i < count; ++i)
		for (Enemy* enemy : recruits[eligible[i]])
		{
			enemy->raidRemaining = game.m_VoidAssaultInterval * 3.0f;
			++dispatched;
		}
	game.SetMessage(L"공허종 공세 출발 · 군집 " + std::to_wstring(count) +
		L"곳 / " + std::to_wstring(dispatched) + L"기", 4.0f);
}

Game::VoidPortal::VoidPortal(WorldPoint position, int size, float timer,
	const ModelLibrary& models, bool invulnerable)
	: position(position), size(size), health(MaxHealth()), invulnerable(invulnerable), timer(timer)
{
	const float fallbackRadii[] = {0.67f, 1.24f, 1.92f};
	hitHalfWidth = hitHalfHeight = fallbackRadii[size - 1];
	float meshHalfWidth = 0.0f;
	float meshHalfHeight = 0.0f;
	if (models.GetMeshHalfExtents(MeshName(), 0.0f, meshHalfWidth, meshHalfHeight))
	{
		const float meshToWorld = MeshScale() / (TileWidth * 0.5f);
		hitHalfWidth = std::max(0.08f, meshHalfWidth * meshToWorld);
		hitHalfHeight = std::max(0.08f, meshHalfHeight * meshToWorld);
	}
}

const char* Game::VoidPortal::MeshName() const
{
	const char* meshes[] = {"VOID_Emergence_Ring", "VOID_Emergence_Branch",
		"VOID_Emergence_Cave"};
	return meshes[size - 1];
}

float Game::VoidPortal::MeshScale() const
{
	const float scales[] = {14.0f, 25.0f, 38.0f};
	return scales[size - 1];
}

bool Game::VoidPortal::IsHitBy(const WorldPoint& start, const WorldPoint& end) const
{
	if (health <= 0)
		return false;

	// Normalize the ground-plane ellipse to a unit circle for the swept test.
	const WorldPoint localStart = {(start.x - position.x) / hitHalfWidth,
		(start.y - position.y) / hitHalfHeight};
	const WorldPoint localEnd = {(end.x - position.x) / hitHalfWidth,
		(end.y - position.y) / hitHalfHeight};
	return DistanceToSegment({0.0f, 0.0f}, localStart, localEnd) <= 1.0f;
}

class Game::WorldVisibility
{
public:
	static float SortOrder(const Game& game, WorldPoint point, float order,
		bool buildingsOnly = false)
	{
		for (const auto& prop : game.m_VisibleScenery)
		{
			const float dx = point.x - prop.position.x;
			const float dy = point.y - prop.position.y;
			if (!BuildingRenderer::IsBuilding(prop.meshName))
			{
				if (!buildingsOnly && std::fabs(dx - dy) <= prop.halfWidth + prop.halfHeight &&
					dx + dy > 0.0f)
					order = std::max(order, prop.position.x + prop.position.y + 0.001f);
				continue;
			}
			const float entry = std::max(-prop.halfWidth - dx, -prop.halfHeight - dy);
			const float exit = std::min(prop.halfWidth - dx, prop.halfHeight - dy);
			if (entry <= exit && exit < 0.0f)
				order = std::max(order, prop.position.x + prop.position.y +
					prop.halfWidth + prop.halfHeight + 0.001f);
		}
		return order;
	}

	static void DrawOverlays(Game& game)
	{
		auto silhouette = [&game](const WorldPoint& point, const char* mesh, float scale,
			float rotation, float red, float green, float blue, float baseHeight = 0.0f,
			bool buildingsOnly = false)
		{
			const auto screen = game.WorldToScreen(point.x, point.y, baseHeight);
			const float modelHeight = scale * game.m_ModelLibrary.GetGroundedMeshHeight(mesh, 1.0f);
			if (std::fabs(screen.x) > game.m_Renderer->Width() * 0.5f + 80.0f ||
				screen.y > game.m_Renderer->Height() * 0.5f ||
				screen.y + modelHeight < -game.m_Renderer->Height() * 0.5f)
				return;
			for (const auto& prop : game.m_VisibleScenery)
			{
				if (buildingsOnly && !BuildingRenderer::IsBuilding(prop.meshName))
					continue;
				const float dx = point.x - prop.position.x;
				const float dy = point.y - prop.position.y;
				const float entry = std::max(-prop.halfWidth - dx, -prop.halfHeight - dy);
				const float exit = std::min(prop.halfWidth - dx, prop.halfHeight - dy);
				if (entry > exit || exit <= 0.0f)
					continue;
				const float factor = TileWidth * 0.5f / prop.scale;
				if (!game.m_ModelLibrary.OccludesIsometricPoint(prop.meshName, dx * factor, dy * factor,
					(baseHeight + modelHeight * 0.5f) / prop.scale, prop.rotation))
					continue;
				const float color[] = {red, green, blue};
				game.m_ModelLibrary.DrawMesh(game.m_Renderer, mesh, screen.x, screen.y, scale,
					rotation, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, false, color);
				return;
			}
		};
		auto yaw = [](const WorldPoint& facing) {
			return std::atan2(facing.y, facing.x) + ModelForwardAxisCorrection;
		};
		for (const Projectile& shot : game.m_Projectiles)
		{
			const bool npcShot = shot.ownerType == ProjectileOwnerSurvivor;
			const bool venom = shot.ownerType == ProjectileOwnerVoid;
			silhouette(shot.position, ProjectileMesh(shot), ProjectileMeshScale(shot),
				ProjectileMeshYaw(shot), npcShot ? 1.0f : 0.25f,
				npcShot || venom ? 0.22f : 0.70f, npcShot ? 0.22f : 1.0f, game.m_Mode == FirstLevel ? 28.0f : 29.0f);
		}
		if (game.m_PlayerHealth > 0.0f)
			silhouette(game.m_Player, "humanoid_armed_body", 18.0f, yaw(game.m_LastMoveDirection), 0.25f, 0.70f, 1.0f);
		if (game.m_Mode == OnFoot && game.m_CurrentShip == 0)
		for (const NeutralNpc& npc : game.m_NeutralNpcs)
			if (!npc.dead && npc.health > 0.0f)
				silhouette(npc.position, "humanoid_soldier", 18.0f, 1.57f, 1.0f, 1.0f, 1.0f);
		for (const LevelSurvivor& npc : (game.m_Mode == FirstLevel ? game.m_LevelSurvivors : game.m_TutorialSurvivors))
			if (npc.health > 0.0f)
				silhouette(npc.position, "humanoid_soldier", 18.0f, yaw(npc.aimDirection),
					1.0f, npc.confused ? 0.22f : 1.0f, npc.confused ? 0.22f : 1.0f);
		for (const Enemy& enemy : game.m_Enemies)
			if (enemy.active && enemy.health > 0)
				silhouette(enemy.position, enemy.kind == VoidKind::Quadruped ?
					(enemy.moving ? QuadrupedRunMesh(enemy).c_str() : "void_quadruped") :
					ElitePoseMesh(enemy).c_str(),
					enemy.kind == VoidKind::Quadruped ? 17.0f : 19.0f,
					QuantizeMeshFacing(yaw(enemy.facingDirection)),
					0.78f, 0.34f, 1.0f);
		for (const VoidPortal& portal : game.m_VoidPortals)
			if (portal.health > 0)
				silhouette(portal.position, portal.MeshName(),
					portal.MeshScale(), 0.0f, 0.78f, 0.34f, 1.0f);
		if (game.m_Mode == FirstLevel)
			for (const StoryDocument& document : game.m_StoryDocuments)
				silhouette(document.position, document.read ? "replacement_document_read" :
					"replacement_document_unread", 25.0f, 0.0f, 1.0f, 0.87f, 0.24f, 0.0f, true);
		if (game.m_Mode == OnFoot && game.m_CurrentShip == 0)
		{
			const char* recordMeshes[] = {"replacement_tutorial_record_0",
				"replacement_tutorial_record_1", "replacement_tutorial_record_2"};
			for (int i = 0; i < 3; ++i)
				silhouette(TutorialRecordPositions[i], recordMeshes[i], 18.0f, 0.0f, 1.0f, 0.87f, 0.24f);
			silhouette(TerminalPosition, "replacement_medical_terminal", 18.0f, 0.0f, 1.0f, 0.87f, 0.24f);
			if (!game.m_CoreRecovered)
				silhouette(CorePosition, "replacement_nav_core_marker", 24.0f, 0.0f, 1.0f, 0.87f, 0.24f);
			if (game.m_CoreRecovered && !game.m_SignalChecked)
				silhouette(SignalPosition, "replacement_rescue_signal", 22.0f, 0.0f, 1.0f, 0.87f, 0.24f);
		}
		game.DrawWorldHealthBars();
	}
};

void Game::UpdatePurificationWave(float dt)
{
	auto& progress = m_CampaignGround[2];
	if (progress.waveRadius < 0.0f)
	{
		progress.waveRadius = 0.0f;
		progress.queenAnnouncementUntil = 0.0f;
		progress.queenRetreatNoticeUntil = 0.0f;
		progress.queenBroodPods.clear();
		m_Projectiles.clear();
		m_NextVoidPortal = 0;
		for (auto& enemy : m_Enemies)
			enemy.sourcePortal = -1;
	}

	// The radius and hit distances are in ground tiles.
	constexpr float tilesPerSecond = 16.35f;
	progress.waveRadius += tilesPerSecond * dt;
	const auto reached = [&](WorldPoint point)
	{
		return Length(point.x, point.y) <= progress.waveRadius;
	};
	m_VoidPortals.erase(std::remove_if(m_VoidPortals.begin(), m_VoidPortals.end(),
		[&](const VoidPortal& portal) { return reached(portal.position); }), m_VoidPortals.end());

	bool pending = !m_VoidPortals.empty();
	for (auto& enemy : m_Enemies)
	{
		if (enemy.health > 0 && reached(enemy.position))
		{
			if (enemy.active || enemy.burrowPoseTime >= 0.0f || enemy.emergePoseTime >= 0.0f)
				enemy.dissolveStartedAt = m_TotalTime;
			enemy.health = 0;
			enemy.active = false;
			enemy.healthBarUntil = 0.0f;
			enemy.burrowPoseTime = -1.0f;
		}
		if (enemy.health > 0 || (enemy.dissolveStartedAt >= 0.0f &&
			m_TotalTime - enemy.dissolveStartedAt < VoidDeathDissolveSeconds))
			pending = true;
	}
	const float halfMap = m_FirstLevelSize * 0.5f;
	if (pending || progress.waveRadius < Length(halfMap, halfMap))
		return;

	progress.waveRadius = -1.0f;
	CompleteCampaign();
	m_Enemies.clear();
	SetMessage(L"정화 장치 가동 완료. 공허종의 생체 신호가 사라졌습니다.", 10.0f);
	SetDialogue(L"정화 파동이 도시를 지나갔다. 누군가는 환호했고, 누군가는 말없이 무기를 내렸다.",
		WorldPoint{0.0f, 0.0f}, 15.0f);
}

void Game::DrawPurificationWave()
{
	const float radius = m_CampaignGround[2].waveRadius;
	if (m_CurrentShip != 2 || radius <= 0.0f)
		return;
	constexpr int segments = 256;
	const float widths[] = {0.53f, 0.27f, 0.11f, 0.04f};
	const float opacity[] = {0.07f, 0.16f, 0.38f, 0.95f};
	const auto point = [&](float x, float y, float r) -> ScreenPoint
	{
		return WorldToScreen(x * r, y * r);
	};
	float x = 1.0f;
	float y = 0.0f;
	for (int i = 1; i <= segments; ++i)
	{
		const float angle = i * 2.0f * Pi / segments;
		const float nx = std::cos(angle);
		const float ny = std::sin(angle);
		const auto edge = point(x, y, radius);
		if (std::abs(edge.x) < m_Renderer->Width() * 0.5f + 180.0f &&
			std::abs(edge.y) < m_Renderer->Height() * 0.5f + 180.0f)
		{
			for (int layer = 0; layer < 4; ++layer)
			{
				const float width = std::min(widths[layer], radius * 0.4f);
				const float inner = radius - width;
				const float outer = radius + width;
				m_Renderer->DrawQuad(point(x, y, inner), point(x, y, outer),
					point(nx, ny, outer), point(nx, ny, inner),
					layer == 3 ? 0.48f : 0.0f, 1.0f, 0.87f, opacity[layer]);
			}
		}
		x = nx;
		y = ny;
	}
}

void Game::DrawVoidPortals()
{
	for (const VoidPortal& portal : m_VoidPortals)
	{
		const std::string mesh = std::string(portal.MeshName()) +
			(portal.health <= 0 ? "_Destroyed" : "");
		const float scale = portal.MeshScale();
		float halfWidth = 0.0f;
		float halfHeight = 0.0f;
		m_ModelLibrary.GetMeshHalfExtents(mesh, 0.0f, halfWidth, halfHeight);
		// Sort ground-hugging portals from the rear edge of their footprint.
		const float meshToWorld = scale / (TileWidth * 0.5f);
		const WorldPoint rear = {portal.position.x - halfWidth * meshToWorld,
			portal.position.y - halfHeight * meshToWorld};
		CreateSceneActor("VoidPortal", portal.position.x, portal.position.y, 0.0f, 1,
			WorldVisibility::SortOrder(*this, rear, rear.x + rear.y),
			[this, mesh, scale, flashUntil = portal.hitFlashUntil](const ActorTransform& transform)
			{
				const ScopedHitFlash flash(m_Renderer, flashUntil, m_TotalTime, 0.92f, 0.54f, 1.0f);
				const auto point = WorldToScreen(transform.x, transform.y);
				m_ModelLibrary.DrawMesh(m_Renderer, mesh, point.x, point.y, scale);
			});
	}
}

void Game::DamageCampaignDefenseDevice(float damage)
{
	auto& progress = m_CampaignGround[m_CurrentShip];
	if (m_CurrentShip == 5)
	{
		progress.heliosDeviceHealth -= damage;
		progress.heliosDeviceHealthBarUntil = m_TotalTime + 3.0f;
		progress.heliosDeviceHitFlashUntil = m_TotalTime + HitFlashDuration;
	}
	else
	{
		progress.purifierHealth -= damage;
		progress.purifierHealthBarUntil = m_TotalTime + 3.0f;
		progress.purifierHitFlashUntil = m_TotalTime + HitFlashDuration;
	}
}

void Game::DrawDefenseDeviceMesh(const char* mesh, float x, float y, float scale, float hitFlashUntil)
{
	const ScopedHitFlash flash(m_Renderer, hitFlashUntil, m_TotalTime, 0.93f, 1.0f, 0.72f);
	m_ModelLibrary.DrawMesh(m_Renderer, mesh, x, y, scale);
}

bool Game::IsBlockedByLargeVoid(float x, float y, float radius) const
{
	const WorldPoint point = {x, y};
	return std::any_of(m_Enemies.begin(), m_Enemies.end(), [&](const Enemy& enemy) {
		if (!enemy.active || enemy.health <= 0 || enemy.bodyHalfWidth <= 0.0f || enemy.bodyHalfHeight <= 0.0f)
			return false;
		const float reach = std::max(enemy.bodyHalfWidth, enemy.bodyHalfHeight) + radius;
		return std::fabs(x - enemy.position.x) <= reach && std::fabs(y - enemy.position.y) <= reach &&
			HitsVoidBody(enemy, point, point, radius);
	});
}

void Game::DrawWorldHealthBars()
{
	auto draw = [this](const WorldPoint& point, float height, float health, float maximum,
		float until, float red, float green, float blue)
	{
		if (until <= m_TotalTime)
			return;
		const ScreenPoint screen = WorldToScreen(point.x, point.y, height);
		if (std::fabs(screen.x) > m_Renderer->Width() * 0.5f + 24.0f ||
			std::fabs(screen.y) > m_Renderer->Height() * 0.5f + 8.0f)
			return;
		const float fill = 36.0f * Clamp(health / maximum, 0.0f, 1.0f);
		m_Renderer->DrawRect(screen.x, screen.y, 38.0f, 6.0f, 0.05f, 0.03f, 0.08f, 1.0f);
		if (fill > 0.0f)
			m_Renderer->DrawRect(screen.x - 18.0f + fill * 0.5f, screen.y,
				fill, 4.0f, red, green, blue, 1.0f);
	};
	if (const WorldPoint* device = ActiveHeliosDevice())
	{
		const auto& progress = m_CampaignGround[5];
		draw(*device, 42.0f, progress.heliosDeviceHealth, CampaignGroundProgress::HeliosDeviceMaxHealth,
			progress.heliosDeviceHealthBarUntil, 1.0f, 1.0f, 1.0f);
	}
	if (m_Mode == FirstLevel && m_CurrentShip == 2)
	{
		const auto& progress = m_CampaignGround[2];
		const float height = 8.0f + 30.0f * m_ModelLibrary.GetGroundedMeshHeight("CITY_Purifier", 1.0f);
		draw({0.0f, 0.0f}, height, progress.purifierHealth, CampaignGroundProgress::PurifierMaxHealth,
			progress.purifierHealthBarUntil, 1.0f, 1.0f, 1.0f);
	}
	for (const VoidPortal& portal : m_VoidPortals)
		draw(portal.position, 8.0f + portal.MeshScale() *
			m_ModelLibrary.GetGroundedMeshHeight(portal.MeshName(), 1.0f),
			static_cast<float>(portal.health), static_cast<float>(portal.MaxHealth()), 
			portal.healthBarUntil, 0.52f, 0.18f, 0.76f);
	for (const Enemy& enemy : m_Enemies)
		if (enemy.kind != VoidKind::Queen || (enemy.active && enemy.health > 0))
		draw(enemy.position, enemy.kind == VoidKind::Queen ?
			8.0f + QueenVoidMeshScale * m_ModelLibrary.GetGroundedMeshHeight("VOID_Queen_Walk_0", 1.0f) :
			enemy.kind == VoidKind::Heavy ?
				8.0f + EliteVoidMeshScale * m_ModelLibrary.GetGroundedMeshHeight("VOID_Shellbreaker", 1.0f) : 43.0f,
			static_cast<float>(enemy.health), enemy.kind == VoidKind::Queen ? enemy.QueenMaxHealth() :
			enemy.kind == VoidKind::Heavy ? HeavyVoidMaxHealth :
			enemy.kind == VoidKind::Ranged ? RangedVoidMaxHealth : m_Mode == FirstLevel ? 3.0f : 2.0f,
			enemy.healthBarUntil, 0.85f, 0.67f, 1.0f);
	if (m_Mode == OnFoot)
		for (const NeutralNpc& npc : m_NeutralNpcs)
			draw(npc.position, 68.0f, npc.health, 3.0f, npc.healthBarUntil, 1.0f, 1.0f, 1.0f);
	const auto& survivors = m_Mode == FirstLevel ? m_LevelSurvivors : m_TutorialSurvivors;
	for (const LevelSurvivor& npc : survivors)
		draw(npc.position, 68.0f, npc.health, 3.0f, npc.healthBarUntil,
			1.0f, npc.confused ? 0.22f : 1.0f, npc.confused ? 0.22f : 1.0f);
}

class Game::PlayerCharacter
{
public:
	static void Update(Game& game, float dt)
	{
		const auto down = [&](char lower, char upper) {
			return game.m_Keys[lower] || game.m_Keys[upper];
		};
		const float x = static_cast<float>(down('d', 'D')) - down('a', 'A');
		const float y = static_cast<float>(down('w', 'W')) - down('s', 'S');
		const float length = Length(x - y, -x - y);
		game.m_PlayerMoving = length > 0.0f;
		if (game.m_PlayerMoving)
		{
			const WorldPoint direction = {(x - y) / length, (-x - y) / length};
			game.m_LastMoveDirection = direction;
			const float agility = static_cast<float>(game.m_Agility - 1);
			if ((game.m_KeyPressed[' '] || game.m_DodgeTimer > 0.0f) && game.m_DodgeCooldown <= 0.0f)
			{
				game.m_DodgeTimer = 0.18f;
				game.m_DodgeCooldown = std::max(0.42f, 0.75f - agility * 0.06f);
			}
			const float step = (4.2f + agility * 0.22f) *
				(game.m_DodgeTimer > 0.0f ? 2.25f : 1.0f) * dt;
			auto canStep = [&](float px, float py) {
				if (game.IsBlockedByLargeVoid(px, py, 0.28f))
					return false;
				return game.m_Mode == FirstLevel ? game.IsFirstLevelAreaWalkable(px, py, 0.28f)
					: game.CanMoveTo(px, py);
			};
			const float nx = game.m_Player.x + direction.x * step;
			const float ny = game.m_Player.y + direction.y * step;
			if (canStep(nx, game.m_Player.y))
				game.m_Player.x = nx;
			if (canStep(game.m_Player.x, ny))
				game.m_Player.y = ny;
		}
		if (game.m_MousePressed)
			game.HandleAttack();
	}

	static void UpdateEquipment(Game& game)
	{
		game.ApplyStatInput();
		if ((game.m_KeyPressed['r'] || game.m_KeyPressed['R']) &&
			game.m_ReloadTimer <= 0.0f && game.m_AmmoInMagazine < game.MagazineCapacity())
		{
			game.m_ReloadTimer = std::max(0.45f, 1.05f - (game.m_Agility - 1) * 0.08f);
			game.SetMessage(L"탄창을 교체하고 있습니다...", game.m_ReloadTimer);
		}
	}

	static void Draw(Game& game)
	{
		const WorldPoint point = game.m_Player;
		game.CreateSceneActor("Player", point.x, point.y, 0.0f, 1, point.x + point.y,
			[&game, point](const ActorTransform&) {
				const ScopedHitFlash flash(game.m_Renderer, game.m_PlayerHitFlashUntil,
					game.m_TotalTime, 0.55f, 0.96f, 1.0f);
				game.DrawCharacter(point, 0.20f, 0.72f, 0.86f, false,
					game.m_LastMoveDirection, game.m_PlayerMoving, game.m_PlayerHealth <= 0.0f);
			});
	}
};

class Game::HumanCharacter
{
public:
	static void Update(Game& game, float deltaSeconds);

	static void Draw(Game& game)
	{
		const bool erebus = game.m_Mode == FirstLevel;
		if (!erebus)
			for (const auto& npc : game.m_NeutralNpcs)
				game.CreateSceneActor("NeutralNpc", npc.position.x, npc.position.y, 0.0f, 1,
					npc.position.x + npc.position.y,
					[&game, npc](const ActorTransform&) {
						const ScopedHitFlash flash(game.m_Renderer, npc.hitFlashUntil,
							game.m_TotalTime, 0.93f, 1.0f, 0.72f);
						game.DrawNeutralNpc(npc);
					});

		const auto& survivors = erebus ? game.m_LevelSurvivors : game.m_TutorialSurvivors;
		for (size_t i = 0; i < survivors.size(); ++i)
		{
			const auto& npc = survivors[i];
			game.CreateSceneActor("Survivor", npc.position.x, npc.position.y, 0.0f, 1,
				npc.position.x + npc.position.y,
				[&game, npc, i](const ActorTransform&) {
					const ScopedHitFlash flash(game.m_Renderer, npc.hitFlashUntil, game.m_TotalTime,
						npc.confused ? 1.0f : 0.93f, npc.confused ? 0.59f : 1.0f, 0.72f);
					game.DrawLevelSurvivor(npc, i);
				});
		}
	}
};

class Game::VoidCharacter
{
public:
	static void Update(Game& game, float deltaSeconds);

	static void DrawDissolving(Game& game, const Enemy& enemy)
	{
		const float t = (game.m_TotalTime - enemy.dissolveStartedAt) / VoidDeathDissolveSeconds;
		const float fall = std::min(1.0f, t * 2.2f);
		const float dissolve = Clamp((t - 0.44f) / 0.56f, 0.0f, 1.0f);
		const auto foot = game.WorldToScreen(enemy.position.x, enemy.position.y);
		const bool queen = enemy.kind == VoidKind::Queen;
		const bool isQuadruped = enemy.kind == VoidKind::Quadruped;
		const float size = queen ? QueenVoidMeshScale : (isQuadruped ? 17.0f : 19.0f);
		const float yaw = QuantizeMeshFacing(std::atan2(enemy.facingDirection.y,
			enemy.facingDirection.x) + ModelForwardAxisCorrection);
		const float flatten = fall * fall * (3.0f - 2.0f * fall);
		const float heightScale = 1.0f - 0.97f * flatten;
		const float opacity = 1.0f - dissolve * dissolve * (3.0f - 2.0f * dissolve);
		const ScopedHitFlash flash(game.m_Renderer, enemy.dissolveStartedAt + HitFlashDuration,
			game.m_TotalTime, 0.12f, 1.0f, 0.88f);
		game.m_ModelLibrary.DrawMesh(game.m_Renderer,
			isQuadruped ? "void_quadruped" : ElitePoseMesh(enemy), foot.x, foot.y,
			size, yaw, 0.0f, heightScale, 0.0f, 0.0f, 0.0f, false, nullptr, false, opacity);
		if (dissolve <= 0.0f)
			return;
		const float glow = 4.0f * dissolve * (1.0f - dissolve);
		for (int i = 0; i < (queen ? 28 : 10); ++i)
		{
			const float angle = i * 2.4f;
			const float drift = size * (0.45f + dissolve) * (queen ? 2.5f : 1.0f);
			const float x = foot.x + std::cos(angle) * drift;
			const float y = foot.y + std::sin(angle) * drift * 0.35f +
				dissolve * (32.0f + 9.0f * (i % 6));
			game.m_Renderer->DrawEllipse(x, y, 3.0f * glow, 5.0f * glow,
				0.28f, 1.0f, 0.88f, glow);
		}
	}

	static void Draw(Game& game)
	{
		for (const Enemy& enemy : game.m_Enemies)
		{
			if (game.PurificationComplete())
			{
				const auto foot = game.WorldToScreen(enemy.position.x, enemy.position.y);
				if (std::fabs(foot.x) > game.m_Renderer->Width() * 0.5f + 180.0f ||
					std::fabs(foot.y) > game.m_Renderer->Height() * 0.5f + 180.0f)
					continue;
			}
			else if (enemy.dissolveStartedAt >= 0.0f)
			{
				if (game.m_TotalTime - enemy.dissolveStartedAt >= VoidDeathDissolveSeconds)
					continue;
			}
			else if ((!enemy.active && enemy.health > 0 && enemy.burrowPoseTime < 0.0f && enemy.emergePoseTime < 0.0f) ||
				(game.m_Mode == FirstLevel && enemy.health <= 0 && enemy.corpseExpiresAt < 0.0f &&
					enemy.healthBarUntil <= game.m_TotalTime))
				continue;
			game.CreateSceneActor("Void", enemy.position.x, enemy.position.y, 0.0f, 1,
				enemy.position.x + enemy.position.y, [&game, enemy](const ActorTransform&) {
					if (enemy.dissolveStartedAt >= 0.0f)
					{
						DrawDissolving(game, enemy);
						return;
					}
					const ScopedHitFlash flash(game.m_Renderer, enemy.hitFlashUntil,
						game.m_TotalTime, 1.0f, 0.42f, 0.88f);
					const float attack = enemy.attackCooldown >= 0.62f
						? Clamp((0.9f - enemy.attackCooldown) / 0.28f, 0.001f, 1.0f) : 0.0f;
					if (enemy.kind != VoidKind::Quadruped)
					{
						const auto foot = game.WorldToScreen(enemy.position.x, enemy.position.y);
						const float yaw = QuantizeMeshFacing(std::atan2(enemy.facingDirection.y,
							enemy.facingDirection.x) + ModelForwardAxisCorrection);
						game.m_ModelLibrary.DrawMesh(game.m_Renderer,
							ElitePoseMesh(enemy),
							foot.x, foot.y, enemy.kind == VoidKind::Queen ? QueenVoidMeshScale : 19.0f,
							yaw, 0.0f, enemy.health > 0 ? 1.0f : 0.25f);
						return;
					}
					if (enemy.moving && enemy.health > 0 && attack == 0.0f)
					{
						const auto foot = game.WorldToScreen(enemy.position.x, enemy.position.y);
						const float yaw = QuantizeMeshFacing(std::atan2(enemy.facingDirection.y,
							enemy.facingDirection.x) + ModelForwardAxisCorrection);
						game.m_Renderer->DrawSoftShadow(foot.x, foot.y, 46.0f, 14.0f, 0.92f);
						game.m_ModelLibrary.DrawMesh(game.m_Renderer,
							QuadrupedRunMesh(enemy), foot.x, foot.y, 17.0f, yaw);
						return;
					}
					game.DrawCharacter(enemy.position, 0.62f, 0.08f, 0.72f, true,
						enemy.facingDirection, enemy.moving, enemy.health <= 0, attack);
				});
		}
	}
};

void Game::UpdateGroundCharacters(float dt)
{
	using Clock = std::chrono::steady_clock;
	if (m_Mode == FirstLevel && m_CurrentShip == 2 &&
		m_CampaignGround[2].waveRadius >= 0.0f)
	{
		UpdatePurificationWave(dt);
		return;
	}
	if (m_PlayerHealth > 0.0f)
		PlayerCharacter::Update(*this, dt);
	if (m_Mode == FirstLevel && (m_CurrentShip == 2 || m_CurrentShip >= 4))
		UpdateCampaignGround(dt);
	if (m_Mode == FirstLevel && m_CurrentShip == 2 &&
		(m_CampaignGround[2].failed || m_CampaignGround[2].waveRadius >= 0.0f))
		return;
	const auto start = Clock::now();
	VoidCharacter::Update(*this, dt);
	const auto afterVoid = Clock::now();
	HumanCharacter::Update(*this, dt);
	const auto afterHuman = Clock::now();
	UpdateProjectiles(dt);
	if (m_Mode == FirstLevel && m_CurrentShip == 5 && !PurificationComplete())
	{
		const bool deviceDestroyed = m_CampaignGround[5].heliosDeviceHealth <= 0.0f;
		if (deviceDestroyed || m_PlayerHealth <= 0.0f)
		{
			RestartHelios(deviceDestroyed ? L"패배 · 진입로 장치가 파괴되었습니다. 첫 진입로부터 다시 시작합니다." :
				L"패배 · 플레이어가 사망했습니다. 첫 진입로부터 다시 시작합니다.");
			return;
		}
	}
	if (m_Mode == OnFoot && m_CurrentShip == 0 && m_Quest == FindCore)
		m_NoctisCombatCleared = AllEnemiesDefeated();
	m_EnemyAiTimeMs = std::chrono::duration<double, std::milli>(afterVoid - start).count();
	m_SurvivorAiTimeMs = std::chrono::duration<double, std::milli>(afterHuman - afterVoid).count();
	m_ProjectileCollisionTimeMs = std::chrono::duration<double, std::milli>(Clock::now() - afterHuman).count();
	if (m_PlayerHealth > 0.0f && (m_KeyPressed['e'] || m_KeyPressed['E']))
	{
		const int speaker = NearbyPostwarSpeaker();
		const int finaleRecord = NearbyFinaleRecord();
		if (IsNear(BoardingPosition(), 1.6f))
			BeginPersonalShipTravel(DepartureDestination());
		else if (finaleRecord >= 0)
			ReadFinaleRecord(m_StoryDocuments[finaleRecord]);
		else if (speaker >= 0)
		{
			auto& npc = (m_Mode == OnFoot ? m_TutorialSurvivors : m_LevelSurvivors)[speaker];
			SetDialogue(PostwarDialogue(m_CurrentShip, npc), npc.position, 7.0f);
			npc.postwarLine = (npc.postwarLine + 1) % 3;
		}
		else if (m_Mode == FirstLevel)
			InteractWithErebus();
		else
			HandleInteraction();
	}
	PlayerCharacter::UpdateEquipment(*this);
}

void Game::DrawGroundCharacters()
{
	PlayerCharacter::Draw(*this);
	VoidCharacter::Draw(*this);
	HumanCharacter::Draw(*this);
}

void Game::VoidCharacter::Update(Game& game, float deltaSeconds)
{
	if (game.PurificationComplete())
		return;
	game.UpdateVoidPortals(deltaSeconds);
	VoidPortal::DispatchAssault(game, deltaSeconds);
	std::vector<LevelSurvivor>& survivors =
		game.m_Mode == FirstLevel ? game.m_LevelSurvivors : game.m_TutorialSurvivors;
	for (size_t i = 0; i < game.m_Enemies.size(); ++i)
	{
		Enemy& enemy = game.m_Enemies[i];
		if (!enemy.active || enemy.health <= 0)
			continue;
		enemy.moving = false;
		enemy.raidRemaining = std::max(0.0f, enemy.raidRemaining - deltaSeconds);
		const float previousAttackCooldown = enemy.attackCooldown;
		enemy.attackCooldown = std::max(0.0f, previousAttackCooldown - deltaSeconds);

		WorldPoint target = game.m_Player;
		int targetType = 0;
		int targetIndex = -1;
		float targetDistance = game.m_PlayerHealth > 0.0f
			? Length(game.m_Player.x - enemy.position.x, game.m_Player.y - enemy.position.y) : 1.0e9f;
		for (size_t survivorIndex = 0; survivorIndex < survivors.size(); ++survivorIndex)
		{
			const LevelSurvivor& survivor = survivors[survivorIndex];
			if (survivor.health <= 0)
				continue;
			const float survivorDistance = Length(
				survivor.position.x - enemy.position.x, survivor.position.y - enemy.position.y);
			if (survivorDistance < targetDistance)
			{
				target = survivor.position;
				targetDistance = survivorDistance;
				targetType = 1;
				targetIndex = static_cast<int>(survivorIndex);
			}
		}
		if (game.m_Mode == OnFoot)
		{
			for (size_t npcIndex = 0; npcIndex < game.m_NeutralNpcs.size(); ++npcIndex)
			{
				const NeutralNpc& npc = game.m_NeutralNpcs[npcIndex];
				if (npc.dead || npc.health <= 0.0f)
					continue;
				const float npcDistance = Length(
					npc.position.x - enemy.position.x, npc.position.y - enemy.position.y);
				if (npcDistance < targetDistance)
				{
					target = npc.position;
					targetDistance = npcDistance;
					targetType = 2;
					targetIndex = static_cast<int>(npcIndex);
				}
			}
		}

		const float detectionRadius = i % 3 == 0 ? 24.0f : 14.0f;
		const auto& gathering = game.m_LevelVoidGatheringRules;
		const bool usesGathering = gathering.requiredCount > 0;
		if (usesGathering && !enemy.joinedAssault)
			enemy.joinedAssault = HasNearbyLivingVoidCount(game.m_Enemies, enemy.position,
				gathering.gatheringRadius, gathering.requiredCount);
		const bool awaitingGathering = usesGathering && !enemy.joinedAssault;
		constexpr float queenAttackRange = 14.0f;
		const bool queen = enemy.kind == VoidKind::Queen;
		const bool defendingPurifier = game.m_Mode == FirstLevel && game.m_CurrentShip == 2 &&
			game.m_CampaignGround[2].started && !game.m_CampaignGround[2].complete &&
			!game.m_CampaignGround[2].failed;
		const bool queenHasNearbyDefender = queen && defendingPurifier && targetDistance <= queenAttackRange;
		const WorldPoint* heliosDevice = game.ActiveHeliosDevice();
		if (heliosDevice && targetDistance > 5.0f)
		{
			target = *heliosDevice;
			targetDistance = Length(target.x - enemy.position.x, target.y - enemy.position.y);
			targetType = 3;
		}
		else if (defendingPurifier && targetDistance > (queen ? queenAttackRange : 5.0f))
		{
			target = {0.0f, 0.0f};
			targetDistance = Length(enemy.position.x, enemy.position.y);
			targetType = 3;
		}
		const bool hasCombatTarget = targetType == 3 || queenHasNearbyDefender ||
			(enemy.raidRemaining > 0.0f ? targetDistance < 1.0e9f :
				targetDistance <= (awaitingGathering ? gathering.patrolDetectionRadius : detectionRadius));
		if (hasCombatTarget && targetType == 1)
			survivors[targetIndex].FleeFrom(enemy.position, game.m_TotalTime);
		constexpr float voidMovementMultiplier = 2.0f;
		const float baseMovementSpeed = !hasCombatTarget ? 0.58f :
			enemy.kind == VoidKind::Heavy ? 0.8f : 1.15f;
		const float movementSpeed = baseMovementSpeed * voidMovementMultiplier;
		if (!hasCombatTarget)
		{
			enemy.wanderPhase += deltaSeconds * 0.42f;
			const float wanderRadius = !awaitingGathering && i % 3 == 0 ? 9.0f : 4.0f;
			target = {enemy.homePosition.x + std::cos(enemy.wanderPhase) * wanderRadius,
				enemy.homePosition.y + std::sin(enemy.wanderPhase * 0.83f) * wanderRadius};
		}

		float dx = target.x - enemy.position.x;
		float dy = target.y - enemy.position.y;
		float distance = Length(dx, dy);
		float attackDistance = distance;
		if (targetType == 3 && game.m_CurrentShip == 2)
		{
			const auto& footprint = game.m_CampaignGround[2].purifierFootprint;
			attackDistance = Length(std::max(0.0f, std::fabs(dx) - footprint.halfWidth),
				std::max(0.0f, std::fabs(dy) - footprint.halfHeight));
		}
		const bool ranged = queen || enemy.kind == VoidKind::Ranged;
		float attackRange = hasCombatTarget && ranged ? (queen ? queenAttackRange : 8.0f) : 0.65f;
		if (enemy.kind == VoidKind::Heavy && enemy.bodyHalfWidth > 0.0f &&
			enemy.bodyHalfHeight > 0.0f && distance > 0.001f)
		{
			const float yaw = VoidBodyYaw({dx, dy});
			const float localX = (dx * std::cos(yaw) + dy * std::sin(yaw)) / distance;
			const float localY = (-dx * std::sin(yaw) + dy * std::cos(yaw)) / distance;
			const float edgeDistance = 1.0f / Length(localX / enemy.bodyHalfWidth, localY / enemy.bodyHalfHeight);
			attackRange = edgeDistance + 1.0f;
		}
		bool eliteStrike = false;
		if (queen && defendingPurifier)
		{
			const bool attacking = enemy.attackPoseTime >= 0.0f;
			const bool waitingToAttack = hasCombatTarget && attackDistance <= attackRange;
			if (attacking || waitingToAttack)
			{
				const float attackTimeLeft = attacking ? QueenAttackPoseDuration - enemy.attackPoseTime : 0.0f;
				game.ChargeQueenBroodPods(enemy, std::min(deltaSeconds, std::max(attackTimeLeft,
					waitingToAttack ? previousAttackCooldown : 0.0f)));
			}
		}
		if (enemy.kind != VoidKind::Quadruped)
		{
			if (enemy.attackPoseTime >= 0.0f)
			{
				const float impactTime = (queen ? 12.0f : enemy.kind == VoidKind::Heavy ? 14.0f : 10.0f) / 30.0f;
				const float previous = enemy.attackPoseTime;
				enemy.attackPoseTime += deltaSeconds;
				eliteStrike = previous < impactTime && enemy.attackPoseTime >= impactTime;
				if (enemy.attackPoseTime >= (queen ? QueenAttackPoseDuration : 1.0f))
					enemy.attackPoseTime = -1.0f;
				if (!eliteStrike || !hasCombatTarget || attackDistance > attackRange)
					continue;
			}
			else if (hasCombatTarget && attackDistance <= attackRange && enemy.attackCooldown <= 0.0f)
			{
				if (distance > 0.001f)
					enemy.facingDirection = {dx / distance, dy / distance};
				enemy.attackPoseTime = 0.0f;
				enemy.attackCooldown = queen ? 2.4f : enemy.kind == VoidKind::Heavy ? 1.3f : 1.6f;
				continue;
			}
		}
		if (hasCombatTarget && ranged && attackDistance <= attackRange &&
			distance > 0.001f && eliteStrike)
		{
			enemy.facingDirection = {dx / distance, dy / distance};
			const float heading = std::atan2(dy, dx);
			const int lanesPerSide = queen ? (enemy.QueenAppearance() >= 2 ? 2 : 1) : 0;
			const int shotsPerLane = queen ? (enemy.QueenAppearance() >= 4 ? 5 : 3) : 1;
			const float separation = lanesPerSide == 2 ? Pi / 12.0f : Pi / 6.0f;
			for (int lane = -lanesPerSide; lane <= lanesPerSide; ++lane)
			{
				const float angle = heading + lane * separation;
				const WorldPoint direction = {std::cos(angle), std::sin(angle)};
				for (int shot = 0; shot < shotsPerLane; ++shot)
				{
					const float spacing = shot * 0.55f;
					const WorldPoint origin = {enemy.position.x + direction.x * spacing,
						enemy.position.y + direction.y * spacing};
					game.m_Projectiles.push_back({origin, origin,
						{direction.x * 7.0f, direction.y * 7.0f}, queen ? 3.0f : 2.0f, 0.0f,
						queen ? 19.0f : 9.0f, queen ? 9 : 12 * RangedVoidStatMultiplier,
						false, ProjectileOwnerVoid, static_cast<int>(enemy.kind)});
				}
			}
			continue;
		}
		if (attackDistance > attackRange)
		{
			const float bodyRadius = std::max(0.36f, std::max(enemy.bodyHalfWidth, enemy.bodyHalfHeight));
			enemy.facingDirection = {dx / distance, dy / distance};
			enemy.moving = true;
			float nextX = enemy.position.x + dx / distance * movementSpeed * deltaSeconds;
			float nextY = enemy.position.y + dy / distance * movementSpeed * deltaSeconds;
			const WorldPoint previous = enemy.position;
			if ((game.m_Mode == FirstLevel &&
					game.IsFirstLevelAreaWalkable(nextX, enemy.position.y, bodyRadius)) ||
				(game.m_Mode != FirstLevel && game.CanMoveTo(nextX, enemy.position.y, bodyRadius)))
				enemy.position.x = nextX;
			if ((game.m_Mode == FirstLevel &&
					game.IsFirstLevelAreaWalkable(enemy.position.x, nextY, bodyRadius)) ||
				(game.m_Mode != FirstLevel && game.CanMoveTo(enemy.position.x, nextY, bodyRadius)))
				enemy.position.y = nextY;
			if (enemy.position.x == previous.x && enemy.position.y == previous.y)
			{
				const float step = movementSpeed * deltaSeconds;
				for (float side : {1.0f, -1.0f})
				{
					const WorldPoint detour = {previous.x - dy / distance * step * side,
						previous.y + dx / distance * step * side};
					if (game.m_Mode == FirstLevel ? game.IsFirstLevelAreaWalkable(detour.x, detour.y, bodyRadius)
											 : game.CanMoveTo(detour.x, detour.y, bodyRadius))
					{
						enemy.position = detour;
						enemy.facingDirection = {-dy / distance * side, dx / distance * side};
						break;
					}
				}
			}
			enemy.moving = enemy.position.x != previous.x || enemy.position.y != previous.y;
			if (enemy.moving)
				enemy.walkPoseTime = std::fmod(enemy.walkPoseTime + deltaSeconds,
					queen ? 32.0f / 30.0f : enemy.kind == VoidKind::Heavy ? 1.2f : enemy.kind == VoidKind::Ranged ? 0.8f : 0.4f);
		}
		else if (hasCombatTarget && (eliteStrike ||
			(enemy.kind == VoidKind::Quadruped && enemy.attackCooldown <= 0.0f)))
		{
			if (targetType == 0)
			{
				if (game.m_DamageCooldown > 0.0f || game.m_DodgeTimer > 0.0f)
					continue;
				game.m_PlayerHealth -= enemy.kind == VoidKind::Heavy ? 30.0f * HeavyVoidStatMultiplier : 18.0f;
				game.m_PlayerHitFlashUntil = game.m_TotalTime + HitFlashDuration;
				game.m_DamageCooldown = 0.8f;
				game.SetMessage(L"공허종과 접촉했습니다. 계속 움직이십시오.", 1.4f);
			}
			else if (targetType == 1 && targetIndex >= 0)
			{
				LevelSurvivor& survivor = survivors[targetIndex];
				const float voidDamage = (survivor.confused ? 0.5f : 1.0f) *
					(enemy.kind == VoidKind::Heavy ? HeavyVoidStatMultiplier : 1);
				survivor.health -= voidDamage;
				survivor.healthBarUntil = game.m_TotalTime + 3.0f;
				survivor.hitFlashUntil = game.m_TotalTime + HitFlashDuration;
				survivor.fear = 1.0f;
				survivor.confused = survivor.health > 0 &&
					(survivor.confused || (survivor.armed && !survivor.erebusReinforcement));
				game.SetMessage(survivor.health > 0 ? L"공허종이 생존자를 공격했습니다."
										  : L"공허종의 공격으로 생존자가 사망했습니다.",
					1.6f);
			}
			else if (targetType == 3)
				game.DamageCampaignDefenseDevice(enemy.kind == VoidKind::Heavy ?
					12.0f * HeavyVoidStatMultiplier : 5.0f);
			else if (targetType == 2 && targetIndex >= 0)
			{
				NeutralNpc& npc = game.m_NeutralNpcs[targetIndex];
				npc.health -= enemy.kind == VoidKind::Heavy ? HeavyVoidStatMultiplier : 1;
				npc.healthBarUntil = game.m_TotalTime + 3.0f;
				npc.hitFlashUntil = game.m_TotalTime + HitFlashDuration;
				npc.dead = npc.health <= 0.0f;
				game.SetMessage(npc.dead ? L"공허종의 공격으로 승무원이 사망했습니다."
								 : L"공허종이 승무원을 공격했습니다.",
					1.6f);
			}
			if (enemy.kind == VoidKind::Quadruped)
				enemy.attackCooldown = 0.9f;
		}
	}

	if (game.m_PlayerHealth <= 25.0f && !game.m_MedicalDroneUsed && game.m_CurrentShip != 2 &&
		(game.m_CurrentShip != 5 || game.m_PlayerHealth > 0.0f))
	{
		game.m_MedicalDroneUsed = true;
		game.m_PlayerHealth = 70.0f;
		game.SetMessage(L"응급 의료 드론이 생체 신호를 회복했습니다.", 2.2f);
	}
}

void Game::AssignSurvivorSquads(std::vector<LevelSurvivor>& survivors)
{
	for (size_t index = 0; index < survivors.size(); ++index)
		survivors[index].squadId = -1;
	int nextSquadId = 0;
	for (size_t seedIndex = 0; seedIndex < survivors.size(); ++seedIndex)
	{
		if (survivors[seedIndex].health <= 0 || !survivors[seedIndex].confused ||
			survivors[seedIndex].squadId >= 0)
			continue;
		std::vector<size_t> members(1, seedIndex);
		survivors[seedIndex].squadId = nextSquadId;
		for (size_t memberIndex = 0; memberIndex < members.size(); ++memberIndex)
		{
			const LevelSurvivor& member = survivors[members[memberIndex]];
			for (size_t candidateIndex = 0; candidateIndex < survivors.size(); ++candidateIndex)
			{
				LevelSurvivor& candidate = survivors[candidateIndex];
				if (candidate.health <= 0 || !candidate.confused || candidate.squadId >= 0)
					continue;
				if (Length(candidate.position.x - member.position.x,
						candidate.position.y - member.position.y) > 7.0f)
					continue;
				candidate.squadId = nextSquadId;
				members.push_back(candidateIndex);
			}
		}
		if (members.size() < 2)
		{
			survivors[seedIndex].squadId = -1;
		}
		else
		{
			++nextSquadId;
		}
	}
}

void Game::HumanCharacter::Update(Game& game, float deltaSeconds)
{
	std::vector<LevelSurvivor>& survivors =
		game.m_Mode == FirstLevel ? game.m_LevelSurvivors : game.m_TutorialSurvivors;
	for (size_t survivorIndex = 0; survivorIndex < survivors.size(); ++survivorIndex)
	{
		LevelSurvivor& survivor = survivors[survivorIndex];
		if (survivor.health <= 0 || survivor.guardReportAt > game.m_TotalTime)
			continue;

		const bool withdrawing = !game.PurificationComplete() &&
			game.m_Mode == FirstLevel && game.m_CurrentShip == 2 &&
			!game.NpcsHostileToPlayer() && game.m_CampaignInfamyKills >= 5 &&
			game.m_PlayerHealth > 0.0f && game.m_PlayerHealth < 35.0f;
		const bool fleeing = !game.PurificationComplete() && !survivor.confused &&
			(!survivor.erebusReinforcement || withdrawing) &&
			survivor.fleeUntil > game.m_TotalTime;
		if (!fleeing && !survivor.erebusReinforcement && game.m_Mode == FirstLevel && Length(game.m_Player.x - survivor.position.x,
				game.m_Player.y - survivor.position.y) > 36.0f)
			continue;

		if (game.m_Mode == FirstLevel)
			survivor.actionTimer += deltaSeconds;
		survivor.fireCooldown = std::max(0.0f, survivor.fireCooldown - deltaSeconds);

		size_t squadLeaderIndex = survivorIndex;
		int squadRank = 0;
		if (survivor.squadId >= 0)
		{
			for (size_t otherIndex = 0; otherIndex < survivors.size(); ++otherIndex)
			{
				if (survivors[otherIndex].squadId != survivor.squadId ||
					survivors[otherIndex].health <= 0)
					continue;
				if (otherIndex < squadLeaderIndex)
					squadLeaderIndex = otherIndex;
				if (otherIndex < survivorIndex)
					++squadRank;
			}
		}
		const bool followsSquadLeader =
			survivor.squadId >= 0 && squadLeaderIndex != survivorIndex;
		const bool holdsHeliosPost = game.m_Mode == FirstLevel && game.m_CurrentShip == 5;
		const bool holdsVesperPost = game.m_Mode == FirstLevel && game.m_CurrentShip == 4 &&
			survivor.pattern == SurvivorGuard;
		const bool holdsPurifierPost = game.m_Mode == FirstLevel && game.m_CurrentShip == 2 &&
			survivor.pattern == SurvivorGuard && survivor.erebusReinforcement && !withdrawing;
		const bool isVesperDirector = survivor.pattern == LevelSurvivor::VesperDirectorPattern;
		if (holdsHeliosPost)
			survivor.aimDirection = game.HeliosGuardFacing(survivorIndex);
		if (holdsVesperPost)
			survivor.aimDirection = survivor.homePosition;
		if (holdsPurifierPost)
		{
			const auto home = survivor.homePosition;
			survivor.aimDirection = std::fabs(home.x) > std::fabs(home.y) ?
				WorldPoint{home.x > 0.0f ? 1.0f : -1.0f, 0.0f} :
				WorldPoint{0.0f, home.y > 0.0f ? 1.0f : -1.0f};
		}
		if (!holdsHeliosPost && !holdsVesperPost && !holdsPurifierPost && !isVesperDirector &&
			(fleeing || survivor.pattern == SurvivorSearching || survivor.pattern == SurvivorMedic ||
			survivor.pattern == SurvivorSignalAnalyst || survivor.pattern == SurvivorGuard ||
			survivor.squadId >= 0))
		{
			float targetX = survivor.homePosition.x;
			float targetY = survivor.homePosition.y;
			float speed = survivor.pattern == SurvivorSearching ? 1.15f : 0.82f;
			if (fleeing)
			{
				targetX = survivor.position.x * 2.0f - survivor.fleeFrom.x;
				targetY = survivor.position.y * 2.0f - survivor.fleeFrom.y;
				speed = 1.55f;
			}
			else if (followsSquadLeader)
			{
				const LevelSurvivor& leader = survivors[squadLeaderIndex];
				const float formationAngle = static_cast<float>(squadRank - 1) * 2.39996f;
				const float formationRadius = 1.05f + 0.22f * static_cast<float>((squadRank - 1) / 4);
				targetX = leader.position.x + std::cos(formationAngle) * formationRadius;
				targetY = leader.position.y + std::sin(formationAngle) * formationRadius;
				speed = 1.05f;
			}
			else if (game.m_Mode == OnFoot)
			{
				const WorldPoint tutorialRoute[] = {
					{-13.0f, -13.0f}, {13.0f, -13.0f}, {13.0f, 13.0f}, {-13.0f, 13.0f}};
				const int routeIndex =
					(survivor.survivorId + static_cast<int>(survivor.actionTimer)) % 4;
				targetX = tutorialRoute[routeIndex].x;
				targetY = tutorialRoute[routeIndex].y;
			}
			else
			{
				const float radius = survivor.erebusReinforcement ? 15.0f :
					survivor.pattern == SurvivorSearching ? 5.5f : 3.0f;
				targetX += std::cos(survivor.actionTimer * 0.24f + survivor.survivorId) * radius;
				targetY += std::sin(survivor.actionTimer * 0.19f + survivor.survivorId) * radius;
			}
			const float deltaX = targetX - survivor.position.x;
			const float deltaY = targetY - survivor.position.y;
			const float distance = Length(deltaX, deltaY);
			if (game.m_Mode == OnFoot && distance <= 0.45f)
			{
				survivor.actionTimer += 1.0f;
			}
			else if (distance > 0.05f)
			{
				survivor.aimDirection = {deltaX / distance, deltaY / distance};
				const float nextX = survivor.position.x + deltaX / distance * speed * deltaSeconds;
				const float nextY = survivor.position.y + deltaY / distance * speed * deltaSeconds;
				auto canStep = [&](float x, float y)
				{
					for (size_t otherIndex = 0; otherIndex < survivors.size(); ++otherIndex)
					{
						if (otherIndex == survivorIndex || survivors[otherIndex].health <= 0)
							continue;
						const WorldPoint& other = survivors[otherIndex].position;
						const float nextDistance = Length(x - other.x, y - other.y);
						const float currentDistance =
							Length(survivor.position.x - other.x, survivor.position.y - other.y);
						if (nextDistance < 0.72f && nextDistance <= currentDistance)
							return false;
					}
					if (game.IsBlockedByLargeVoid(x, y, 0.28f))
						return false;
					return game.m_Mode == FirstLevel ? game.IsFirstLevelAreaWalkable(x, y, 0.28f)
												: game.CanMoveTo(x, y, 0.28f);
				};
				const WorldPoint previous = survivor.position;
				if (canStep(nextX, survivor.position.y))
					survivor.position.x = nextX;
				if (canStep(survivor.position.x, nextY))
					survivor.position.y = nextY;
				if ((fleeing || survivor.erebusReinforcement) &&
					survivor.position.x == previous.x && survivor.position.y == previous.y)
				{
					for (float side : {1.0f, -1.0f})
					{
						const float step = speed * deltaSeconds * side;
						const WorldPoint detour = {previous.x - deltaY / distance * step,
							previous.y + deltaX / distance * step};
						if (canStep(detour.x, detour.y))
						{
							survivor.aimDirection = {-deltaY / distance * side, deltaX / distance * side};
							survivor.position = detour;
							break;
						}
					}
				}
			}
		}

		if (game.PurificationComplete())
			continue;
		const bool hostileToPlayer = game.NpcsHostileToPlayer();
		if (!hostileToPlayer && (fleeing || !survivor.armed))
			continue;

		WorldPoint nearestEnemy = game.m_Player;
		float nearestEnemyDistance = 10000.0f;
		for (size_t enemyIndex = 0; enemyIndex < game.m_Enemies.size(); ++enemyIndex)
		{
			const Enemy& enemy = game.m_Enemies[enemyIndex];
			if (!enemy.active || enemy.health <= 0)
				continue;
			const float enemyDistance = Length(
				enemy.position.x - survivor.position.x, enemy.position.y - survivor.position.y);
			if (enemyDistance < nearestEnemyDistance)
			{
				nearestEnemy = enemy.position;
				nearestEnemyDistance = enemyDistance;
			}
		}

		WorldPoint target = nearestEnemy;
		float targetDistance = nearestEnemyDistance;
		size_t targetSurvivorIndex = survivors.size();
		if (survivor.erebusReinforcement && !survivor.confused)
		{
			auto consider = [&](WorldPoint point)
			{
				const float distance = Length(point.x - survivor.position.x, point.y - survivor.position.y);
				if (distance < targetDistance)
				{
					target = point;
					targetDistance = distance;
				}
			};
			for (const LevelSurvivor& other : survivors)
				if (other.confused && other.health > 0)
					consider(other.position);
			for (const VoidPortal& portal : game.m_VoidPortals)
				if (portal.health > 0)
					consider(portal.position);
		}
		if (survivor.confused)
		{
			WorldPoint nearestSurvivor = game.m_Player;
			float nearestSurvivorDistance = 10000.0f;
			size_t nearestSurvivorIndex = survivors.size();
			for (size_t otherIndex = 0; otherIndex < survivors.size(); ++otherIndex)
			{
				if (otherIndex == survivorIndex || survivors[otherIndex].health <= 0 ||
					(survivor.squadId >= 0 &&
						survivors[otherIndex].squadId == survivor.squadId))
					continue;
				const LevelSurvivor& other = survivors[otherIndex];
				const float otherDistance = Length(other.position.x - survivor.position.x,
					other.position.y - survivor.position.y);
				if (otherDistance < nearestSurvivorDistance)
				{
					nearestSurvivor = other.position;
					nearestSurvivorDistance = otherDistance;
					nearestSurvivorIndex = otherIndex;
				}
			}

			WorldPoint nearestNeutral = game.m_Player;
			float nearestNeutralDistance = 10000.0f;
			if (game.m_Mode == OnFoot)
			{
				for (size_t npcIndex = 0; npcIndex < game.m_NeutralNpcs.size(); ++npcIndex)
				{
					const NeutralNpc& npc = game.m_NeutralNpcs[npcIndex];
					if (npc.dead)
						continue;
					const float npcDistance = Length(npc.position.x - survivor.position.x,
						npc.position.y - survivor.position.y);
					if (npcDistance < nearestNeutralDistance)
					{
						nearestNeutral = npc.position;
						nearestNeutralDistance = npcDistance;
					}
				}
			}

			const float playerDistance =
				Length(game.m_Player.x - survivor.position.x, game.m_Player.y - survivor.position.y);
			target = game.m_Player;
			targetDistance = playerDistance;
			if (nearestSurvivorDistance < targetDistance)
			{
				target = nearestSurvivor;
				targetDistance = nearestSurvivorDistance;
				targetSurvivorIndex = nearestSurvivorIndex;
			}
			if (nearestNeutralDistance < targetDistance)
			{
				target = nearestNeutral;
				targetDistance = nearestNeutralDistance;
				targetSurvivorIndex = survivors.size();
			}
			if (nearestEnemyDistance < targetDistance)
			{
				target = nearestEnemy;
				targetDistance = nearestEnemyDistance;
				targetSurvivorIndex = survivors.size();
			}

			// Panic rotates the perceived threat so every nearby faction can be misidentified.
			const int panicTarget =
				(survivor.survivorId + static_cast<int>(game.m_TotalTime / 2.0f)) % 4;
			if (panicTarget == 0 && nearestSurvivorDistance <= 10.0f)
			{
				target = nearestSurvivor;
				targetDistance = nearestSurvivorDistance;
				targetSurvivorIndex = nearestSurvivorIndex;
			}
			else if (panicTarget == 1 && nearestNeutralDistance <= 10.0f)
			{
				target = nearestNeutral;
				targetDistance = nearestNeutralDistance;
				targetSurvivorIndex = survivors.size();
			}
			else if (panicTarget == 2 && playerDistance <= 10.0f)
			{
				target = game.m_Player;
				targetDistance = playerDistance;
				targetSurvivorIndex = survivors.size();
			}
			else if (panicTarget == 3 && nearestEnemyDistance <= 10.0f)
			{
				target = nearestEnemy;
				targetDistance = nearestEnemyDistance;
				targetSurvivorIndex = survivors.size();
			}
		}

		const float firingRange = survivor.erebusReinforcement ? 8.5f : 10.0f;
		if (hostileToPlayer)
			targetDistance = 1.0e9f;
		if ((hostileToPlayer || (game.m_Mode == FirstLevel && game.m_CurrentShip == 4 &&
			game.m_CampaignGround[4].hostile && survivor.confused)) && game.m_PlayerHealth > 0.0f)
		{
			const float playerDistance = Length(game.m_Player.x - survivor.position.x,
				game.m_Player.y - survivor.position.y);
			if (playerDistance <= firingRange)
			{
				target = game.m_Player;
				targetDistance = playerDistance;
				targetSurvivorIndex = survivors.size();
			}
		}
		if (targetDistance < 0.45f || targetDistance > firingRange)
			continue;
		if (targetSurvivorIndex < survivors.size())
			survivors[targetSurvivorIndex].FleeFrom(survivor.position, game.m_TotalTime);

		WorldPoint direction = {
			(target.x - survivor.position.x) / targetDistance,
			(target.y - survivor.position.y) / targetDistance,
		};
		// Aiming is independent from the firing cooldown. Keep both the character
		// and its weapon facing the tracked target while moving or recovering
		// between shots; only projectile creation waits for the cooldown.
		survivor.aimDirection = direction;
		if (survivor.fireCooldown > 0.0f)
			continue;

		game.m_Projectiles.push_back({survivor.position,
			survivor.position,
			{direction.x * 8.5f, direction.y * 8.5f},
			1.0f,
			0.0f,
			8.5f,
			1,
			false,
			ProjectileOwnerSurvivor,
			static_cast<int>(survivorIndex), !survivor.confused && !hostileToPlayer, hostileToPlayer});
		survivor.fireCooldown = 1.15f + survivor.fear * 0.7f;
	}
	if (game.m_Mode == OnFoot && game.NpcsHostileToPlayer() && game.m_PlayerHealth > 0.0f)
		for (auto& npc : game.m_NeutralNpcs)
		{
			if (npc.dead || npc.health <= 0.0f)
				continue;
			npc.hostileFireCooldown -= deltaSeconds;
			const float dx = game.m_Player.x - npc.position.x;
			const float dy = game.m_Player.y - npc.position.y;
			const float distance = Length(dx, dy);
			if (distance <= 0.01f || distance > 8.5f || npc.hostileFireCooldown > 0.0f)
				continue;
			game.m_Projectiles.push_back({npc.position, npc.position, {8.5f * dx / distance, 8.5f * dy / distance},
				1.0f, 0.0f, 8.5f, 1, false, ProjectileOwnerSurvivor, -1, false, true});
			npc.hostileFireCooldown = 1.15f;
		}
}

int Game::MagazineCapacity() const
{
	return 30 + (m_PlayerLevel - 1) * 6;
}

void Game::HandleAttack()
{
	if (m_AttackCooldown > 0.0f || m_ReloadTimer > 0.0f)
		return;

	if (m_AmmoInMagazine <= 0)
	{
		SetMessage(L"탄창이 비었습니다. R 키로 재장전하십시오.", 1.8f);
		return;
	}

	--m_AmmoInMagazine;

	m_AttackCooldown = std::max(0.09f, 0.22f - static_cast<float>(m_Agility - 1) * 0.018f);
	m_AttackFlash = 0.10f;
	// Convert the mouse direction in the isometric screen plane back into world space.
	// Player movement remains WASD-driven, while aiming and firing remain independent.
	float aimScreenX = static_cast<float>(m_MouseX - m_Renderer->Width() / 2);
	float aimScreenY = static_cast<float>(m_Renderer->Height() / 2 - m_MouseY + 30);
	float aimScreenLength = Length(aimScreenX, aimScreenY);
	if (aimScreenLength < 1.0f)
	{
		aimScreenX = 1.0f;
		aimScreenY = 0.0f;
		aimScreenLength = 1.0f;
	}
	aimScreenX /= aimScreenLength;
	aimScreenY /= aimScreenLength;
	float bulletSpeed = 11.0f + static_cast<float>(m_Agility - 1) * 0.8f;
	int bulletDamage = 1 + (m_Firepower - 1) / 2;
	++m_ShotsFired;
	bool chargedBullet = m_Mode == FirstLevel && m_ShotsFired % 4 == 0;
	m_LastPlayerShotCharged = chargedBullet;
	if (chargedBullet)
		++bulletDamage;
	const int extraShots = m_PlayerLevel / 5;
	for (int i = 0; i <= extraShots; ++i)
	{
		// Rotate in screen space so the isometric projection preserves the visible spread.
		const int step = (i + 1) / 2;
		const float angle = step * (i % 2 == 1 ? -10.0f : 10.0f) * Pi / 180.0f;
		const float cosine = std::cos(angle);
		const float sine = std::sin(angle);
		const float x = (aimScreenX * cosine - aimScreenY * sine) / TileWidth;
		const float y = (aimScreenX * sine + aimScreenY * cosine) / TileHeight;
		const WorldPoint direction = {x - y, -x - y};
		const float scale = bulletSpeed / Length(direction.x, direction.y);
		Projectile shot = {m_Player,
			m_Player,
			{direction.x * scale, direction.y * scale},
			1.4f,
			0.0f,
			14.0f,
			bulletDamage,
			chargedBullet,
			ProjectileOwnerPlayer,
			-1};
		shot.isSpreadShot = i > 0;
		m_Projectiles.push_back(shot);
	}
}

void Game::ResetKillProgress()
{
	m_CampaignInfamyKills = 0;
	m_CampaignRecoveryKills = 0;
	m_CampaignHostilityWarningUntil = 0.0f;
	for (auto& shot : m_Projectiles)
	{
		if (shot.targetsPlayerOnly)
			shot.life = 0.0f;
	}
}

void Game::RecordFriendlyKill()
{
	if (!NpcsHostileToPlayer() && ++m_CampaignInfamyKills == CampaignHostilityThreshold)
	{
		m_CampaignRecoveryKills = 0;
		m_CampaignHostilityWarningUntil = m_TotalTime + 10.0f;
	}
}

void Game::ApplyProjectileHit(Enemy& enemy, int damage)
{
	if (!enemy.active)
		return;

	const bool queen = enemy.kind == VoidKind::Queen;
	enemy.health -= queen ? 1 : damage;
	if (queen && enemy.health <= enemy.QueenMaxHealth() / 10)
	{
		// Stop subsequent hits in this same projectile update.
		enemy.active = false;
		enemy.moving = false;
		enemy.healthBarUntil = 0.0f;
		enemy.hitFlashUntil = 0.0f;
		enemy.burrowPoseTime = 0.0f;
		auto& progress = m_CampaignGround[2];
		progress.queenAnnouncementUntil = 0.0f;
		progress.queenRetreatNoticeUntil = m_TotalTime + 5.0f;
		const auto guard = std::find_if(m_LevelSurvivors.begin(), m_LevelSurvivors.end(),
			[](const LevelSurvivor& npc) { return npc.health > 0.0f && npc.erebusReinforcement; });
		SetDialogue(L"수비대 무전: 여왕이 도망쳤다! 조금만 더 버텨라!",
			guard != m_LevelSurvivors.end() ? guard->position : m_Player, 5.0f);
		return;
	}

	if (enemy.health <= 0)
	{
		enemy.active = false;
		enemy.moving = false;
		enemy.healthBarUntil = 0.0f;
		if (!PurificationComplete())
			enemy.corpseExpiresAt = m_TotalTime + VoidCombatCorpseSeconds;
		return;
	}
	enemy.healthBarUntil = m_TotalTime + 3.0f;
	enemy.hitFlashUntil = m_TotalTime + HitFlashDuration;
}

void Game::UpdateProjectiles(float deltaSeconds)
{
	for (size_t projectileIndex = 0; projectileIndex < m_Projectiles.size();)
	{
		Projectile& projectile = m_Projectiles[projectileIndex];
		projectile.previousPosition = projectile.position;
		float movementX = projectile.velocity.x * deltaSeconds;
		float movementY = projectile.velocity.y * deltaSeconds;
		projectile.position.x += movementX;
		projectile.position.y += movementY;
		projectile.distanceTravelled += Length(movementX, movementY);
		projectile.life -= deltaSeconds;
		bool remove =
			projectile.life <= 0.0f || projectile.distanceTravelled >= projectile.maximumDistance;

		const WorldPoint purifier = {0.0f, 0.0f};
		const WorldPoint* defenseDevice = ActiveHeliosDevice();
		const bool defendingPurifier = m_Mode == FirstLevel && m_CurrentShip == 2 &&
			m_CampaignGround[2].started && !m_CampaignGround[2].complete && !m_CampaignGround[2].failed;
		if (defendingPurifier)
			defenseDevice = &purifier;
		float deviceHitTime = 0.0f;
		float deviceExitTime = 1.0f;
		const auto clipAxis = [&](float start, float end, float extent) {
			const float delta = end - start;
			if (std::fabs(delta) < 0.0001f)
				return std::fabs(start) <= extent;
			const float a = (-extent - start) / delta;
			const float b = (extent - start) / delta;
			deviceHitTime = std::max(deviceHitTime, std::min(a, b));
			deviceExitTime = std::min(deviceExitTime, std::max(a, b));
			return deviceHitTime <= deviceExitTime;
		};
		const auto& footprint = m_CampaignGround[2].purifierFootprint;
		const bool strikesDefenseDevice = !remove && defenseDevice &&
			projectile.ownerType == ProjectileOwnerVoid &&
			(defendingPurifier ?
				clipAxis(projectile.previousPosition.x - footprint.x, projectile.position.x - footprint.x, footprint.halfWidth) &&
				clipAxis(projectile.previousPosition.y - footprint.y, projectile.position.y - footprint.y, footprint.halfHeight) :
				DistanceToSegment(*defenseDevice, projectile.previousPosition, projectile.position) < 1.2f);
		if (m_Mode == FirstLevel && !strikesDefenseDevice &&
			!IsFirstLevelAreaWalkable(projectile.position.x, projectile.position.y, 0.08f))
			remove = true;
		if (m_Mode == OnFoot &&
			!CanMoveTo(projectile.position.x, projectile.position.y, 0.08f))
			remove = true;

		if (!remove && projectile.ownerType == ProjectileOwnerVoid)
		{
			const WorldPoint* target = nullptr;
			float nearest = 0.0f;
			auto consider = [&](const WorldPoint& point, float radius = 0.5f) {
				if (DistanceToSegment(point, projectile.previousPosition, projectile.position) >= radius)
					return false;
				const float distance = Length(point.x - projectile.previousPosition.x,
					point.y - projectile.previousPosition.y);
				if (target && distance >= nearest)
					return false;
				target = &point;
				nearest = distance;
				return true;
			};
			if (m_PlayerHealth > 0.0f)
				consider(m_Player);
			LevelSurvivor* hitNpc = nullptr;
			auto& survivors = m_Mode == FirstLevel ? m_LevelSurvivors : m_TutorialSurvivors;
			for (LevelSurvivor& npc : survivors)
				if (npc.health > 0.0f && consider(npc.position))
					hitNpc = &npc;
			if (strikesDefenseDevice && (defendingPurifier ?
				(!target || Length(movementX, movementY) * deviceHitTime <= nearest) :
				consider(*defenseDevice, 1.2f)))
			{
				DamageCampaignDefenseDevice(static_cast<float>(projectile.damage));
				remove = true;
			}
			else if (hitNpc)
			{
				hitNpc->health -= (hitNpc->confused ? 0.5f : 1.0f) *
					(projectile.ownerId == static_cast<int>(VoidKind::Ranged) ? RangedVoidStatMultiplier : 1);
				hitNpc->healthBarUntil = m_TotalTime + 3.0f;
				hitNpc->hitFlashUntil = m_TotalTime + HitFlashDuration;
				hitNpc->fear = 1.0f;
				remove = true;
			}
			else if (target == &m_Player)
			{
				if (m_DamageCooldown <= 0.0f && m_DodgeTimer <= 0.0f)
				{
					m_PlayerHealth -= projectile.damage;
					m_PlayerHitFlashUntil = m_TotalTime + HitFlashDuration;
					m_DamageCooldown = 0.35f;
				}
				remove = true;
			}
		}

		if (!remove && !projectile.targetsPlayerOnly && (projectile.ownerType == ProjectileOwnerPlayer ||
			projectile.ownerType == ProjectileOwnerSurvivor))
		{
			VoidPortal* closest = nullptr;
			float distance = 0.0f;
			for (VoidPortal& portal : m_VoidPortals)
			{
				if (!portal.IsHitBy(projectile.previousPosition, projectile.position))
					continue;
				const float candidate = Length(portal.position.x - projectile.previousPosition.x,
					portal.position.y - projectile.previousPosition.y);
				if (!closest || candidate < distance)
				{
					closest = &portal;
					distance = candidate;
				}
			}
			if (closest)
			{
				closest->Damage(projectile.damage, m_TotalTime);
				remove = true;
				if (closest->health <= 0 && m_Mode == OnFoot &&
					projectile.ownerType == ProjectileOwnerPlayer)
					AwardExperience(100, closest->position);
			}
		}

		for (size_t enemyIndex = 0;
			projectile.ownerType == ProjectileOwnerPlayer && enemyIndex < m_Enemies.size() && !remove;
			++enemyIndex)
		{
			Enemy& enemy = m_Enemies[enemyIndex];
			if (enemy.active && enemy.health > 0 && HitsEnemy(enemy, projectile))
			{
				ApplyProjectileHit(enemy, projectile.damage);
				remove = true;
				if (enemy.health <= 0)
				{
					AwardExperience(enemy.kind == VoidKind::Ranged ? 75 :
						enemy.kind == VoidKind::Heavy ? 125 : 25, enemy.position);
					if (NpcsHostileToPlayer() && ++m_CampaignRecoveryKills >= CampaignRecoveryTarget)
					{
						ResetKillProgress();
						SetMessage(L"공허종 50마리를 처치했습니다. 생존자들이 적대 태세를 해제합니다.", 5.0f);
					}
				}
				if (m_Mode != FirstLevel && AllEnemiesDefeated())
					SetMessage(L"구역이 확보되었습니다. 전력 코어를 회수하십시오.", 2.5f);
			}
		}

		const bool canHitNpcs = !remove && projectile.ownerType == ProjectileOwnerPlayer &&
			!PurificationComplete();
		if (canHitNpcs && (m_Mode == FirstLevel || m_Mode == OnFoot))
		{
			std::vector<LevelSurvivor>& survivors =
				m_Mode == FirstLevel ? m_LevelSurvivors : m_TutorialSurvivors;
			for (size_t survivorIndex = 0;
				survivorIndex < survivors.size() && !remove;
				++survivorIndex)
			{
				LevelSurvivor& survivor = survivors[survivorIndex];
				if (survivor.health <= 0 ||
					Length(projectile.position.x - survivor.position.x,
						survivor.position.y - projectile.position.y) >= 0.5f)
				{
					continue;
				}

				if (projectile.isSpreadShot && !survivor.confused && !NpcsHostileToPlayer())
					continue;

				const bool wasHostile = survivor.confused;
				survivor.health -= projectile.damage;
				if (!wasHostile && survivor.health <= 0.0f)
					RecordFriendlyKill();
				survivor.healthBarUntil = m_TotalTime + 3.0f;
				survivor.hitFlashUntil = m_TotalTime + HitFlashDuration;
				survivor.fear = 1.0f;
				survivor.confused = survivor.health > 0 &&
					(survivor.confused || (survivor.armed && !survivor.erebusReinforcement));
				remove = true;
				if (survivor.health > 0)
					SetMessage(L"생존자가 공격받아 공황 상태에 빠졌습니다.", 2.2f);
				else if (wasHostile)
					SetMessage(L"적대 생존자를 제압했습니다. 어쩔 수 없는 선택이었습니다.", 2.2f);
				else
					SetMessage(L"아군을 계속 사살하면 당신에 대한 인식이 변할 것입니다.", 2.2f);
			}
		}
		if (canHitNpcs && !remove && m_Mode == OnFoot &&
			(!projectile.isSpreadShot || NpcsHostileToPlayer()))
		{
			for (size_t npcIndex = 0; npcIndex < m_NeutralNpcs.size() && !remove; ++npcIndex)
			{
				NeutralNpc& npc = m_NeutralNpcs[npcIndex];
				if (npc.dead || Length(projectile.position.x - npc.position.x,
					projectile.position.y - npc.position.y) >= 0.5f)
					continue;
				npc.health -= static_cast<float>(projectile.damage);
				npc.healthBarUntil = m_TotalTime + 3.0f;
				npc.hitFlashUntil = m_TotalTime + HitFlashDuration;
				npc.dead = npc.health <= 0.0f;
				if (npc.dead)
					RecordFriendlyKill();
				remove = true;
				SetMessage(npc.dead ? L"아군을 계속 사살하면 당신에 대한 인식이 변할 것입니다."
								 : L"승무원이 총격으로 부상했습니다.",
					2.0f);
			}
		}

		if ((m_Mode == FirstLevel || m_Mode == OnFoot) &&
			projectile.ownerType == ProjectileOwnerSurvivor && !remove)
		{
			std::vector<LevelSurvivor>& survivors =
				m_Mode == FirstLevel ? m_LevelSurvivors : m_TutorialSurvivors;
			for (size_t enemyIndex = 0; !projectile.targetsPlayerOnly && enemyIndex < m_Enemies.size() && !remove; ++enemyIndex)
			{
				Enemy& enemy = m_Enemies[enemyIndex];
				if (!enemy.active || enemy.health <= 0 || !HitsEnemy(enemy, projectile))
					continue;
				ApplyProjectileHit(enemy, projectile.damage);
				remove = true;
				if (enemy.active || enemy.health <= 0)
				{
					SetMessage(enemy.health > 0 ? L"경비대원이 공허종을 공격했습니다."
											: L"경비대원이 공허종을 제거했습니다.",
						1.4f);
				}
			}
			if (!remove && !projectile.friendlyNpcShot &&
				Length(projectile.position.x - m_Player.x, projectile.position.y - m_Player.y) < 0.5f)
			{
				m_PlayerHealth -= 9.0f;
				m_PlayerHitFlashUntil = m_TotalTime + HitFlashDuration;
				m_DamageCooldown = 0.35f;
				remove = true;
				SetMessage(L"공황 상태의 생존자가 플레이어를 적으로 오인했습니다.", 1.8f);
			}

			for (size_t survivorIndex = 0;
				!projectile.targetsPlayerOnly && survivorIndex < survivors.size() && !remove;
				++survivorIndex)
			{
				if (static_cast<int>(survivorIndex) == projectile.ownerId)
					continue;

				LevelSurvivor& survivor = survivors[survivorIndex];
				if (survivor.health <= 0 || (projectile.friendlyNpcShot && !survivor.confused) ||
					Length(projectile.position.x - survivor.position.x,
						projectile.position.y - survivor.position.y) >= 0.5f)
				{
					continue;
				}

				survivor.health -= 1.0f;
				survivor.healthBarUntil = m_TotalTime + 3.0f;
				survivor.hitFlashUntil = m_TotalTime + HitFlashDuration;
				survivor.fear = PurificationComplete() ? 0.0f : std::min(1.0f, survivor.fear + 0.35f);
				if (projectile.ownerId >= 0 &&
					static_cast<size_t>(projectile.ownerId) < survivors.size() &&
					survivors[projectile.ownerId].confused)
					survivor.FleeFrom(survivors[projectile.ownerId].position, m_TotalTime);
				survivor.confused = !PurificationComplete() && survivor.health > 0 &&
					(survivor.confused || (survivor.armed && !survivor.erebusReinforcement));
				remove = true;
				SetMessage(L"피아식별 실패로 생존자 사이에 총격이 발생했습니다.", 2.0f);
			}
			if (m_Mode == OnFoot && !projectile.friendlyNpcShot && !projectile.targetsPlayerOnly)
			{
				for (size_t npcIndex = 0; npcIndex < m_NeutralNpcs.size() && !remove; ++npcIndex)
				{
					NeutralNpc& npc = m_NeutralNpcs[npcIndex];
					if (npc.dead || Length(projectile.position.x - npc.position.x,
						projectile.position.y - npc.position.y) >= 0.5f)
						continue;
					npc.health -= 1.0f;
					npc.healthBarUntil = m_TotalTime + 3.0f;
					npc.hitFlashUntil = m_TotalTime + HitFlashDuration;
					npc.dead = npc.health <= 0.0f;
					remove = true;
					SetMessage(npc.dead ? L"공황 상태의 오인 사격으로 승무원이 사망했습니다."
									: L"승무원이 오인 사격으로 부상했습니다.",
						2.0f);
				}
			}
		}
		if (remove)
			m_Projectiles.erase(m_Projectiles.begin() + projectileIndex);
		else
			++projectileIndex;
	}
}

bool Game::OverlapsObstacle(
	float x, float y, float radius, const Obstacle& obstacle) const
{
	const float closestX = Clamp(
		x, obstacle.x - obstacle.halfWidth, obstacle.x + obstacle.halfWidth);
	const float closestY = Clamp(
		y, obstacle.y - obstacle.halfHeight, obstacle.y + obstacle.halfHeight);
	const float deltaX = x - closestX;
	const float deltaY = y - closestY;
	return deltaX * deltaX + deltaY * deltaY < radius * radius;
}

Obstacle Game::BuildMeshCollision(float x,
	float y,
	const std::string& meshName,
	float scale,
	float rotation,
	float fallbackHalfWidth,
	float fallbackHalfHeight) const
{
	float meshHalfWidth = 0.0f;
	float meshHalfHeight = 0.0f;
	if (m_ModelLibrary.GetMeshHalfExtents(
			meshName, rotation, meshHalfWidth, meshHalfHeight))
	{
		const float modelToWorldScale = scale / (TileWidth * 0.5f);
		fallbackHalfWidth = std::max(0.08f, meshHalfWidth * modelToWorldScale);
		fallbackHalfHeight = std::max(0.08f, meshHalfHeight * modelToWorldScale);
	}

	return {x,
		y,
		fallbackHalfWidth,
		fallbackHalfHeight,
		0.0f,
		0.0f,
		0.0f,
		0.0f,
		CargoCrate};
}

Obstacle Game::BuildObstacleCollision(const Obstacle& obstacle) const
{
	const char* meshName = NULL;
	float scale = 1.0f;
	if (!ResolveObstacleMesh(obstacle.type, meshName, scale))
		return obstacle;
	return BuildMeshCollision(obstacle.x,
		obstacle.y,
		meshName,
		scale,
		0.0f,
		obstacle.halfWidth,
		obstacle.halfHeight);
}

void Game::CacheBuildingCollisions(std::vector<InteriorPropPlacement>& props)
{
	for (InteriorPropPlacement& prop : props)
		prop.collision = BuildMeshCollision(prop.position.x, prop.position.y, prop.meshName,
			prop.scale, BuildingRenderer::Yaw(prop.meshName) + prop.rotation,
			prop.halfWidth, prop.halfHeight);
}

void Game::CacheNoctisBuildingCollisions()
{
	m_NoctisUnpoweredBuildingCollisions.clear();
	m_NoctisPoweredBuildingCollisions.clear();
	for (const NoctisBuilding& building : NoctisBuildings)
	{
		auto footprint = [&](const char* mesh) {
			return BuildMeshCollision(building.center.x, building.center.y, mesh,
				NoctisBuildingScale, 0.0f, building.halfWidth, building.halfHeight);
		};
		m_NoctisUnpoweredBuildingCollisions.push_back(footprint(building.unpoweredMesh));
		m_NoctisPoweredBuildingCollisions.push_back(footprint(building.poweredMesh));
	}
}

bool Game::IsBlockedByInteriorProps(float x,
	float y,
	float radius,
	const std::vector<InteriorPropPlacement>& props) const
{
	const auto first = std::lower_bound(props.begin(), props.end(), y - radius - 12.0f,
		[](const InteriorPropPlacement& prop, float row) { return prop.position.y < row; });
	for (auto it = first; it != props.end() && it->position.y <= y + radius + 12.0f; ++it)
	{
		const InteriorPropPlacement& prop = *it;
		if (std::fabs(x - prop.position.x) > radius + 12.0f ||
			std::fabs(y - prop.position.y) > radius + 12.0f)
			continue;
		if (prop.meshName.compare(0, 5, "TREE_") == 0)
			continue;
		if (OverlapsObstacle(x, y, radius, prop.collision))
			return true;
	}
	return false;
}

bool Game::IsBlockedByInteriorFixture(
	float x, float y, float radius, bool firstLevel) const
{
	if (firstLevel && IsBlockedByInteriorProps(x, y, radius, m_LevelInteriorProps))
		return true;

	const WorldPoint dockPosition = firstLevel ?
		(m_CurrentShip == 5 ? HeliosDockPosition() : FirstLevelPersonalShipDockPosition) :
		TutorialPersonalShipDockPosition;
	Obstacle landedShip = {};
	landedShip.x = dockPosition.x;
	landedShip.y = dockPosition.y;
	landedShip.halfWidth = 0.95f;
	landedShip.halfHeight = 0.95f;
	if (OverlapsObstacle(x, y, radius, landedShip))
		return true;

	if (!firstLevel)
	{
		const auto& footprints = m_NoctisSystemsOnline ?
			m_NoctisPoweredBuildingCollisions : m_NoctisUnpoweredBuildingCollisions;
		for (const Obstacle& footprint : footprints)
		{
			if (OverlapsObstacle(x, y, radius, footprint))
				return true;
		}
		const Obstacle terminal = BuildMeshCollision(TerminalPosition.x,
			TerminalPosition.y,
			"replacement_medical_terminal",
			18.0f,
			0.0f,
			0.62f,
			0.50f);
		return OverlapsObstacle(x, y, radius, terminal);
	}

	// The finale checks the purifier's own footprint in IsFirstLevelAreaWalkable.
	if (m_CurrentShip == 2)
		return false;

	for (int engineIndex = 0; engineIndex < ErebusEngineCount; ++engineIndex)
	{
		const Obstacle engine = BuildMeshCollision(m_LevelEnginePositions[engineIndex].x,
			m_LevelEnginePositions[engineIndex].y,
			"replacement_aux_engine",
			35.0f,
			0.0f,
			0.68f,
			0.58f);
		if (OverlapsObstacle(x, y, radius, engine))
			return true;
	}

	const Obstacle levelControl = BuildMeshCollision(m_LevelControlPosition.x,
		m_LevelControlPosition.y,
		"ship_console",
		24.0f,
		0.0f,
		0.72f,
		0.56f);
	return OverlapsObstacle(x, y, radius, levelControl);
}

void Game::HandleInteraction()
{
	for (size_t i = 0; i < m_TutorialSurvivors.size(); ++i)
	{
		LevelSurvivor& survivor = m_TutorialSurvivors[i];
		if (survivor.health <= 0 || !IsNear(survivor.position, 1.3f))
			continue;
		SetDialogue(SurvivorDialogue(survivor), survivor.position, 5.0f);
		survivor.talked = true;
		if (survivor.confused)
		{
			survivor.confused = false;
			survivor.fear = std::max(0.45f, survivor.fear - 0.30f);
		}
		return;
	}
	for (size_t i = 0; i < m_NeutralNpcs.size(); ++i)
	{
		NeutralNpc& npc = m_NeutralNpcs[i];
		if (npc.dead || !IsNear(npc.position, 1.25f))
			continue;
		if (PurificationComplete())
		{
			const wchar_t* line = nullptr;
			if (npc.dialogueId == 0)
				line = npc.talked ?
					L"통신장교 서윤 · 구조 요청이 섞인 원본을 전 항성계에 보냈어요. 이번엔 아무것도 지우지 않았어요." :
					L"통신장교 서윤 · 승전 방송을 세 번이나 틀었어요. 그쪽 주파수에서 답이 올까 봐 매번 사이를 비워 뒀죠.";
			else
				line = npc.talked ?
					L"정비사 라울 · 냉각관 옆에 동료들 이름을 새겼어요. 다음에 수리하러 오는 사람도 알 수 있게요." :
					L"정비사 라울 · 발전기가 돌아가요! 오늘 밤엔 대피소에서 따뜻한 물로 씻을 수 있어요.";
			SetDialogue(line, npc.position, 7.0f);
			npc.talked = !npc.talked;
			return;
		}
		if (npc.dialogueId == 0)
		{
			SetDialogue(npc.talked ? L"통신장교 서윤: 공허종의 신호에도 구조 요청이 섞여 있었어요. "
									L"지휘부는 그 부분을 지웠습니다."
								  : L"통신장교 서윤: 우리가 먼저 그 문을 열었어요... 그런데 모두 "
									L"적이 먼저 공격했다고 믿고 있어요.",
				npc.position, 5.0f);
		}
		else
		{
			SetDialogue(npc.talked ? L"정비사 라울: 살아남으면 진실을 전해 주세요. 복수만으로는 이 "
									L"함선을 다시 움직일 수 없습니다."
								  : L"정비사 라울: 냉각관이 터질 때 동료들을 두고 도망쳤습니다... "
									L"아직도 그 소리가 들립니다.",
				npc.position, 5.0f);
		}
		npc.talked = true;
		return;
	}
	if (m_CurrentShip == 0 && IsNear(TerminalPosition, 1.15f))
	{
		if (m_NoctisSystemsOnline)
		{
			m_PlayerHealth = m_PlayerMaxHealth;
			SetMessage(L"의료 장치가 체력을 회복했습니다.", 3.0f);
		}
		else
			SetMessage(L"의료 장치 전력 부족. 전력 코어를 회수해 도시 전력을 복구하십시오.", 3.0f);
		return;
	}
	for (int recordIndex = 0; recordIndex < 3; ++recordIndex)
	{
		if (m_CurrentShip != 0 || !IsNear(TutorialRecordPositions[recordIndex], 1.05f))
			continue;
		if (m_TutorialRecordOrder[recordIndex] < 0)
			m_TutorialRecordOrder[recordIndex] = static_cast<int>(std::count_if(
				m_TutorialRecordOrder, m_TutorialRecordOrder + 3, [](int order) { return order >= 0; }));
		const wchar_t* records[] = {
			L"주민 일지: 경보가 세 번 울렸다. 숲길로 나가려던 가족들을 도시 안으로 들였고, 대피소가 가득 차자 정비실을 열었다.",
			L"보안 일지: 첫 정전 직전 외곽 도로에서 보라색 흔적을 발견했다. 중계소에는 코어가 빠져 있었고 의료 장치는 예비 전력도 끊겼다.",
			L"항법 기록: 에레보스에서 같은 구조 신호가 반복된다. 도시 전력을 복구하면 개인 우주선으로 신호의 출처를 확인할 수 있다."};
		SetDialogue(records[m_TutorialRecordOrder[recordIndex]], TutorialRecordPositions[recordIndex], 12.0f);
		return;
	}
	if (m_CurrentShip == 0 && m_CoreRecovered && !m_SignalChecked && IsNear(SignalPosition, 1.05f))
	{
		m_SignalChecked = true;
		SetMessage(L"구조 신호가 사망한 승무원의 목소리를 반복하고 있습니다.", 3.2f);
		return;
	}
	if (m_Quest == FindCore && AllEnemiesDefeated() && IsNear(CorePosition, 1.2f))
	{
		m_CoreRecovered = true;
		m_Quest = ActivateNoctisSystems;
		SetMessage(L"전력 코어를 회수했습니다. 전력 중계소 입구에서 전력을 복구하십시오.", 4.0f);
		return;
	}
	if (m_CurrentShip == 0 && !m_CoreRecovered && IsNear(NoctisRelayEntrance, 1.25f))
	{
		SetMessage(L"전력 중계소 입구가 응답하지 않습니다. 전력 코어를 먼저 회수하십시오.", 4.0f);
		return;
	}
	if (m_Quest == ActivateNoctisSystems && IsNear(NoctisRelayEntrance, 1.25f))
	{
		m_NoctisSystemsOnline = true;
		m_Quest = BoardPersonalShipToErebus;
		SetMessage(L"노크티스 전력 복구 완료. 착륙장의 개인 우주선으로 돌아가 에레보스로 출항하십시오.", 5.0f);
		return;
	}
}

void Game::UpdateShip(float deltaSeconds)
{
	m_PreviousShipPosition = m_ShipPosition;
	if (m_SpecialKeys[GameKeyLeft])
		m_ShipAngle += 2.1f * deltaSeconds;
	if (m_SpecialKeys[GameKeyRight])
		m_ShipAngle -= 2.1f * deltaSeconds;
	float thrust = 0.0f;
	if (m_SpecialKeys[GameKeyUp])
		thrust += 95.0f;
	if (m_SpecialKeys[GameKeyDown])
		thrust -= 48.0f;
	const bool boostActive =
		m_SpecialKeys[GameKeyLeftShift] || m_SpecialKeys[GameKeyRightShift];
	if (boostActive)
		thrust += 135.0f;
	m_ShipVelocity.x += std::cos(m_ShipAngle) * thrust * deltaSeconds;
	m_ShipVelocity.y += std::sin(m_ShipAngle) * thrust * deltaSeconds;
	float speed = Length(m_ShipVelocity.x, m_ShipVelocity.y);
	if (speed > 180.0f)
	{
		m_ShipVelocity.x *= 180.0f / speed;
		m_ShipVelocity.y *= 180.0f / speed;
	}
	m_ShipVelocity.x *= std::pow(0.38f, deltaSeconds);
	m_ShipVelocity.y *= std::pow(0.38f, deltaSeconds);
	m_ShipPosition.x += m_ShipVelocity.x * deltaSeconds;
	m_ShipPosition.y += m_ShipVelocity.y * deltaSeconds;
	const float boundaryAmount =
		std::fabs(m_ShipPosition.x - SpaceBoundaryCenter.x) / SpaceBoundaryHalfWidth +
		std::fabs(m_ShipPosition.y - SpaceBoundaryCenter.y) / SpaceBoundaryHalfHeight;
	if (boundaryAmount > 1.0f)
	{
		const float boundaryScale = 0.985f / boundaryAmount;
		m_ShipPosition.x = SpaceBoundaryCenter.x +
			(m_ShipPosition.x - SpaceBoundaryCenter.x) * boundaryScale;
		m_ShipPosition.y = SpaceBoundaryCenter.y +
			(m_ShipPosition.y - SpaceBoundaryCenter.y) * boundaryScale;
		m_ShipVelocity.x *= -0.25f;
		m_ShipVelocity.y *= -0.25f;
		SetMessage(L"항법 경계에 도달했습니다. 항로 안쪽으로 복귀하십시오.", 1.5f);
	}
	if (SpaceAsteroidsEnabled)
		UpdateAsteroids(deltaSeconds);

	const int landing = NearbyLandingPlanet();
	if ((m_KeyPressed['e'] || m_KeyPressed['E']) && landing >= 0)
	{
		m_TravelDestinationShip = landing;
		m_Mode = Transition;
		m_TransitionTimer = 0.0f;
	}
}

void Game::UpdateAsteroids(float deltaSeconds)
{
	for (size_t i = 0; i < m_Asteroids.size(); ++i)
	{
		Asteroid& asteroid = m_Asteroids[i];
		WorldPoint previousAsteroidPosition = asteroid.position;
		asteroid.position.x += asteroid.velocity.x * deltaSeconds;
		asteroid.position.y += asteroid.velocity.y * deltaSeconds;
		asteroid.rotation += asteroid.rotationSpeed * deltaSeconds;

		float dx = m_ShipPosition.x - asteroid.position.x;
		float dy = m_ShipPosition.y - asteroid.position.y;
		float finalDistance = Length(dx, dy);
		WorldPoint relativeStart = {m_PreviousShipPosition.x - previousAsteroidPosition.x,
			m_PreviousShipPosition.y - previousAsteroidPosition.y};
		WorldPoint relativeEnd = {dx, dy};
		const WorldPoint relativeOrigin = {0.0f, 0.0f};
		float sweptDistance = DistanceToSegment(relativeOrigin, relativeStart, relativeEnd);
		const float collisionRadius = asteroid.collisionRadius;
		if (sweptDistance <= collisionRadius)
		{
			const float startDistance = Length(relativeStart.x, relativeStart.y);
			const WorldPoint normal = startDistance >= collisionRadius
				? WorldPoint{relativeStart.x / startDistance, relativeStart.y / startDistance}
				: (finalDistance > 0.01f ? WorldPoint{dx / finalDistance, dy / finalDistance}
										: WorldPoint{1.0f, 0.0f});
			m_ShipPosition = {asteroid.position.x + normal.x * (collisionRadius + 1.0f),
				asteroid.position.y + normal.y * (collisionRadius + 1.0f)};
			const float inwardSpeed = (m_ShipVelocity.x - asteroid.velocity.x) * normal.x +
				(m_ShipVelocity.y - asteroid.velocity.y) * normal.y;
			if (inwardSpeed < 0.0f)
			{
				m_ShipVelocity.x -= normal.x * inwardSpeed * 1.35f;
				m_ShipVelocity.y -= normal.y * inwardSpeed * 1.35f;
			}
			if (m_DamageCooldown <= 0.0f)
			{
				m_ShipHealth = std::max(0.0f, m_ShipHealth - 12.0f);
				m_DamageCooldown = 1.0f;
				m_ShipImpactFlash = 0.45f;
				SetMessage(L"운석 피격! 선체 손상과 항로 이탈이 발생했습니다.", 2.0f);
			}
		}
		if (!IsInsideSpaceBoundary(asteroid.position))
			RespawnAsteroid(asteroid, i);
	}

	if (m_ShipHealth <= 0.0f)
	{
		m_ShipHealth = 35.0f;
		m_ShipPosition = {0.0f, std::max(0.0f, m_ShipPosition.y - 90.0f)};
		m_PreviousShipPosition = m_ShipPosition;
		m_ShipVelocity = {0.0f, 0.0f};
		SetMessage(L"비상 자동 항법이 작동했습니다. 선체 내구도 35%로 복구합니다.", 3.0f);
	}
}

void Game::RespawnAsteroid(Asteroid& asteroid, size_t asteroidIndex)
{
	std::mt19937 random(
		m_LevelSeed + (++m_AsteroidSpawnCounter * 2654435761u) + static_cast<unsigned int>(asteroidIndex));
	std::uniform_real_distribution<float> unit(-1.0f, 1.0f);
	std::uniform_real_distribution<float> angleDistribution(0.0f, Pi * 2.0f);
	std::uniform_real_distribution<float> speedDistribution(24.0f, 48.0f);
	std::uniform_real_distribution<float> radiusDistribution(19.0f, 32.0f);
	float normalizedX = 0.0f;
	float normalizedY = 0.0f;
	bool nearPlanet;
	do
	{
		normalizedX = unit(random);
		normalizedY = unit(random);
		asteroid.position = {SpaceBoundaryCenter.x + normalizedX * SpaceBoundaryHalfWidth,
			SpaceBoundaryCenter.y + normalizedY * SpaceBoundaryHalfHeight};
		nearPlanet = false;
		for (int i = 0; i < 6; ++i)
		{
			const WorldPoint planet = FixedShipPosition(i);
			if (Length(asteroid.position.x - planet.x, asteroid.position.y - planet.y) <
				PlanetVisualRadiusInWorld(i) + 35.0f)
			{
				nearPlanet = true;
				break;
			}
		}
	} while (nearPlanet || std::fabs(normalizedX) + std::fabs(normalizedY) > 0.82f ||
		Length(asteroid.position.x - m_ShipPosition.x, asteroid.position.y - m_ShipPosition.y) < 115.0f);
	const float angle = angleDistribution(random);
	const float speed = speedDistribution(random);
	asteroid.velocity = {std::cos(angle) * speed, std::sin(angle) * speed};
	asteroid.radius = radiusDistribution(random);
	asteroid.collisionRadius = m_ModelLibrary.GetIsometricMeanRadius(AsteroidMesh(asteroid.radius), 1.0f)
		* asteroid.radius * AsteroidMeshScale / SpaceViewScale;
	asteroid.rotation = angleDistribution(random);
	asteroid.rotationSpeed = unit(random) * 0.75f;
}

bool Game::IsNear(const WorldPoint& point, float distance) const
{
	return Length(m_Player.x - point.x, m_Player.y - point.y) <= distance;
}

bool Game::AllEnemiesDefeated() const
{
	if (m_Mode == OnFoot && m_CurrentShip == 0 && m_NoctisCombatCleared)
		return true;
	for (const VoidPortal& portal : m_VoidPortals)
		if (portal.health > 0)
			return false;
	for (size_t i = 0; i < m_Enemies.size(); ++i)
		if (m_Enemies[i].health > 0)
			return false;
	return true;
}

bool Game::AllStoryDocumentsRead() const
{
	if (m_StoryDocuments.size() != (m_CurrentShip == 3 ? AsterionRecordCount : ErebusRecordCount))
		return false;
	for (size_t documentIndex = 0; documentIndex < m_StoryDocuments.size(); ++documentIndex)
		if (!m_StoryDocuments[documentIndex].read)
			return false;
	return true;
}

bool Game::AreLevelEnginesActive() const
{
	for (int engineIndex = 0; engineIndex < ErebusEngineCount; ++engineIndex)
		if (!m_LevelEngineActive[engineIndex])
			return false;
	return true;
}

bool Game::IsInsideSpaceBoundary(const WorldPoint& point) const
{
	const float normalized = std::fabs(point.x - SpaceBoundaryCenter.x) / SpaceBoundaryHalfWidth +
		std::fabs(point.y - SpaceBoundaryCenter.y) / SpaceBoundaryHalfHeight;
	return normalized <= 1.0f;
}

void Game::SetMessage(const std::wstring& message, float seconds)
{
	m_Message = message;
	m_MessageTimer = seconds;
}

ScreenPoint Game::WorldToScreen(float x, float y, float height) const
{
	float cameraX = (m_Player.x - m_Player.y) * TileWidth * 0.5f;
	float cameraY = -(m_Player.x + m_Player.y) * TileHeight * 0.5f;
	ScreenPoint point = {(x - y) * TileWidth * 0.5f - cameraX,
		-(x + y) * TileHeight * 0.5f - cameraY - 30.0f + height};
	return point;
}

std::wstring Game::ObjectiveText() const
{
	if (PurificationComplete() && m_Mode == ShipControl)
		return L"자유 비행 · 원하는 행성에 접근해 착륙 [E]";
	if (PurificationComplete() && (m_Mode == OnFoot || m_Mode == FirstLevel))
		return std::wstring(FixedShipName(m_CurrentShip)) +
			L" · 정화 완료 · 개인 우주선에서 자유 출항 [E]";
	if (m_Mode == ShipControl || m_Mode == Transition)
		return std::wstring(L"항로 목표 · ") + FixedShipName(m_TravelDestinationShip);
	if (m_Mode == Complete)
		if (m_CurrentShip == 4)
			return L"베스퍼 착륙 완료 · 지상 구역 준비 중";
	if (m_Mode == Complete)
		return m_CurrentShip == 3 ? L"아스테리온 도착 · 지상 구역 준비 중"
			: L"은하계의 중심 폐허 행성 착륙: 다음 장으로 이어지는 항로를 확보했습니다";
	if (m_Mode == FirstLevel)
	{
		if (m_CurrentShip == 2 || m_CurrentShip >= 4)
			return CampaignGroundObjective();
		if (m_CurrentShip == 3)
			return AllStoryDocumentsRead() && m_AsterionWitnessHeard ?
				L"아스테리온 · 개인 우주선에서 베스퍼로 출항 [E]" :
				L"아스테리온 · 침략 기록과 공허종 증언을 조사하십시오";
		if (AllStoryDocumentsRead())
			return L"에레보스: 개인 우주선에서 아스테리온으로 출항하십시오 [E]";
		return L"에레보스: 현장 자료를 조사하십시오 [E]";
	}

	if ((m_Mode == ShipControl || m_Mode == Transition) && m_Quest == ReturnToNoctis)
		return L"목표: 노크티스 행성에 착륙하십시오";
	if ((m_Mode == ShipControl || m_Mode == Transition) && m_Quest == FlyToStation)
		return L"목표: 은하계의 중심 폐허 행성에 착륙하십시오";
	if (m_Quest == FindCore && !AllEnemiesDefeated())
		return L"목표: 출현구를 파괴하고 남은 공허종을 처치하십시오";
	if (m_Quest == FindCore)
		return L"목표: 전력 코어를 회수하십시오 [E]";
	if (m_Quest == ActivateNoctisSystems)
		return L"목표: 전력 중계소 입구에서 전력을 복구하십시오 [E]";
	if (m_Quest == BoardPersonalShipToErebus)
		return L"목표: 착륙장의 개인 우주선으로 복귀하십시오 [E]";
	if (m_Quest == FlyToSignal)
		return L"목표: 에레보스 행성에 착륙하십시오";
	if (m_Quest == BoardPersonalShipToStation)
		return L"목표: 개인 우주선으로 복귀하여 은하계의 중심 폐허 행성 항로를 선택하십시오 [E]";
	return L"현재 위치: 노크티스 행성";
}

std::vector<std::wstring> Game::ObjectiveLines() const
{
	if (PurificationComplete())
		return {ObjectiveText()};
	std::vector<std::wstring> objectives;
	const auto destroyed = std::count_if(m_VoidPortals.begin(), m_VoidPortals.end(),
		[](const VoidPortal& portal) { return portal.health <= 0; });
	const auto remaining = std::count_if(m_Enemies.begin(), m_Enemies.end(),
		[](const Enemy& enemy) { return enemy.health > 0; });
	if (m_Mode == OnFoot && m_Quest == FindCore && !AllEnemiesDefeated())
	{
		objectives.push_back(L"모든 공허종 출현구 파괴 [" + std::to_wstring(destroyed) +
			L"/" + std::to_wstring(m_VoidPortals.size()) + L"]");
		objectives.push_back(L"남은 공허종 처치 [" + std::to_wstring(remaining) + L"마리]");
		if (m_Mode == OnFoot)
			return objectives;
	}
	if (m_Mode == FirstLevel)
	{
		if (m_CurrentShip == 2 || m_CurrentShip >= 4)
			return {CampaignGroundObjective()};
		const auto read = std::count_if(m_StoryDocuments.begin(), m_StoryDocuments.end(),
			[](const StoryDocument& document) { return document.read; });
		return {
			L"현장 자료 조사 [" + std::to_wstring(read) + L"/" + std::to_wstring(m_StoryDocuments.size()) + L"]",
			ObjectiveText()
		};
	}
	objectives.push_back(ObjectiveText());
	return objectives;
}

std::string Game::BuildMonitoringJson() const
{
	const char* modeName = "on_foot";
	switch (m_Mode)
	{
		case ShipControl: modeName = "ship_control"; break;
		case Transition: modeName = "transition"; break;
		case FirstLevel: modeName = m_CurrentShip == 3 ? "asterion_level_2" : "erebus_level_1"; break;
		case Complete: modeName = "complete"; break;
		default: break;
	}
	const char* currentRegion = m_CurrentShip == 5 ? "helios" :
		m_CurrentShip == 4 ? "vesper" : m_CurrentShip == 3 ? "asterion" :
		m_CurrentShip == 2 ? "station" : m_CurrentShip == 1 ? "erebus" : "noctis";
	const bool erebusActive = m_Mode == FirstLevel && m_CurrentShip == 1;
	const bool asterionActive = m_Mode == FirstLevel && m_CurrentShip == 3;
	const bool erebusGenerated = m_GroundStates[1].visited;
	const auto& erebusNpcs = erebusActive ? m_LevelSurvivors : m_GroundStates[1].survivors;
	const auto& erebusEnemies = erebusActive ? m_Enemies : m_GroundStates[1].enemies;
	const auto& asterionNpcs = asterionActive ? m_LevelSurvivors : m_GroundStates[3].survivors;
	const auto& asterionEnemies = asterionActive ? m_Enemies : m_GroundStates[3].enemies;
	const int erebusSize = erebusActive ? m_FirstLevelSize : m_GroundStates[1].size;

	int noctisNpcAlive = 0;
	for (size_t index = 0; index < m_TutorialSurvivors.size(); ++index)
		if (m_TutorialSurvivors[index].health > 0.0f)
			++noctisNpcAlive;
	for (size_t index = 0; index < m_NeutralNpcs.size(); ++index)
		if (!m_NeutralNpcs[index].dead && m_NeutralNpcs[index].health > 0.0f)
			++noctisNpcAlive;
	const int noctisNpcTotal =
		static_cast<int>(m_TutorialSurvivors.size() + m_NeutralNpcs.size());

	const auto living = [](const auto& actors) {
		return std::count_if(actors.begin(), actors.end(), [](const auto& actor) { return actor.health > 0; });
	};
	const auto& noctisEnemies = m_Mode == OnFoot ? m_Enemies : m_GroundStates[0].enemies;
	const auto noctisMobAlive = living(noctisEnemies);
	const auto noctisMobTotal = noctisEnemies.size();
	const auto erebusNpcAlive = living(erebusNpcs);
	const auto erebusNpcTotal = erebusNpcs.size();
	const auto erebusMobAlive = living(erebusEnemies);
	const auto erebusMobTotal = erebusEnemies.size();

	const std::string noctisStatus = m_CurrentShip == 0
		? (m_CoreRecovered ? "current_secured" : "current_emergency")
		: (m_CoreRecovered ? "secured" : "emergency");
	const auto secured = [this](int ship)
	{
		return m_CurrentShip == ship ? "current_secured" : "secured";
	};
	const std::string erebusStatus = PurificationComplete() ? secured(1) : !erebusGenerated
		? "unvisited"
		: (m_CurrentShip == 1 ? "current_contested" : "contested");
	const std::string stationStatus = PurificationComplete() ? secured(2) :
		m_CurrentShip == 2 ? "current_reached" : "unvisited";

	std::ostringstream json;
	json << std::fixed << std::setprecision(2);
	json << "{\"schemaVersion\":4,\"sequence\":" << m_MonitoringSequence
		 << ",\"mapRevision\":" << m_MonitoringMapRevision
		 << ",\"shipCount\":5"
		 << ",\"gameMode\":" << JsonString(modeName)
		 << ",\"currentRegion\":" << JsonString(currentRegion)
		 << ",\"regions\":[";
	json << "{\"id\":\"noctis\",\"name\":" << JsonString(L"연구선 노크티스")
		 << ",\"status\":" << JsonString(noctisStatus)
		 << ",\"npcAlive\":" << noctisNpcAlive << ",\"npcTotal\":" << noctisNpcTotal
		 << ",\"mobAlive\":" << noctisMobAlive << ",\"mobTotal\":" << noctisMobTotal
		 << ",\"atmosphere\":{\"profile\":\"emergency_recovery\",\"fear\":"
			<< (PurificationComplete() ? 0 : 64) << ",\"contamination\":18,\"power\":"
		 << (m_NoctisSystemsOnline ? 82 : 24) << "}"
		 << ",\"mapAvailable\":true,\"bounds\":{\"minX\":-34,\"maxX\":22,\"minY\":-34,\"maxY\":22}},";
	json << "{\"id\":\"erebus\",\"name\":" << JsonString(L"거대 행성 에레보스")
		 << ",\"status\":" << JsonString(erebusStatus)
		 << ",\"npcAlive\":" << erebusNpcAlive << ",\"npcTotal\":" << erebusNpcTotal
		 << ",\"mobAlive\":" << erebusMobAlive << ",\"mobTotal\":" << erebusMobTotal
		 << ",\"atmosphere\":{\"profile\":\"contested_refugee_ship\",\"fear\":"
			<< (PurificationComplete() ? 0 : 88) << ",\"contamination\":73,\"power\":"
		 << (m_ErebusSystemsOnline ? 68 : 19) << "}"
		 << ",\"mapAvailable\":" << (erebusGenerated ? "true" : "false")
		 << ",\"bounds\":{\"minX\":" << -erebusSize / 2
		 << ",\"maxX\":" << erebusSize / 2 - 1
		 << ",\"minY\":" << -erebusSize / 2
		 << ",\"maxY\":" << erebusSize / 2 - 1 << "}},";
	const ShipLevelProfile remoteShipProfiles[] = {
		Level02AsterionProfile(), Level03VesperProfile(), Level04HeliosProfile()};
	json << "{\"id\":\"asterion\",\"name\":" << JsonString(L"잠식된 거대 행성 아스테리온")
		<< ",\"status\":" <<
			JsonString(PurificationComplete() ? secured(3) : asterionActive ? "current_contested" :
			m_GroundStates[3].visited ? "contested" : "unvisited")
		<< ",\"npcAlive\":" << living(asterionNpcs) << ",\"npcTotal\":" << asterionNpcs.size()
		<< ",\"mobAlive\":" << living(asterionEnemies) << ",\"mobTotal\":" << asterionEnemies.size()
		<< ",\"atmosphere\":{\"profile\":\"quarantine_silence\",\"fear\":"
			<< (PurificationComplete() ? 0 : 79) << ",\"contamination\":61,\"power\":46}"
		<< ",\"mapAvailable\":" << (m_GroundStates[3].visited ? "true" : "false")
		<< ",\"bounds\":{\"minX\":-360,\"maxX\":359,\"minY\":-360,\"maxY\":359}},";
	for (int profileIndex = 1; profileIndex < 3; ++profileIndex)
	{
		const ShipLevelProfile& profile = remoteShipProfiles[profileIndex];
		json << "{\"id\":" << JsonString(profile.id) << ",\"name\":" << JsonString(profile.name)
			 << ",\"status\":" <<
				JsonString(PurificationComplete() ? secured(profileIndex + 3) : profile.status)
			 << ",\"npcAlive\":" << profile.npcAlive << ",\"npcTotal\":" << profile.npcTotal
			 << ",\"mobAlive\":" << (PurificationComplete() ? 0 : profile.voidAlive)
				<< ",\"mobTotal\":" << profile.voidTotal
			 << ",\"atmosphere\":{\"profile\":" << JsonString(profile.atmosphereProfile)
			 << ",\"fear\":" << (PurificationComplete() ? 0 : profile.fear)
				<< ",\"contamination\":" << profile.contamination
			 << ",\"power\":" << profile.power << "}"
			 << ",\"mapAvailable\":false,\"bounds\":{\"minX\":-64,\"maxX\":64,\"minY\":-64,\"maxY\":64}},";
	}
	json << "{\"id\":\"station\",\"name\":" << JsonString(L"은하계의 중심 폐허 행성")
		 << ",\"status\":" << JsonString(stationStatus)
		 << ",\"npcAlive\":0,\"npcTotal\":0,\"mobAlive\":0,\"mobTotal\":0"
		 << ",\"atmosphere\":{\"profile\":\"unknown\",\"fear\":0,\"contamination\":0,\"power\":0}"
		 << ",\"mapAvailable\":false,\"bounds\":{\"minX\":-1,\"maxX\":1,\"minY\":-1,\"maxY\":1}}],";
	const bool playerVisible = m_Mode == OnFoot || m_Mode == FirstLevel;
	json << "\"player\":{\"visible\":" << (playerVisible ? "true" : "false")
		 << ",\"region\":" << JsonString(currentRegion)
		 << ",\"position\":{\"x\":" << m_Player.x << ",\"y\":" << m_Player.y << "}},";
	json << "\"npcs\":[";
	bool firstNpc = true;
	auto appendNpc = [this, &json, &firstNpc](const std::string& id,
		const std::wstring& name,
		const char* region,
		const char* state,
		float health,
		float maxHealth,
		float fear,
		bool armed,
		int squad,
		const WorldPoint& position)
	{
		if (PurificationComplete() && health > 0.0f)
		{
			state = "stable";
			fear = 0.0f;
		}
		if (!firstNpc)
			json << ',';
		firstNpc = false;
		json << "{\"id\":" << JsonString(id) << ",\"name\":" << JsonString(name)
			 << ",\"region\":" << JsonString(region) << ",\"state\":" << JsonString(state)
			 << ",\"health\":" << std::max(0.0f, health) << ",\"maxHealth\":" << maxHealth
			 << ",\"fear\":" << std::max(0.0f, fear)
			 << ",\"armed\":" << (armed ? "true" : "false")
			 << ",\"squad\":" << (squad >= 0 ? std::to_string(squad + 1) : "null")
			 << ",\"position\":{\"x\":" << position.x << ",\"y\":" << position.y << "}}";
	};

	for (size_t index = 0; index < m_TutorialSurvivors.size(); ++index)
	{
		const LevelSurvivor& npc = m_TutorialSurvivors[index];
		const char* state = npc.health <= 0.0f
			? "dead"
			: (npc.confused ? "panic" : (npc.fear >= 0.60f ? "frightened" : "stable"));
		appendNpc("noctis_survivor_" + std::to_string(index),
			SurvivorRoleName(npc.pattern, PurificationComplete()), "noctis", state,
				npc.health, 3.0f, npc.fear, npc.armed, npc.squadId, npc.position);
	}
	for (size_t index = 0; index < m_NeutralNpcs.size(); ++index)
	{
		const NeutralNpc& npc = m_NeutralNpcs[index];
		const std::wstring name = npc.dialogueId == 0 ? L"통신장교 서윤" :
			(npc.dialogueId == 1 ? L"정비사 라울" : L"노크티스 승무원");
		appendNpc("noctis_crew_" + std::to_string(index), name, "noctis",
			npc.dead || npc.health <= 0.0f ? "dead" : "stable", npc.health, 3.0f, 0.0f, false, -1, npc.position);
	}
	auto appendSurvivors = [&](const std::vector<LevelSurvivor>& survivors, const char* region) {
		for (size_t index = 0; index < survivors.size(); ++index)
		{
			const LevelSurvivor& npc = survivors[index];
			const char* state = npc.health <= 0.0f
				? "dead"
				: (npc.confused ? "panic" : (npc.fear >= 0.60f ? "frightened" : "stable"));
			appendNpc(std::string(region) + "_survivor_" + std::to_string(index),
				SurvivorRoleName(npc.pattern, PurificationComplete()), region, state,
					npc.health, 3.0f, npc.fear, npc.armed, npc.squadId, npc.position);
		}
	};
	appendSurvivors(erebusNpcs, "erebus");
	appendSurvivors(asterionNpcs, "asterion");
	for (int shipIndex = 1; shipIndex < 3; ++shipIndex)
	{
		const ShipLevelProfile& profile = remoteShipProfiles[shipIndex];
		for (int npcIndex = 0; npcIndex < 20; ++npcIndex)
		{
			const bool alive = npcIndex < profile.npcAlive;
			const float fear = alive
				? 0.38f + static_cast<float>((npcIndex * 13 + shipIndex * 19) % 57) / 100.0f
				: 1.0f;
			const char* state = !alive ? "dead" : (fear >= 0.78f ? "panic" : "frightened");
			const WorldPoint position = {
				-48.0f + static_cast<float>((npcIndex % 5) * 21),
				-46.0f + static_cast<float>((npcIndex / 5) * 27)};
			appendNpc(std::string(profile.id) + "_survivor_" +
					std::to_string(npcIndex),
				L"원격 생존 신호 " + std::to_wstring(npcIndex + 1),
				profile.id,
				state,
				alive ? 3.0f : 0.0f,
				3.0f,
				fear,
				npcIndex % 3 == 0,
				-1,
				position);
		}
	}
	json << "],\"mobs\":[";
	bool firstMob = true;
	auto appendMobs = [&](const std::vector<Enemy>& enemies, const char* region, int defaultHealth) {
		for (size_t index = 0; index < enemies.size(); ++index)
		{
			const Enemy& enemy = enemies[index];
			if (enemy.health <= 0)
				continue;
			if (!firstMob)
				json << ',';
			firstMob = false;
			json << "{\"id\":" << JsonString((std::string(region) + "_void_") + std::to_string(index))
				 << ",\"region\":" << JsonString(region)
				 << ",\"health\":" << enemy.health << ",\"maxHealth\":" << (enemy.kind == VoidKind::Heavy ? HeavyVoidMaxHealth : enemy.kind == VoidKind::Ranged ? RangedVoidMaxHealth : defaultHealth)
				 << ",\"position\":{\"x\":" << enemy.position.x << ",\"y\":" << enemy.position.y << "}}";
		}
	};
	appendMobs(noctisEnemies, "noctis", 2);
	appendMobs(erebusEnemies, "erebus", 3);
	appendMobs(asterionEnemies, "asterion", 3);
	json << "],\"objects\":[";
	bool firstObject = true;
	auto appendObject = [&json, &firstObject](const std::string& id,
		const std::wstring& name,
		const char* region,
		const char* type,
		const WorldPoint& position)
	{
		if (!firstObject)
			json << ',';
		firstObject = false;
		json << "{\"id\":" << JsonString(id) << ",\"name\":" << JsonString(name)
			 << ",\"region\":" << JsonString(region) << ",\"type\":" << JsonString(type)
			 << ",\"position\":{\"x\":" << position.x << ",\"y\":" << position.y << "}}";
	};
	appendObject("noctis_terminal", L"의료 장치", "noctis", "terminal", TerminalPosition);
	for (size_t index = 0; index < 3; ++index)
		appendObject("noctis_record_" + std::to_string(index), L"함선 기록", "noctis", "document", TutorialRecordPositions[index]);
	if (!m_CoreRecovered)
		appendObject("noctis_core", L"항법 코어", "noctis", "core", CorePosition);
	if (m_CoreRecovered && !m_SignalChecked)
		appendObject("noctis_signal", L"구조 신호 단말", "noctis", "terminal", SignalPosition);
	appendObject("noctis_power_relay", L"전력 중계소 입구", "noctis", "power_relay", NoctisRelayEntrance);
	appendObject("noctis_personal_ship", L"개인 우주선", "noctis", "ship", TutorialPersonalShipDockPosition);
	for (int ship : {1, 3})
	{
		if (!m_GroundStates[ship].visited)
			continue;
		const char* region = ship == 1 ? "erebus" : "asterion";
		const auto& documents = m_Mode == FirstLevel && m_CurrentShip == ship ?
			m_StoryDocuments : m_GroundStates[ship].documents;
		for (const StoryDocument& document : documents)
			appendObject(std::string(region) + "_record_" + std::to_string(document.documentId),
				L"현장 기록", region, "document", document.position);
		appendObject(std::string(region) + "_personal_ship", L"개인 우주선", region, "ship",
			FirstLevelPersonalShipDockPosition);
	}
	if (!PurificationComplete() && m_GroundStates[3].visited)
		appendObject("asterion_witness", L"공허종 증언자", "asterion", "terminal", AsterionWitnessPosition);
	json << "]}";
	return json.str();
}

std::string Game::BuildMonitoringMapJson() const
{
	std::ostringstream json;
	json << std::fixed << std::setprecision(2);
	json << "{\"schemaVersion\":3,\"mapRevision\":" << m_MonitoringMapRevision
		 << ",\"terrain\":{\"noctis\":[";
	bool firstTerrainTile = true;
	for (int tileY = -34; tileY <= 22; ++tileY)
	{
		for (int tileX = -34; tileX <= 22; ++tileX)
		{
			if (!IsTutorialFloor(static_cast<float>(tileX), static_cast<float>(tileY)))
				continue;
			bool roomTile = false;
			const int roomCenters[] = {-13, 13};
			for (int centerX = 0; centerX < 2 && !roomTile; ++centerX)
				for (int centerY = 0; centerY < 2 && !roomTile; ++centerY)
					roomTile = std::abs(tileX - roomCenters[centerX]) <= 8 &&
						std::abs(tileY - roomCenters[centerY]) <= 8;
			if (!firstTerrainTile)
				json << ',';
			firstTerrainTile = false;
			json << "[" << tileX << ',' << tileY << ',' << (roomTile ? 2 : 1) << "]";
		}
	}
	json << "],\"erebus\":[";
	for (int ship : {1, 3})
	{
		if (ship == 3)
			json << "],\"asterion\":[";
		firstTerrainTile = true;
		const bool active = m_Mode == FirstLevel && m_CurrentShip == ship;
		const auto& tiles = active ? m_FirstLevelTiles : m_GroundStates[ship].tiles;
		const int size = active ? m_FirstLevelSize : m_GroundStates[ship].size;
		const int half = size / 2;
		for (int y = 0; y < size; y += 8)
			for (int x = 0; x < size; x += 8)
			{
				if (!firstTerrainTile)
					json << ',';
				firstTerrainTile = false;
				json << '[' << x - half + 3.5f << ',' << y - half + 3.5f << ','
					<< tiles[(y + 4) * size + x + 4] << ",8]";
			}
	}
	json << "]}}";
	return json.str();
}

void Game::RebuildMonitoringMapCache()
{
	++m_MonitoringMapRevision;
	m_MonitoringMapJson = BuildMonitoringMapJson();
	if (m_MonitoringServer != NULL && m_MonitoringServer->IsRunning())
		m_MonitoringServer->SetMapJson(m_MonitoringMapJson);
}

void Game::PublishMonitoringState(float deltaSeconds, bool force)
{
	if (m_MonitoringServer == NULL || !m_MonitoringServer->IsRunning())
		return;
	m_MonitoringPublishTimer += deltaSeconds;
	if (!force && m_MonitoringPublishTimer < 0.10f)
		return;
	m_MonitoringPublishTimer = 0.0f;
	++m_MonitoringSequence;
	const std::chrono::steady_clock::time_point buildStart = std::chrono::steady_clock::now();
	const std::string stateJson = BuildMonitoringJson();
	const std::chrono::steady_clock::time_point buildEnd = std::chrono::steady_clock::now();
	m_MonitoringJsonTimeMs =
		std::chrono::duration<double, std::milli>(buildEnd - buildStart).count();
	m_MonitoringPayloadBytes = static_cast<unsigned int>(stateJson.size());
	m_MonitoringServer->SetStateJson(stateJson);
}

std::wstring Game::InteractionText() const
{
	if (m_Mode == ShipControl)
	{
		const int landing = NearbyLandingPlanet();
		if (landing < 0)
			return L"";
		return std::wstring(L"[E] 착륙 · ") + FixedShipName(landing);
	}
	if ((m_Mode == FirstLevel || m_Mode == OnFoot) && IsNear(BoardingPosition(), 1.6f))
	{
		const int destination = DepartureDestination();
		if (destination < 0)
			return L"정화 임무 완료 후 출항 가능";
		return PurificationComplete() ? L"[E] 개인 우주선 출항 · 모든 행성 자유 이동" :
			std::wstring(L"[E] 출항 · ") + FixedShipName(destination);
	}
	if (NearbyFinaleRecord() >= 0)
		return L"[E] 전후 기록 읽기";
	const int speaker = NearbyPostwarSpeaker();
	if (speaker >= 0)
	{
		const auto& npc = (m_Mode == OnFoot ? m_TutorialSurvivors : m_LevelSurvivors)[speaker];
		return std::wstring(L"[E] 대화 · ") + SurvivorRoleName(npc.pattern, true);
	}
	if (m_Mode == FirstLevel)
	{
		if (m_CurrentShip == 2 || m_CurrentShip >= 4)
			return CampaignGroundPrompt();
		if (!PurificationComplete() && m_CurrentShip == 3 &&
			IsNear(AsterionWitnessPosition, 2.0f))
			return L"[E] 공허종 증언 듣기";
		for (const auto& document : m_StoryDocuments)
			if (IsNear(document.position, 1.6f))
				return L"[E] 현장 자료 읽기";
		for (const auto& npc : m_LevelSurvivors)
			if (npc.health > 0 && !npc.confused && IsNear(npc.position, 1.4f))
				return L"[E] 생존자와 대화";
	}
	if (m_Mode != OnFoot)
		return L"";
	if (m_CurrentShip == 0 && IsNear(NoctisRelayEntrance, 1.25f))
	{
		if (!m_CoreRecovered)
			return L"[E] 전력 중계소 입구 - 전력 코어 필요";
		if (m_Quest == ActivateNoctisSystems)
			return L"[E] 노크티스 시스템 복구";
	}
	for (size_t index = 0; index < m_TutorialSurvivors.size(); ++index)
	{
		if (m_TutorialSurvivors[index].health > 0 &&
			IsNear(m_TutorialSurvivors[index].position, 1.3f))
			return L"[E] 생존자와 대화";
	}
	for (size_t i = 0; i < m_NeutralNpcs.size(); ++i)
	{
		const NeutralNpc& npc = m_NeutralNpcs[i];
		if (!npc.dead && IsNear(npc.position, 1.25f))
			return npc.dialogueId == 0 ? L"[E] 통신장교 서윤과 대화" : L"[E] 정비사 라울과 대화";
	}
	if (m_CurrentShip == 0 && IsNear(TerminalPosition, 1.15f))
		return m_NoctisSystemsOnline ? L"[E] 의료 장치 사용" : L"[E] 의료 장치 확인";
	for (int recordIndex = 0; recordIndex < 3; ++recordIndex)
		if (m_CurrentShip == 0 && IsNear(TutorialRecordPositions[recordIndex], 1.05f))
			return m_TutorialRecordOrder[recordIndex] >= 0 ? L"[E] 기록 다시 읽기" : L"[E] 함선 기록 읽기";
	if (m_CurrentShip == 0 && m_CoreRecovered && !m_SignalChecked && IsNear(SignalPosition, 1.05f))
		return L"[E] 구조 신호 조사";
	if (m_Quest == FindCore && AllEnemiesDefeated() && IsNear(CorePosition, 1.2f))
		return L"[E] 항법 코어 회수";
	if (m_Quest == ActivateNoctisSystems && IsNear(NoctisRelayEntrance, 1.25f))
		return L"[E] 전력 코어 설치 및 노크티스 전력 복구";
	return L"";
}

void Game::Render()
{
	if (m_Mode == ShipControl || m_Mode == Transition)
		RenderSpace();
	else if (m_Mode == FirstLevel)
		RenderFirstLevel();
	else if (m_Mode == Complete)
		RenderDestination();
	else
		RenderInterior();
	m_Renderer->BeginHud();
	RenderInterface();
	m_Renderer->Present(m_TotalTime);
}

Actor* Game::CreateSceneActor(const std::string& name,
	float x,
	float y,
	float height,
	int layer,
	float sortOrder,
	const Actor::RenderFunction& renderFunction,
	Actor* parent)
{
	Actor* actor = m_SceneGraph.CreateActor(name, parent);
	ActorTransform& transform = actor->LocalTransform();
	transform.x = x;
	transform.y = y;
	transform.height = height;
	actor->SetLayer(layer);
	if ((m_Mode == OnFoot || m_Mode == FirstLevel) && layer == 1 && sortOrder == x + y &&
		name != "InteriorProp" && name != "NoctisTree")
		sortOrder = WorldVisibility::SortOrder(*this, {x, y}, sortOrder);
	actor->SetSortOrder(sortOrder);
	actor->SetRenderFunction(renderFunction);
	if (m_Mode == OnFoot || m_Mode == FirstLevel)
	{
		const ScreenPoint screen = WorldToScreen(x, y, height);
		const float horizontalLimit = static_cast<float>(m_Renderer->Width()) * 0.5f + 180.0f;
		const float verticalLimit = static_cast<float>(m_Renderer->Height()) * 0.5f + 180.0f;
		actor->SetVisible(
			std::fabs(screen.x) <= horizontalLimit && std::fabs(screen.y) <= verticalLimit);
	}
	return actor;
}

void Game::RenderInterior()
{
	m_VisibleScenery.clear();
	m_SceneGraph.Clear();
	m_Renderer->BeginFrame(
		m_CurrentShip == 0 ? 0.012f : 0.018f, 0.020f, m_CurrentShip == 0 ? 0.035f : 0.045f, 1.0f);
	int width = m_Renderer->Width();
	int height = m_Renderer->Height();

	for (int x = -34; x <= 22; ++x)
	{
		for (int y = -34; y <= 22; ++y)
		{
			if (!IsTutorialFloor(static_cast<float>(x), static_cast<float>(y)))
				continue;
			ScreenPoint p = WorldToScreen(static_cast<float>(x), static_cast<float>(y));
			if (std::fabs(p.x) > width * 0.5f + TileWidth ||
				std::fabs(p.y) > height * 0.5f + TileHeight)
				continue;
			const bool landingPad = std::fabs(x + 28.0f) <= 4.0f &&
				std::fabs(y + 28.0f) <= 4.0f;
			const bool forestPath = IsNoctisForestPath(x, y);
			const bool city = IsNoctisUrban(static_cast<float>(x), static_cast<float>(y));
			const float shade = static_cast<float>((x * x + y * y) % 5) * 0.006f;
			const float brightness = forestPath && !landingPad ? RoadBrightness : 1.0f;
			m_Renderer->DrawDiamond(p.x, p.y, TileWidth, TileHeight,
				((landingPad ? 0.25f : forestPath ? 0.23f : city ? 0.17f : 0.08f) + shade) * brightness,
				((landingPad ? 0.28f : forestPath ? 0.19f : city ? 0.18f : 0.23f) + shade) * brightness,
				(landingPad ? 0.29f : forestPath ? 0.11f : city ? 0.21f : 0.10f) * brightness, 1.0f);
		}
	}

	for (const NoctisBuilding& building : NoctisBuildings)
	{
		const WorldPoint center = building.center;
		const char* mesh = m_NoctisSystemsOnline ? building.poweredMesh : building.unpoweredMesh;
		BuildingRenderer::Draw(*this, {center, mesh, NoctisBuildingScale,
			0.0f, building.halfWidth, building.halfHeight});
	}
	for (const NoctisTreePlacement& placement : NoctisTrees)
	{
		const WorldPoint position = placement.position;
		const auto bounds = BuildMeshCollision(position.x, position.y, placement.mesh,
			placement.scale, placement.yaw, 1.0f, 1.0f);
		m_VisibleScenery.push_back({position, placement.mesh, placement.scale, placement.yaw,
			bounds.halfWidth, bounds.halfHeight});
		CreateSceneActor("NoctisTree", position.x, position.y, 0.0f, 1,
			WorldVisibility::SortOrder(*this, position, position.x + position.y, true),
			[this, placement](const ActorTransform& transform)
		{
			const ScreenPoint ground = WorldToScreen(transform.x, transform.y);
			m_Renderer->DrawSoftShadow(ground.x, ground.y, 44.0f, 17.0f, 0.62f);
			float halfWidth = 0.0f;
			float halfHeight = 0.0f;
			if (m_ModelLibrary.GetMeshHalfExtents(placement.mesh, 0.0f, halfWidth, halfHeight))
				m_ModelLibrary.DrawMesh(
					m_Renderer, placement.mesh, ground.x, ground.y, placement.scale, placement.yaw);
			else
			{
				m_Renderer->DrawRect(ground.x, ground.y + 14.0f,
					8.0f, 30.0f, 0.24f, 0.15f, 0.09f, 1.0f);
				m_Renderer->DrawDiamond(ground.x, ground.y + 43.0f,
					56.0f, 63.0f, 0.10f, 0.30f, 0.13f, 1.0f);
			}
		});
	}
	DrawVoidPortals();
	CreatePersonalShipInteriorActors(TutorialPersonalShipDockPosition);
	DrawGroundCharacters();

	if (m_CurrentShip == 0)
	{
		CreateSceneActor("MedicalTerminal",
			TerminalPosition.x,
			TerminalPosition.y,
			0.0f,
			1,
			TerminalPosition.x + TerminalPosition.y,
			[this](const ActorTransform& transform)
			{
				const ScreenPoint terminal = WorldToScreen(transform.x, transform.y);
				m_Renderer->DrawSoftShadow(
					terminal.x, terminal.y - 2.0f, 54.0f, 15.0f, 0.78f);
				m_ModelLibrary.DrawMesh(m_Renderer,
					"replacement_medical_terminal",
					terminal.x,
					terminal.y,
					18.0f);
				const float hologramPulse =
					15.0f + std::sin(m_TotalTime * 4.0f) * 1.0f;
				m_ModelLibrary.DrawMesh(m_Renderer,
					"replacement_medical_hologram",
					terminal.x,
					terminal.y + 24.0f,
					hologramPulse,
					0.0f,
					m_TotalTime * 0.35f);
			});

		for (int recordIndex = 0; recordIndex < 3; ++recordIndex)
		{
			const WorldPoint recordPosition = TutorialRecordPositions[recordIndex];
			CreateSceneActor("TutorialRecord",
				recordPosition.x,
				recordPosition.y,
				0.0f,
				1,
				recordPosition.x + recordPosition.y,
				[this, recordIndex](const ActorTransform& transform)
				{
					const char* recordMeshes[] = {
						"replacement_tutorial_record_0",
						"replacement_tutorial_record_1",
						"replacement_tutorial_record_2"};
					const ScreenPoint record = WorldToScreen(transform.x, transform.y);
					m_ModelLibrary.DrawMesh(m_Renderer,
						recordMeshes[recordIndex],
						record.x,
						record.y,
						18.0f);
				});
		}

		if (!m_CoreRecovered)
		{
			CreateSceneActor("NavigationCore",
				CorePosition.x,
				CorePosition.y,
				0.0f,
				1,
				CorePosition.x + CorePosition.y,
				[this](const ActorTransform& transform)
				{
					const ScreenPoint core = WorldToScreen(transform.x, transform.y);
					m_Renderer->DrawSoftShadow(core.x, core.y, 32.0f, 12.0f, 0.65f);
					m_ModelLibrary.DrawMesh(m_Renderer,
						"replacement_nav_core_marker",
						core.x,
						core.y,
						24.0f);
				});
		}

		if (m_CoreRecovered && !m_SignalChecked)
		{
			CreateSceneActor("RescueSignal",
				SignalPosition.x,
				SignalPosition.y,
				0.0f,
				1,
				SignalPosition.x + SignalPosition.y,
				[this](const ActorTransform& transform)
				{
					const ScreenPoint signal = WorldToScreen(transform.x, transform.y);
					m_Renderer->DrawSoftShadow(signal.x, signal.y, 28.0f, 10.0f, 0.65f);
					m_ModelLibrary.DrawMesh(m_Renderer,
						"replacement_rescue_signal",
						signal.x,
						signal.y,
						22.0f);
				});
		}
	}

	const ScreenPoint relayLabel = WorldToScreen(NoctisRelayCenter.x, NoctisRelayCenter.y,
		NoctisBuildingScale * m_ModelLibrary.GetGroundedMeshHeight(
			"CITY_04_PowerPlant_Unpowered", 3.1f) + 12.0f);
	m_Renderer->DrawString(relayLabel.x - 65.0f, relayLabel.y,
		L"노크티스 전력 중계소", 0.88f, 0.82f, 0.36f, 0.95f);
	const ScreenPoint relayEntrance = WorldToScreen(NoctisRelayEntrance.x, NoctisRelayEntrance.y);
	m_Renderer->DrawDiamond(relayEntrance.x, relayEntrance.y, 28.0f, 14.0f,
		0.96f, 0.76f, 0.22f, 0.85f);
	m_Renderer->DrawString(relayEntrance.x - 48.0f, relayEntrance.y + 12.0f,
		L"중계소 입구", 1.0f, 0.87f, 0.35f, 0.95f);


	for (size_t i = 0; i < m_Projectiles.size(); ++i)
	{
		const Projectile projectile = m_Projectiles[i];
		const WorldPoint position = projectile.position;
		CreateSceneActor("Projectile",
			position.x,
			position.y,
			29.0f,
			1,
			position.x + position.y,
			[this, projectile](const ActorTransform& transform)
			{
				ScreenPoint shot = WorldToScreen(transform.x, transform.y, transform.height);
				DrawProjectileVisual(m_ModelLibrary, m_Renderer, projectile, shot.x, shot.y);
			});
	}
	m_SceneGraph.Render();
	WorldVisibility::DrawOverlays(*this);
	m_Renderer->SetSceneMetrics(m_SceneGraph.VisibleActorCount(),
		m_SceneGraph.CulledActorCount(),
		m_SceneGraph.ActorPoolSize(),
		m_SceneGraph.TransformTimeMs(),
		m_SceneGraph.SortTimeMs(),
		m_SceneGraph.ActorRenderTimeMs());

}

void Game::SetDialogue(
	const std::wstring& dialogue, const WorldPoint& speakerPosition, float seconds)
{
	m_Dialogue = dialogue;
	m_DialogueSpeakerPosition = speakerPosition;
	m_DialogueTimer = seconds;
}

void Game::DrawFlightControlConsole(float x, float y, bool powered, bool infected)
{
	m_Renderer->DrawSoftShadow(x, y - 2.0f, 148.0f, 34.0f, 0.86f);
	m_ModelLibrary.DrawMesh(m_Renderer, "ship_console", x, y, 24.0f);
	if (infected)
		m_ModelLibrary.DrawMesh(m_Renderer,
			"replacement_cockpit_status_infected",
			x,
			y + 26.0f,
			34.0f,
			0.0f,
			m_TotalTime * 0.16f,
			1.0f,
			0.0f,
			0.0f,
			0.0f,
			true);
	else if (powered)
		m_ModelLibrary.DrawMesh(m_Renderer,
			"replacement_cockpit_status_active",
			x,
			y + 31.0f,
			34.0f,
			0.0f,
			m_TotalTime * 0.35f,
			1.0f,
			0.0f,
			0.0f,
			0.0f,
			true);
}

void Game::DrawCharacter(const WorldPoint& point,
	float r,
	float g,
	float b,
	bool enemy,
	const WorldPoint& facingDirection,
	bool moving,
	bool dead,
	float attackPhase)
{
	const ScreenPoint foot = WorldToScreen(point.x, point.y);
	if (dead)
	{
		WorldPoint deathFacing = facingDirection;
		if (!enemy)
		{
			const float mouseScreenX = static_cast<float>(m_MouseX - m_Renderer->Width() / 2);
			const float mouseScreenY = static_cast<float>(m_Renderer->Height() / 2 - m_MouseY + 30);
			deathFacing = {mouseScreenX / TileWidth - mouseScreenY / TileHeight,
				-mouseScreenX / TileWidth - mouseScreenY / TileHeight};
		}
		float deathLength = Length(deathFacing.x, deathFacing.y);
		if (deathLength < 0.001f)
		{
			deathFacing = {1.0f, 0.0f};
			deathLength = 1.0f;
		}
		deathFacing.x /= deathLength;
		deathFacing.y /= deathLength;
		const float deathScreenX = (deathFacing.x - deathFacing.y) * TileWidth * 0.5f;
		const float deathScreenY = -(deathFacing.x + deathFacing.y) * TileHeight * 0.5f;
		const float deathScreenAngle = std::atan2(deathScreenY, deathScreenX);
		const float corpseScreenRotation = enemy
			? (deathScreenX >= 0.0f ? -0.18f : 0.18f)
			: deathScreenAngle - Pi * 0.5f;
		const float corpseWorldRotation =
			std::atan2(deathFacing.y, deathFacing.x) + ModelForwardAxisCorrection;
		m_Renderer->DrawSoftShadow(
			foot.x, foot.y + 3.0f, enemy ? 58.0f : 48.0f, enemy ? 19.0f : 14.0f, 0.88f);
		m_ModelLibrary.DrawMesh(m_Renderer,
			enemy ? "void_quadruped" : "humanoid_soldier",
			foot.x,
			foot.y + (enemy ? 4.0f : 2.0f),
			enemy ? 16.0f : 17.0f,
			corpseWorldRotation,
			corpseScreenRotation,
			enemy ? 0.28f : 0.34f);
		if (enemy)
		{
			m_ModelLibrary.DrawMesh(m_Renderer,
				"void_claw_left",
				foot.x,
				foot.y + 4.0f,
				16.0f,
				corpseWorldRotation,
				corpseScreenRotation,
				0.28f,
				0.0f,
				0.22f,
				-0.82f);
			m_ModelLibrary.DrawMesh(m_Renderer,
				"void_claw_right",
				foot.x,
				foot.y + 4.0f,
				16.0f,
				corpseWorldRotation,
				corpseScreenRotation,
				0.28f,
				0.0f,
				-0.22f,
				-0.82f);
		}
		return;
	}
	const float directionLength = Length(facingDirection.x, facingDirection.y);
	float facingAngle = directionLength > 0.001f
		? std::atan2(facingDirection.y, facingDirection.x) + ModelForwardAxisCorrection
		: ModelForwardAxisCorrection;
	const bool hasWeapon = !enemy && (m_Mode != FirstLevel || m_LevelWeaponCollected);
	float aimScreenX = 1.0f;
	float aimScreenY = 0.0f;
	float aimAngle = 0.0f;
	if (!enemy)
	{
		// The player rotates independently from movement and always faces the cursor.
		aimScreenX = static_cast<float>(m_MouseX - m_Renderer->Width() / 2);
		aimScreenY = static_cast<float>(m_Renderer->Height() / 2 - m_MouseY + 30);
		float aimLength = Length(aimScreenX, aimScreenY);
		if (aimLength < 1.0f)
		{
			aimScreenX = 1.0f;
			aimScreenY = 0.0f;
			aimLength = 1.0f;
		}
		aimScreenX /= aimLength;
		aimScreenY /= aimLength;
		const WorldPoint mouseWorldDirection = {
			aimScreenX / TileWidth - aimScreenY / TileHeight,
			-aimScreenX / TileWidth - aimScreenY / TileHeight};
		aimAngle = std::atan2(mouseWorldDirection.y, mouseWorldDirection.x);
		facingAngle = aimAngle + ModelForwardAxisCorrection;
	}
	const float movementPhase =
		std::sin(m_TotalTime * (enemy ? 9.0f : 11.0f) + point.x * 0.37f + point.y * 0.21f);
	const float idlePhase = std::sin(m_TotalTime * 2.2f + point.x * 0.13f) * 0.25f;
	const float animationPhase = moving ? movementPhase : idlePhase;
	const float bob = moving ? std::fabs(animationPhase) * 2.8f : animationPhase * 0.8f;
	const float bodySway = animationPhase * (moving ? 1.6f : 0.35f);
	float facingScreenX = (facingDirection.x - facingDirection.y) * TileWidth * 0.5f;
	float facingScreenY = -(facingDirection.x + facingDirection.y) * TileHeight * 0.5f;
	float facingScreenLength = Length(facingScreenX, facingScreenY);
	if (facingScreenLength < 0.001f)
	{
		facingScreenX = 1.0f;
		facingScreenY = 0.0f;
		facingScreenLength = 1.0f;
	}
	facingScreenX /= facingScreenLength;
	facingScreenY /= facingScreenLength;
	const float attackWeight = enemy ? std::sin(Clamp(attackPhase, 0.0f, 1.0f) * Pi) : 0.0f;
	const float attackLunge = attackWeight * 8.0f;
	const float renderX = foot.x + facingScreenX * attackLunge + bodySway;
	const float renderY = foot.y + bob + facingScreenY * attackLunge;
	const float renderFacingAngle = QuantizeMeshFacing(facingAngle);

	m_Renderer->DrawSoftShadow(
		foot.x + 5.0f, foot.y, enemy ? 46.0f : 34.0f, 14.0f, 0.92f);
	m_ModelLibrary.DrawMesh(m_Renderer,
		enemy ? "void_quadruped" : (hasWeapon ? "humanoid_armed_body" : "humanoid_soldier"),
		renderX,
		renderY,
		enemy ? 17.0f : 18.0f,
		renderFacingAngle);

	if (enemy)
	{
		// These are the actual Blender-authored blade.L/blade.R objects, exported
		// separately so they can rotate around their armature socket at runtime.
		const float clawSwing = attackWeight * 0.78f;
		m_ModelLibrary.DrawMesh(m_Renderer,
			"void_claw_left",
			renderX,
			renderY,
			17.0f,
			renderFacingAngle,
			0.0f,
			1.0f,
			-clawSwing,
			0.22f,
			-0.82f);
		m_ModelLibrary.DrawMesh(m_Renderer,
			"void_claw_right",
			renderX,
			renderY,
			17.0f,
			renderFacingAngle,
			0.0f,
			1.0f,
			clawSwing,
			-0.22f,
			-0.82f);
		return;
	}

	if (!hasWeapon)
		return;

	// The replacement arm mesh contains the complete shoulder-to-hand aiming pose.
	const float aimBreathing = std::sin(m_TotalTime * 2.2f) * 0.8f;
	const float torsoX = foot.x;
	const float torsoY = foot.y + 21.0f + bob + aimBreathing;
	const float recoil = m_AttackFlash > 0.0f ? -2.5f : 0.0f;
	const float rawArmScreenRotation =
		std::atan2(aimScreenY, aimScreenX) - std::atan2(0.5f, 1.0f);
	const float armDirectionStep = Pi / 8.0f;
	const float armScreenRotation =
		std::round(rawArmScreenRotation / armDirectionStep) * armDirectionStep;
	m_ModelLibrary.DrawMesh(m_Renderer,
		"replacement_weapon_arms",
		torsoX + aimScreenX * recoil,
		torsoY + aimScreenY * recoil,
		18.0f,
		0.0f,
		armScreenRotation);
	const float weaponX = torsoX + aimScreenX * (13.0f + recoil);
	const float weaponY = torsoY + aimScreenY * (13.0f + recoil);
	m_ModelLibrary.DrawMesh(
		m_Renderer,
		"pulse_rifle_mesh",
		weaponX,
		weaponY,
		22.0f,
		aimAngle + ModelForwardAxisCorrection);
	if (m_AttackFlash > 0.0f)
	{
		const float muzzleX = torsoX + aimScreenX * 27.0f;
		const float muzzleY = torsoY + aimScreenY * 27.0f;
		const float flashProgress = 1.0f - m_AttackFlash / 0.10f;
		DrawMuzzleSparks(m_Renderer,
			muzzleX,
			muzzleY,
			std::atan2(aimScreenY, aimScreenX),
			m_LastPlayerShotCharged ? MuzzlePlasma : MuzzleBallistic,
			flashProgress);
	}
}

class Game::NpcRenderer
{
public:
	static bool DrawDeathPose(Game& game, WorldPoint position, WorldPoint facing, float health)
	{
		if (health > 0.0f)
			return false;
		const auto foot = game.WorldToScreen(position.x, position.y);
		const float yaw = QuantizeMeshFacing(std::atan2(facing.y, facing.x) + ModelForwardAxisCorrection);
		game.m_Renderer->DrawSoftShadow(foot.x, foot.y, 54.0f, 13.0f, 0.84f);
		float halfWidth = 0.0f, halfHeight = 0.0f;
		if (game.m_ModelLibrary.GetMeshHalfExtents("humanoid_soldier_prone", yaw, halfWidth, halfHeight))
			game.m_ModelLibrary.DrawMesh(game.m_Renderer, "humanoid_soldier_prone", foot.x, foot.y, 17.0f, yaw);
		else
		{
			// Rotate the upright mesh about its X axis so its height lies on the ground.
			game.m_ModelLibrary.DrawMesh(game.m_Renderer, "humanoid_soldier", foot.x, foot.y,
				17.0f, yaw, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, false, nullptr, true);
		}
		return true;
	}
};

void Game::DrawNeutralNpc(const NeutralNpc& npc)
{
	if (NpcRenderer::DrawDeathPose(*this, npc.position, {1.0f, 0.0f}, npc.dead ? 0.0f : npc.health))
		return;
	const auto foot = WorldToScreen(npc.position.x, npc.position.y);
	const float idle = std::sin(m_TotalTime * 2.4f + npc.animationOffset) * 0.35f;
	m_Renderer->DrawSoftShadow(foot.x, foot.y, 34.0f, 13.0f, 0.88f);
	m_ModelLibrary.DrawMesh(m_Renderer, "humanoid_soldier", foot.x, foot.y + idle,
		18.0f, ModelForwardAxisCorrection);
}

void Game::RenderSpace()
{
	m_SceneGraph.Clear();
	m_Renderer->BeginFrame(0.004f, 0.008f, 0.025f, 1.0f);
	int width = m_Renderer->Width();
	int height = m_Renderer->Height();
	m_Renderer->DrawSpaceBackground(m_TotalTime, m_ShipPosition.x, m_ShipPosition.y);
	const WorldPoint boundaryWorld[] = {{SpaceBoundaryCenter.x, SpaceBoundaryCenter.y - SpaceBoundaryHalfHeight},
		{SpaceBoundaryCenter.x + SpaceBoundaryHalfWidth, SpaceBoundaryCenter.y},
		{SpaceBoundaryCenter.x, SpaceBoundaryCenter.y + SpaceBoundaryHalfHeight},
		{SpaceBoundaryCenter.x - SpaceBoundaryHalfWidth, SpaceBoundaryCenter.y}};
	ScreenPoint boundaryScreen[4];
	for (int vertexIndex = 0; vertexIndex < 4; ++vertexIndex)
	{
		boundaryScreen[vertexIndex] = {
			(boundaryWorld[vertexIndex].x - m_ShipPosition.x) * 0.72f,
			(boundaryWorld[vertexIndex].y - m_ShipPosition.y) * 0.72f};
	}
	for (int edgeIndex = 0; edgeIndex < 4; ++edgeIndex)
	{
		const ScreenPoint start = boundaryScreen[edgeIndex];
		const ScreenPoint end = boundaryScreen[(edgeIndex + 1) % 4];
		const float edgeX = end.x - start.x;
		const float edgeY = end.y - start.y;
		DrawRotatedRect(m_Renderer,
			(start.x + end.x) * 0.5f,
			(start.y + end.y) * 0.5f,
			Length(edgeX, edgeY),
			4.0f,
			std::atan2(edgeY, edgeX),
			0.18f,
			0.52f,
			0.68f,
			0.50f);
	}

	for (size_t i = 0; i < m_Asteroids.size(); ++i)
	{
		const Asteroid asteroid = m_Asteroids[i];
		Actor* actor = CreateSceneActor("Asteroid",
			asteroid.position.x,
			asteroid.position.y,
			0.0f,
			2,
			asteroid.position.y,
			[this, asteroid](const ActorTransform& transform)
			{
				Asteroid placedAsteroid = asteroid;
				placedAsteroid.position = {transform.x, transform.y};
				placedAsteroid.rotation = transform.rotation;
				DrawAsteroid(placedAsteroid);
			});
		actor->LocalTransform().rotation = asteroid.rotation;
	}

	for (int fixedShipIndex = 0; fixedShipIndex < 6; ++fixedShipIndex)
	{
		const WorldPoint fixedPosition = FixedShipPosition(fixedShipIndex);
		const float fixedX = (fixedPosition.x - m_ShipPosition.x) * 0.72f;
		const float fixedY = (fixedPosition.y - m_ShipPosition.y) * 0.72f;
		const bool destination = !PurificationComplete() && fixedShipIndex == m_TravelDestinationShip;
		if (destination)
		{
			const float beaconPulse = 0.55f + std::sin(m_TotalTime * 5.0f) * 0.25f;
			m_Renderer->DrawDiamond(
				fixedX, fixedY, 125.0f, 58.0f, 0.08f, 0.34f, 0.46f, beaconPulse);
		}
		const CampaignPlanetVisual& planet = CampaignPlanets[fixedShipIndex];
		const float visualScale = planet.scale * CampaignPlanetSizeMultiplier;
		float halfWidth = 0.0f, halfHeight = 0.0f;
		const bool hasMesh = m_ModelLibrary.GetMeshHalfExtents(planet.mesh, 0.0f, halfWidth, halfHeight);
		if (hasMesh)
		{
			const float turns = m_TotalTime / (14.0f + fixedShipIndex * 2.0f);
			const float rotation = (turns - std::floor(turns)) * (2.0f * Pi);
			m_ModelLibrary.DrawMesh(m_Renderer, planet.mesh, fixedX, fixedY,
				visualScale, rotation, 0.0f, CampaignPlanetHeightScale);
		}
		else
			m_Renderer->DrawEllipse(fixedX, fixedY, visualScale * 2.82842712f,
				visualScale * 2.82842712f, 0.24f, 0.46f, 0.58f, 1.0f);
		m_Renderer->DrawString(
			fixedX - 54.0f, fixedY + visualScale * 1.41421356f + 16.0f,
			FixedShipName(fixedShipIndex), 0.48f, 0.90f, 0.94f, 1.0f);
	}
	float impactShake = m_ShipImpactFlash > 0.0f ? std::sin(m_TotalTime * 95.0f) * 6.0f : 0.0f;
	float shipX = impactShake;
	float shipY = -35.0f + impactShake * 0.35f;
	float shipSpeed = Length(m_ShipVelocity.x, m_ShipVelocity.y);
	Actor* playerShip = CreateSceneActor("PlayerShip",
		shipX,
		shipY,
		0.0f,
		4,
		shipY,
		[this](const ActorTransform& transform)
		{
			m_ModelLibrary.DrawMesh(m_Renderer,
				PersonalShipMesh,
				transform.x,
				transform.y,
				30.0f * transform.scaleX,
				PlayerShipUpMeshYaw,
				transform.rotation - ShipUpHeading,
				1.0f,
				0.0f,
				0.0f,
				0.0f,
				true, nullptr, true);
		});
	playerShip->LocalTransform().rotation = m_ShipAngle;
	const WorldPoint destinationPosition = FixedShipPosition(m_TravelDestinationShip);
	float destinationDirectionX = destinationPosition.x - m_ShipPosition.x;
	float destinationDirectionY = destinationPosition.y - m_ShipPosition.y;
	const float destinationDirectionLength = Length(destinationDirectionX, destinationDirectionY);
	if (!PurificationComplete() && destinationDirectionLength > 0.001f)
	{
		destinationDirectionX /= destinationDirectionLength;
		destinationDirectionY /= destinationDirectionLength;
		const float arrowRadius = 112.0f;
		const float arrowX = shipX + destinationDirectionX * arrowRadius;
		const float arrowY = shipY + destinationDirectionY * arrowRadius;
		const float perpendicularX = -destinationDirectionY;
		const float perpendicularY = destinationDirectionX;
		const ScreenPoint tip = {arrowX + destinationDirectionX * 14.0f,
			arrowY + destinationDirectionY * 14.0f};
		const ScreenPoint left = {arrowX - destinationDirectionX * 10.0f + perpendicularX * 8.0f,
			arrowY - destinationDirectionY * 10.0f + perpendicularY * 8.0f};
		const ScreenPoint right = {arrowX - destinationDirectionX * 10.0f - perpendicularX * 8.0f,
			arrowY - destinationDirectionY * 10.0f - perpendicularY * 8.0f};
		m_Renderer->DrawQuad(tip, left, right, right, 1.0f, 0.08f, 0.05f, 0.96f);
	}
	if (shipSpeed > 35.0f)
	{
		const float headingX = std::cos(m_ShipAngle);
		const float headingY = std::sin(m_ShipAngle);
		const float tailX = shipX - headingX * 54.0f;
		const float tailY = shipY - headingY * 54.0f;
		float dx = shipSpeed > 1.0f ? -m_ShipVelocity.x / shipSpeed : -headingX;
		float dy = shipSpeed > 1.0f ? -m_ShipVelocity.y / shipSpeed : -headingY;
		// Preserve the sideways trail during a turn while keeping it behind the hull.
		const float side = Clamp(dx * -headingY + dy * headingX, -0.94f, 0.94f);
		if (dx * headingX + dy * headingY > -0.34f)
		{
			const float back = std::sqrt(1.0f - side * side);
			dx = -headingX * back - headingY * side;
			dy = -headingY * back + headingX * side;
		}
		const float length = 34.0f + Clamp(shipSpeed / 180.0f, 0.0f, 1.0f) * 28.0f +
			std::sin(m_TotalTime * 38.0f) * 4.0f;
		CreateSceneActor("EngineExhaust", tailX, tailY, 0.0f, 3, shipY - 0.1f,
			[this, dx, dy, length](const ActorTransform& transform)
			{
				const float x = transform.x;
				const float y = transform.y;
				m_Renderer->DrawEllipse(x + dx * 9.0f, y + dy * 9.0f,
					28.0f, 28.0f, 0.18f, 0.60f, 1.0f, 0.25f);
				auto plume = [&](float width, float reach, float red, float green, float blue, float alpha)
				{
					// Rounded cap at the nozzle, then a curved taper toward the tip.
					const float offsets[] = {-0.14f, -0.10f, -0.04f, 0.04f, 0.18f, 0.38f, 0.62f, 0.82f, 1.0f};
					const float widths[] = {0.0f, 0.55f, 0.87f, 1.0f, 0.94f, 0.72f, 0.43f, 0.19f, 0.0f};
					auto edge = [&](int index, float side) -> ScreenPoint
					{
						const float along = offsets[index] * reach;
						const float across = widths[index] * width * side;
						return {x + dx * along - dy * across, y + dy * along + dx * across};
					};
					for (int i = 0; i < 8; ++i)
						m_Renderer->DrawQuad(edge(i, -1.0f), edge(i + 1, -1.0f),
							edge(i + 1, 1.0f), edge(i, 1.0f), red, green, blue, alpha);
				};
				plume(13.0f, length, 0.12f, 0.47f, 1.0f, 0.35f);
				plume(8.0f, length * 0.86f, 0.30f, 0.82f, 1.0f, 0.92f);
				plume(4.0f, length * 0.58f, 0.90f, 0.98f, 1.0f, 1.0f);
			});
	}
	m_SceneGraph.Render();
	m_Renderer->SetSceneMetrics(m_SceneGraph.VisibleActorCount(),
		m_SceneGraph.CulledActorCount(),
		m_SceneGraph.ActorPoolSize(),
		m_SceneGraph.TransformTimeMs(),
		m_SceneGraph.SortTimeMs(),
		m_SceneGraph.ActorRenderTimeMs());

	if (m_Mode == Transition)
	{
		float alpha = Clamp(m_TransitionTimer / 1.4f, 0.0f, 1.0f);
		m_Renderer->DrawRect(0.0f,
			0.0f,
			static_cast<float>(width),
			static_cast<float>(height),
			0.0f,
			0.0f,
			0.0f,
			alpha);
	}
	if (m_ShipImpactFlash > 0.0f)
	{
		float flashAlpha = Clamp(m_ShipImpactFlash / 0.45f, 0.0f, 1.0f) * 0.34f;
		m_Renderer->DrawRect(0.0f,
			0.0f,
			static_cast<float>(width),
			static_cast<float>(height),
			0.78f,
			0.08f,
			0.035f,
			flashAlpha);
	}
}

void Game::DrawLevelSurvivor(const LevelSurvivor& survivor, size_t survivorIndex)
{
	const ScreenPoint screen = WorldToScreen(survivor.position.x, survivor.position.y);
	if (NpcRenderer::DrawDeathPose(*this, survivor.position, survivor.aimDirection, survivor.health))
		return;

	const float trembleStrength = survivor.pattern == SurvivorTrembling || survivor.confused
		? 1.4f + survivor.fear * 1.8f
		: 0.25f;
	const float tremble = PurificationComplete() ? 0.0f :
		std::sin(m_TotalTime * (18.0f + survivor.fear * 12.0f) + survivorIndex) * trembleStrength;
	const float breathing = std::sin(m_TotalTime * 2.1f + survivorIndex) * 0.45f;
	const float survivorDirectionLength =
		Length(survivor.aimDirection.x, survivor.aimDirection.y);
	const float survivorFacingAngle = survivorDirectionLength > 0.001f
		? std::atan2(survivor.aimDirection.y, survivor.aimDirection.x) +
			ModelForwardAxisCorrection
		: ModelForwardAxisCorrection;
	m_Renderer->DrawSoftShadow(screen.x, screen.y, 34.0f, 12.0f, 0.82f);
	m_ModelLibrary.DrawMesh(m_Renderer,
		"humanoid_soldier",
		screen.x + tremble,
		screen.y + breathing,
		18.0f,
		QuantizeMeshFacing(survivorFacingAngle));

	if (survivor.armed)
	{
		float aimScreenX = (survivor.aimDirection.x - survivor.aimDirection.y) * TileWidth * 0.5f;
		float aimScreenY =
			-(survivor.aimDirection.x + survivor.aimDirection.y) * TileHeight * 0.5f;
		const float aimScreenLength = Length(aimScreenX, aimScreenY);
		if (aimScreenLength > 0.001f)
		{
			aimScreenX /= aimScreenLength;
			aimScreenY /= aimScreenLength;
		}
		const float weaponAngle = survivorDirectionLength > 0.001f
			? std::atan2(survivor.aimDirection.y, survivor.aimDirection.x)
			: 0.0f;
		m_ModelLibrary.DrawMesh(m_Renderer,
			"pulse_rifle_mesh",
			screen.x + tremble + aimScreenX * 13.0f,
			screen.y + 21.0f + breathing + aimScreenY * 13.0f,
			22.0f,
			weaponAngle + ModelForwardAxisCorrection);

		const float fireCooldownStart = 1.15f + survivor.fear * 0.7f;
		const float muzzleFlashDuration = 0.10f;
		if (survivor.fireCooldown > fireCooldownStart - muzzleFlashDuration)
		{
			const float muzzleX = screen.x + tremble + aimScreenX * 29.0f;
			const float muzzleY = screen.y + 21.0f + breathing + aimScreenY * 29.0f;
			const float flashProgress =
				(fireCooldownStart - survivor.fireCooldown) / muzzleFlashDuration;
			DrawMuzzleSparks(m_Renderer,
				muzzleX,
				muzzleY,
				std::atan2(aimScreenY, aimScreenX),
				MuzzleArmorPiercing,
				flashProgress);
		}
	}

	std::wstring label = SurvivorRoleName(survivor.pattern, PurificationComplete());
	if (survivor.confused && !PurificationComplete())
		label += L" [피아식별 불가]";
	if (survivor.squadId >= 0)
	{
		std::wostringstream squadLabel;
		squadLabel << L" [분대 " << survivor.squadId + 1 << L"]";
		label += squadLabel.str();
	}
	m_Renderer->DrawString(screen.x - 34.0f,
		screen.y + 61.0f,
		label,
		survivor.confused ? 1.0f : 0.62f,
		survivor.confused ? 0.32f : 0.82f,
		survivor.confused ? 0.24f : 0.76f,
		0.92f);
}

void Game::CreateInteriorPropActors(const std::vector<InteriorPropPlacement>& props)
{
	const float horizontalLimit = m_Renderer->Width() * 0.5f + TileWidth;
	const float verticalLimit = m_Renderer->Height() * 0.5f + TileWidth;
	const float rowRadius = horizontalLimit / TileWidth + verticalLimit / TileHeight + 30.0f;
	const auto first = std::lower_bound(props.begin(), props.end(), m_Player.y - rowRadius,
		[](const InteriorPropPlacement& prop, float row) { return prop.position.y < row; });
	const auto last = std::upper_bound(first, props.end(), m_Player.y + rowRadius,
		[](float row, const InteriorPropPlacement& prop) { return row < prop.position.y; });
	for (auto it = first; it != last; ++it)
		if (BuildingRenderer::IsBuilding(it->meshName))
			BuildingRenderer::Draw(*this, *it);
	for (auto it = first; it != last; ++it)
	{
		const InteriorPropPlacement& prop = *it;
		if (BuildingRenderer::IsBuilding(prop.meshName))
		{
			continue;
		}
		const Obstacle footprint = BuildMeshCollision(prop.position.x, prop.position.y,
			prop.meshName, prop.scale, prop.rotation, prop.halfWidth, prop.halfHeight);
		if (m_Mode == FirstLevel)
		{
			const ScreenPoint screen = WorldToScreen(prop.position.x, prop.position.y);
			const float span = footprint.halfWidth + footprint.halfHeight;
			const float meshHeight = prop.scale * m_ModelLibrary.GetGroundedMeshHeight(prop.meshName, 0.0f);
			if (std::fabs(screen.x) > horizontalLimit + span * TileWidth * 0.5f ||
				screen.y - span * TileHeight * 0.5f > verticalLimit ||
				screen.y + span * TileHeight * 0.5f + meshHeight < -verticalLimit)
				continue;
		}
		Actor* actor = CreateSceneActor("InteriorProp",
			prop.position.x,
			prop.position.y,
			0.0f,
			1,
			WorldVisibility::SortOrder(*this, prop.position, prop.position.x + prop.position.y, true),
			[this, prop, footprint](const ActorTransform& transform)
			{
				const ScreenPoint screen =
					WorldToScreen(transform.x, transform.y, transform.height);
				const float shadowWidth =
					(footprint.halfWidth + footprint.halfHeight) * TileWidth * 0.86f;
				const float shadowHeight = std::max(8.0f,
					(footprint.halfWidth + footprint.halfHeight) * TileHeight * 0.32f);
				m_Renderer->DrawSoftShadow(
					screen.x, screen.y - 2.0f, shadowWidth, shadowHeight, 0.80f);
				m_ModelLibrary.DrawMesh(m_Renderer,
					prop.meshName,
					screen.x,
					screen.y,
					prop.scale,
					prop.rotation);
			});
		if (m_Mode == FirstLevel)
			actor->SetVisible(true);
		m_VisibleScenery.push_back({prop.position, prop.meshName, prop.scale, prop.rotation,
			footprint.halfWidth, footprint.halfHeight});
	}
}

void Game::CreatePersonalShipInteriorActors(const WorldPoint& dockPosition)
{
	CreateSceneActor("LandedPlayerShip",
		dockPosition.x,
		dockPosition.y,
		0.0f,
		1,
		dockPosition.x + dockPosition.y,
		[this](const ActorTransform& transform)
		{
			const ScreenPoint pad = WorldToScreen(transform.x, transform.y);
			const ScreenPoint boardingPoint = WorldToScreen(transform.x, transform.y + 3.0f);
			m_Renderer->DrawSoftShadow(pad.x, pad.y, 100.0f, 38.0f, 0.85f);
			m_ModelLibrary.DrawMesh(m_Renderer, PersonalShipMesh,
				pad.x, pad.y, 26.0f, PlayerShipUpMeshYaw,
				0.0f, 1.0f, 0.0f, 0.0f, 0.0f, false, nullptr, true);
			m_Renderer->DrawString(boardingPoint.x - 66.0f, boardingPoint.y + 18.0f,
				L"개인 우주선 탑승 지점", 0.30f, 0.86f, 0.96f, 0.95f);
		});
}

void Game::DrawAsteroid(const Asteroid& asteroid)
{
	float x = (asteroid.position.x - m_ShipPosition.x) * 0.72f;
	float y = (asteroid.position.y - m_ShipPosition.y) * 0.72f;
	m_ModelLibrary.DrawMesh(
		m_Renderer, AsteroidMesh(asteroid.radius), x, y, asteroid.radius * AsteroidMeshScale, asteroid.rotation);
}

void Game::RenderFirstLevel()
{
	m_VisibleScenery.clear();
	m_SceneGraph.Clear();
	m_Renderer->BeginFrame(0.008f, 0.014f, 0.025f, 1.0f);
	int screenWidth = m_Renderer->Width();
	int screenHeight = m_Renderer->Height();

	const float visibleRowRadius = (screenWidth * 0.5f + 160.0f) / TileWidth +
		(screenHeight * 0.5f + 190.0f) / TileHeight;
	const float firstVisibleRow = m_Player.y - visibleRowRadius;
	const float lastVisibleRow = m_Player.y + visibleRowRadius;
	const int half = m_FirstLevelSize / 2;
	for (int y = std::max(-half, static_cast<int>(std::floor(firstVisibleRow)));
		y <= std::min(half - 1, static_cast<int>(std::ceil(lastVisibleRow))); ++y)
	{
		for (int x = std::max(-half, static_cast<int>(std::floor(m_Player.x - visibleRowRadius)));
			x <= std::min(half - 1, static_cast<int>(std::ceil(m_Player.x + visibleRowRadius))); ++x)
		{
			const ScreenPoint screen = WorldToScreen(static_cast<float>(x), static_cast<float>(y));
			if (std::fabs(screen.x) > screenWidth * 0.5f + TileWidth ||
				std::fabs(screen.y) > screenHeight * 0.5f + TileHeight)
				continue;
			const int type = m_FirstLevelTiles[(y + half) * m_FirstLevelSize + x + half];
			const float shade = ((x * x + y * y) % 5) * 0.006f;
			if (m_CurrentShip == 2 || m_CurrentShip >= 3)
			{
				const float red = m_CurrentShip == 5 ? 0.30f : m_CurrentShip == 4 ? 0.28f :
					m_CurrentShip == 2 ? 0.07f : 0.15f;
				const float green = m_CurrentShip == 5 ? 0.14f : m_CurrentShip == 4 ? 0.29f :
					m_CurrentShip == 2 ? 0.15f : 0.06f;
				const float blue = m_CurrentShip == 5 ? 0.06f : m_CurrentShip == 4 ? 0.31f :
					m_CurrentShip == 2 ? 0.09f : 0.22f;
				const float road = type == 3 ? 0.045f : 0.0f;
				m_Renderer->DrawDiamond(screen.x, screen.y, TileWidth, TileHeight,
					red + shade + road, green + shade + road, blue + shade + road, 1.0f);
				continue;
			}
			// Keep the road's warm tint at the same luminance as the city floor.
			m_Renderer->DrawDiamond(screen.x, screen.y, TileWidth, TileHeight,
				(type == 3 ? 0.217f : type == 2 ? 0.18f : 0.09f) + shade,
				(type == 3 ? 0.175f : type == 2 ? 0.17f : 0.23f) + shade,
				type == 3 ? 0.045f : type == 2 ? 0.20f : 0.13f, 1.0f);
		}
	}
	DrawPurificationWave();
	CreateInteriorPropActors(m_LevelInteriorProps);
	DrawVoidPortals();
	CreatePersonalShipInteriorActors(m_CurrentShip == 5 ? HeliosDockPosition() : FirstLevelPersonalShipDockPosition);
	DrawGroundCharacters();
	if (m_CurrentShip == 2 || m_CurrentShip >= 4)
		DrawCampaignGroundObjects();
	if (m_CurrentShip == 3)
		CreateSceneActor("AsterionWitness", AsterionWitnessPosition.x, AsterionWitnessPosition.y,
			0.0f, 1, AsterionWitnessPosition.x + AsterionWitnessPosition.y, [this](const ActorTransform&) {
				const auto point = WorldToScreen(AsterionWitnessPosition.x, AsterionWitnessPosition.y);
				if (PurificationComplete())
				{
					m_ModelLibrary.DrawMesh(m_Renderer, "VOID_Quillcaster",
						point.x, point.y, 19.0f, 0.0f, 0.0f, 0.25f);
					return;
				}
				m_ModelLibrary.DrawMesh(m_Renderer, "VOID_Quillcaster", point.x, point.y, 19.0f);
				m_Renderer->DrawString(point.x - 60.0f, point.y + 58.0f,
					L"공허종 증언자", 0.90f, 0.69f, 1.0f, 1.0f);
			});
	for (const auto& document : m_StoryDocuments)
		CreateSceneActor("ErebusRecord", document.position.x, document.position.y, 0.0f, 1,
			document.position.x + document.position.y, [this, document](const ActorTransform& transform) {
				const auto p = WorldToScreen(transform.x, transform.y);
				m_ModelLibrary.DrawMesh(m_Renderer, document.read ? "replacement_document_read" :
					"replacement_document_unread", p.x, p.y, 25.0f);
			});


	for (size_t index = 0; index < m_Projectiles.size(); ++index)
	{
		const Projectile projectile = m_Projectiles[index];
		CreateSceneActor("Projectile",
			projectile.position.x,
			projectile.position.y,
			28.0f,
			1,
			projectile.position.x + projectile.position.y,
			[this, projectile](const ActorTransform& transform)
			{
				ScreenPoint bullet = WorldToScreen(transform.x, transform.y, transform.height);
				DrawProjectileVisual(m_ModelLibrary, m_Renderer, projectile, bullet.x, bullet.y);
			});
	}

	for (size_t index = 0; index < m_ExperienceOrbs.size(); ++index)
	{
		const ExperienceOrb orb = m_ExperienceOrbs[index];
		const float animationOffset = static_cast<float>(index);
		CreateSceneActor("ExperienceOrb",
			orb.position.x,
			orb.position.y,
			28.0f,
			4,
			orb.position.x + orb.position.y,
			[this, animationOffset](const ActorTransform& transform)
			{
				float bob = std::sin(m_TotalTime * 7.0f + animationOffset) * 8.0f;
				ScreenPoint screen =
					WorldToScreen(transform.x, transform.y, transform.height + bob);
				m_ModelLibrary.Draw(m_Renderer, "xp_orb", screen.x, screen.y, 1.0f);
				m_Renderer->DrawString(
					screen.x - 19.0f, screen.y + 18.0f, L"+25 XP", 0.32f, 1.0f, 0.72f, 0.94f);
			});
	}

	m_SceneGraph.Render();
	WorldVisibility::DrawOverlays(*this);
	m_Renderer->SetSceneMetrics(m_SceneGraph.VisibleActorCount(),
		m_SceneGraph.CulledActorCount(),
		m_SceneGraph.ActorPoolSize(),
		m_SceneGraph.TransformTimeMs(),
		m_SceneGraph.SortTimeMs(),
		m_SceneGraph.ActorRenderTimeMs());
}

void Game::RenderDestination()
{
	m_SceneGraph.Clear();
	m_Renderer->BeginFrame(0.006f, 0.012f, 0.025f, 1.0f);
	int width = m_Renderer->Width();
	int height = m_Renderer->Height();
	m_Renderer->DrawDiamond(0.0f, -20.0f, width * 0.86f, height * 0.45f, 0.07f, 0.10f, 0.14f, 1.0f);
	Actor* ship = CreateSceneActor("LandedPlayerShip",
		0.0f,
		-20.0f,
		0.0f,
		1,
		0.0f,
		[this](const ActorTransform& transform)
		{
			m_ModelLibrary.DrawMesh(m_Renderer,
				PersonalShipMesh,
				transform.x,
				transform.y,
				30.0f * transform.scaleX,
				PlayerShipUpMeshYaw,
				transform.rotation - ShipUpHeading,
				1.0f,
				0.0f,
				0.0f,
				0.0f,
				true, nullptr, true);
		});
	ship->LocalTransform().rotation = ShipUpHeading;
	m_SceneGraph.Render();
	m_Renderer->SetSceneMetrics(m_SceneGraph.VisibleActorCount(),
		m_SceneGraph.CulledActorCount(),
		m_SceneGraph.ActorPoolSize(),
		m_SceneGraph.TransformTimeMs(),
		m_SceneGraph.SortTimeMs(),
		m_SceneGraph.ActorRenderTimeMs());
}

void Game::RenderInterface()
{
	const float width = static_cast<float>(m_Renderer->Width());
	const float height = static_cast<float>(m_Renderer->Height());
	const float screenLeft = -width * 0.5f;
	const float screenRight = width * 0.5f;
	const float screenBottom = -height * 0.5f;
	const float screenTop = height * 0.5f;
	const bool groundHud = m_Mode == OnFoot || m_Mode == FirstLevel;
	constexpr float panelGap = 12.0f;
	const std::vector<std::wstring> objectives = ObjectiveLines();
	const float missionWidth = std::min(560.0f, width - 28.0f);
	std::vector<std::pair<std::wstring, bool>> missionLines;
	for (const auto& objective : objectives)
	{
		const bool optional = objective.find(L"선택") != std::wstring::npos;
		for (auto& line : WrapTextToWidth(objective, missionWidth - 28.0f))
			missionLines.emplace_back(std::move(line), optional);
	}
	const float missionHeight = 42.0f + static_cast<float>(missionLines.size()) * 25.0f;
	const float missionCenterX = -width * 0.5f + missionWidth * 0.5f + 14.0f;
	const float missionCenterY = height * 0.5f - missionHeight * 0.5f - 14.0f;
	const float missionBottom = screenTop - 14.0f - missionHeight;
	float centerHeaderBottom = screenTop;
	m_Renderer->DrawRect(missionCenterX,
		missionCenterY,
		missionWidth,
		missionHeight,
		0.015f,
		0.025f,
		0.045f,
		0.92f);
	m_Renderer->DrawString(-width * 0.5f + 28.0f,
		height * 0.5f - 39.0f,
		L"임무",
		0.32f,
		0.82f,
		0.94f,
		1.0f);
	for (size_t lineIndex = 0; lineIndex < missionLines.size(); ++lineIndex)
	{
		const auto& line = missionLines[lineIndex];
		const bool optional = line.second;
		m_Renderer->DrawString(-width * 0.5f + 28.0f,
			height * 0.5f - 68.0f - static_cast<float>(lineIndex) * 25.0f,
			line.first,
			optional ? 0.66f : 0.76f,
			optional ? 0.72f : 0.88f,
			optional ? 0.76f : 0.94f,
			1.0f);
	}
	if (m_Mode == OnFoot || m_Mode == FirstLevel)
	{
		RenderGameplayMinimap();
		RenderGroundDirectionArrows();
	}
	else if (m_Mode == ShipControl || m_Mode == Transition)
		RenderSpaceMinimap();

	if (groundHud)
	{
		const float barWidth = 204.0f;
		const bool respawnNotice = m_Mode == FirstLevel && m_CurrentShip == 2 &&
			m_CampaignGround[2].respawnNoticeUntil > m_TotalTime && m_PlayerHealth > 0.0f;
		const float missionRight = screenLeft + 14.0f + missionWidth;
		const float minimapLeft = screenRight - 274.0f;
		centerHeaderBottom = missionBottom;
		if (respawnNotice)
		{
			const std::wstring notice = L"우주선에서 부활했습니다";
			const float textWidth = EstimatedTextWidth(notice);
			const bool fitsBesideMission = minimapLeft - missionRight >= textWidth + 24.0f + panelGap * 2.0f;
			const float noticeX = fitsBesideMission ? (missionRight + minimapLeft) * 0.5f : 0.0f;
			const float noticeY = fitsBesideMission ? screenTop - 29.0f : centerHeaderBottom - panelGap - 15.0f;
			m_Renderer->DrawRect(noticeX, noticeY, textWidth + 24.0f, 30.0f, 0.04f, 0.10f, 0.18f, 0.95f);
			m_Renderer->DrawString(noticeX - textWidth * 0.5f, noticeY - 5.0f, notice, 0.66f, 0.88f, 1.0f, 1.0f);
			if (!fitsBesideMission)
				centerHeaderBottom = noticeY - 15.0f;
		}
		if (!PurificationComplete())
		{
			const float panelY = centerHeaderBottom - panelGap - 24.0f;
			centerHeaderBottom = panelY - 24.0f;
			const bool showRecovery = NpcsHostileToPlayer();
			const int count = showRecovery ? m_CampaignRecoveryKills : m_CampaignInfamyKills;
			const int limit = showRecovery ? CampaignRecoveryTarget : CampaignHostilityThreshold;
			const int percent = std::min(count, limit) * 100 / limit;
			const float fill = barWidth * percent / 100.0f;
			m_Renderer->DrawRect(0.0f, panelY, 228.0f, 48.0f, 0.04f, 0.02f, 0.035f, 0.94f);
			m_Renderer->DrawString(-102.0f, panelY + 4.0f,
				showRecovery ? L"공허종 처치 " + std::to_wstring(count) + L"/" + std::to_wstring(limit) :
					L"우호 NPC 사살 " + std::to_wstring(count) + L"명" +
						L" (" + std::to_wstring(percent) + L"%)",
				1.0f, 0.82f, 0.82f, 1.0f);
			m_Renderer->DrawRect(0.0f, panelY - 13.0f, barWidth, 6.0f, 0.19f, 0.06f, 0.08f, 1.0f);
			if (fill > 0.0f)
				m_Renderer->DrawRect((fill - barWidth) * 0.5f, panelY - 13.0f, fill, 6.0f,
					showRecovery ? 0.28f : 0.90f, showRecovery ? 0.70f : 0.12f,
					showRecovery ? 0.92f : 0.18f, 1.0f);
		}
		if (m_Mode == FirstLevel && m_CurrentShip == 2)
		{
			const auto queen = std::find_if(m_Enemies.begin(), m_Enemies.end(),
				[](const Enemy& enemy) { return enemy.kind == VoidKind::Queen && enemy.active && enemy.health > 0; });
			if (queen != m_Enemies.end())
			{
				const float bossWidth = std::min(500.0f, width * 0.72f);
				const float bossY = centerHeaderBottom - panelGap - 27.0f;
				centerHeaderBottom = bossY - 27.0f;
				const float health = bossWidth * Clamp(
					static_cast<float>(queen->health) / queen->QueenMaxHealth(), 0.0f, 1.0f);
				const std::wstring name = L"공허종 여왕";
				m_Renderer->DrawRect(0.0f, bossY, bossWidth + 16.0f, 54.0f, 0.16f, 0.02f, 0.04f, 0.92f);
				m_Renderer->DrawString(-EstimatedTextWidth(name) * 0.5f, bossY + 5.0f, name, 1.0f, 0.27f, 0.33f, 1.0f);
				m_Renderer->DrawRect(0.0f, bossY - 14.0f, bossWidth, 12.0f, 0.30f, 0.06f, 0.09f, 1.0f);
				m_Renderer->DrawRect((health - bossWidth) * 0.5f, bossY - 14.0f, health, 12.0f, 0.95f, 0.12f, 0.20f, 1.0f);
			}
		}
	}

	constexpr float equipmentWidth = 284.0f;
	constexpr float progressionWidth = 326.0f;
	constexpr float equipmentInset = 8.0f;
	constexpr float progressionInset = 11.0f;
	constexpr float progressionHeight = 82.0f;
	constexpr float progressionTopOffset = progressionInset + progressionHeight;
	const float equipmentRight = screenLeft + equipmentInset + equipmentWidth;
	const float progressionLeft = screenRight - progressionInset - progressionWidth;
	const bool flightHud = m_Mode == ShipControl || m_Mode == Transition;
	const bool chargedRound = groundHud && m_LevelWeaponCollected && (m_ShotsFired + 1) % 4 == 0;
	const float shipStatusY = screenBottom + (chargedRound ? 116.0f : 91.0f);
	const float equipmentTop = screenBottom + (chargedRound ? 99.0f : 70.5f);
	const float lowerLeftTop = m_Mode == OnFoot ? shipStatusY + 12.0f :
		groundHud ? equipmentTop : screenBottom + 80.0f;
	if (groundHud)
	{
		if (m_Mode == OnFoot)
		{
			const bool emergencyPower = m_CurrentShip == 0;
			m_Renderer->DrawRect(-width * 0.5f + 108.0f,
				shipStatusY,
				200.0f,
				24.0f,
				0.025f,
				0.04f,
				0.06f,
				0.90f);
			m_Renderer->DrawDiamond(-width * 0.5f + 24.0f,
				shipStatusY,
				10.0f,
				10.0f,
				emergencyPower ? 0.92f : 0.62f,
				emergencyPower ? 0.20f : 0.30f,
				emergencyPower ? 0.16f : 0.84f,
				0.96f);
			m_Renderer->DrawString(-width * 0.5f + 36.0f,
				shipStatusY - 5.0f,
				emergencyPower ? L"함선 상태: 비상 전력" : L"함선 상태: 생체 신호 감지",
				emergencyPower ? 0.94f : 0.72f,
				emergencyPower ? 0.42f : 0.58f,
				emergencyPower ? 0.30f : 0.90f,
				1.0f);
		}
		std::wostringstream health;
		health << L"전투복 " << static_cast<int>(m_PlayerHealth) << L" / "
			   << static_cast<int>(m_PlayerMaxHealth);
		float healthRatio = Clamp(m_PlayerHealth / m_PlayerMaxHealth, 0.0f, 1.0f);
		m_Renderer->DrawRect(-width * 0.5f + 93.0f,
			-height * 0.5f + 27.0f,
			170.0f,
			35.0f,
			0.025f,
			0.04f,
			0.06f,
			0.9f);
		m_Renderer->DrawRect(-width * 0.5f + 18.0f + healthRatio * 72.0f,
			-height * 0.5f + 18.0f,
			healthRatio * 144.0f,
			6.0f,
			0.15f,
			0.68f,
			0.76f,
			1.0f);
		m_Renderer->DrawString(
			-width * 0.5f + 24.0f, -height * 0.5f + 25.0f, health.str(), 0.72f, 0.86f, 0.88f, 1.0f);
		{
			std::wostringstream weapon;
			weapon << (m_Mode == FirstLevel ? L"펄스 소총 " : L"펄스 카빈 ")
				   << m_AmmoInMagazine << L" / " << MagazineCapacity();
			m_Renderer->DrawRect(equipmentRight - equipmentWidth * 0.5f,
				-height * 0.5f + 58.0f,
				equipmentWidth,
				25.0f,
				0.025f,
				0.04f,
				0.06f,
				0.90f);
			m_Renderer->DrawString(-width * 0.5f + 20.0f,
				-height * 0.5f + 54.0f,
				m_ReloadTimer > 0.0f
					? L"탄창 교체 중..."
					: weapon.str(),
				0.34f,
				0.86f,
				0.92f,
				1.0f);
		}

		{
			std::wostringstream level;
			level << L"레벨 " << m_PlayerLevel << L"    경험치 " << m_Experience << L" / "
				  << m_ExperienceToNextLevel;
			std::wostringstream stats;
			stats << L"화력 " << m_Firepower << L"  기동 " << m_Agility << L"  생존 " << m_Vitality
				  << L"  포인트 " << m_StatPoints;
			float experienceRatio = Clamp(
				static_cast<float>(m_Experience) / static_cast<float>(m_ExperienceToNextLevel),
				0.0f,
				1.0f);
			m_Renderer->DrawRect(progressionLeft + progressionWidth * 0.5f,
				screenBottom + progressionInset + progressionHeight * 0.5f,
				progressionWidth,
				progressionHeight,
				0.025f,
				0.04f,
				0.06f,
				0.90f);
			m_Renderer->DrawString(width * 0.5f - 325.0f,
				-height * 0.5f + 70.0f,
				level.str(),
				0.38f,
				0.90f,
				0.76f,
				1.0f);
			m_Renderer->DrawString(width * 0.5f - 325.0f,
				-height * 0.5f + 42.0f,
				stats.str(),
				0.68f,
				0.78f,
				0.86f,
				1.0f);
			m_Renderer->DrawRect(width * 0.5f - 174.0f,
				-height * 0.5f + 20.0f,
				302.0f,
				8.0f,
				0.035f,
				0.08f,
				0.09f,
				1.0f);
			m_Renderer->DrawRect(width * 0.5f - 325.0f + experienceRatio * 151.0f,
				-height * 0.5f + 20.0f,
				experienceRatio * 302.0f,
				6.0f,
				0.18f,
				0.88f,
				0.62f,
				1.0f);
			if (chargedRound)
				m_Renderer->DrawString(screenLeft + 20.0f,
					screenBottom + 82.0f,
					L"다음 탄환: 강화 펄스탄 (+1 피해)",
					1.0f,
					0.55f,
					0.20f,
					1.0f);
		}
	}
	else if (flightHud)
	{
		std::wostringstream ship;
		ship << (m_CurrentShip == 0 ? L"노크티스 선체 " : L"에레보스 선체 ")
			 << static_cast<int>(m_ShipHealth) << L"%";
		m_Renderer->DrawRect(-width * 0.5f + 105.0f,
			-height * 0.5f + 27.0f,
			194.0f,
			35.0f,
			0.025f,
			0.04f,
			0.06f,
			0.90f);
		m_Renderer->DrawRect(-width * 0.5f + 18.0f + m_ShipHealth * 0.82f,
			-height * 0.5f + 18.0f,
			m_ShipHealth * 1.64f,
			6.0f,
			m_ShipHealth < 40.0f ? 0.86f : 0.16f,
			m_ShipHealth < 40.0f ? 0.12f : 0.68f,
			0.72f,
			1.0f);
		m_Renderer->DrawString(
			-width * 0.5f + 22.0f, -height * 0.5f + 25.0f, ship.str(), 0.58f, 0.82f, 0.92f, 1.0f);
		m_Renderer->DrawString(-width * 0.5f + 22.0f,
			-height * 0.5f + 60.0f,
			L"방향키 회전/추진 | 왼쪽 Shift 독립 부스터 | 목적지 근처 E 착륙",
			0.54f,
			0.72f,
			0.80f,
			0.92f);
	}

	constexpr float messagePadding = 13.0f;
	constexpr float messageVerticalPadding = 11.0f;
	constexpr float messageLineHeight = 22.0f;
	const auto drawHudMessage = [&](const std::wstring& value, float left, float boxWidth,
		float bottom, float top, float accentR, float accentG, float accentB) {
		const int availableLines = static_cast<int>(
			(top - bottom - messageVerticalPadding * 2.0f) / messageLineHeight);
		if (availableLines < 1 || value.empty())
			return;
		auto lines = WrapTextToWidth(value, boxWidth - messagePadding * 2.0f);
		if (lines.size() > static_cast<size_t>(availableLines))
		{
			lines.resize(availableLines);
			auto& lastLine = lines.back();
			while (!lastLine.empty() &&
				EstimatedTextWidth(lastLine) + EstimatedTextWidth(L"…") > boxWidth - messagePadding * 2.0f)
				lastLine.pop_back();
			lastLine += L"…";
		}
		const float boxHeight = messageVerticalPadding * 2.0f + messageLineHeight * static_cast<float>(lines.size());
		const float centerY = bottom + boxHeight * 0.5f;
		m_Renderer->DrawRect(left + boxWidth * 0.5f, centerY, boxWidth, boxHeight, 0.025f, 0.04f, 0.055f, 0.95f);
		m_Renderer->DrawRect(left + 3.0f, centerY, 6.0f, boxHeight, accentR, accentG, accentB, 0.94f);
		for (size_t line = 0; line < lines.size(); ++line)
			m_Renderer->DrawString(left + messagePadding,
				bottom + boxHeight - messageVerticalPadding - 17.0f - static_cast<float>(line) * messageLineHeight,
				lines[line], 0.88f, 0.92f, 0.94f, 1.0f);
	};

	const bool showLevelUp = groundHud && !m_Paused && m_LevelUpFlash > 0.0f;
	const bool showControls = groundHud && m_Keys['\t'];
	constexpr float levelUpWidth = 300.0f;
	constexpr float controlsWidth = 308.0f;
	const float reservedCenterWidth = std::max(showLevelUp ? levelUpWidth : 0.0f,
		showControls ? controlsWidth : 0.0f);
	const float maxSideWidth = reservedCenterWidth > 0.0f ?
		(width - reservedCenterWidth) * 0.5f - 14.0f - panelGap : width * 0.46f;
	float lowerCenterTop = screenBottom;
	const std::wstring interaction = InteractionText();
	const float promptWidth = groundHud ? 2.0f * (std::min(-equipmentRight, progressionLeft) - panelGap) :
		width - 28.0f;
	if (!interaction.empty() && (groundHud || flightHud))
	{
		const float interactionWidth = std::min(std::max(210.0f, EstimatedTextWidth(interaction) + 28.0f), promptWidth);
		const auto lines = WrapTextToWidth(interaction, interactionWidth - 28.0f);
		const float boxHeight = 12.0f + messageLineHeight * static_cast<float>(lines.size());
		const float interactionBottom = screenBottom + (flightHud ? 92.0f : 10.0f);
		lowerCenterTop = interactionBottom + boxHeight;
		m_Renderer->DrawRect(0.0f, interactionBottom + boxHeight * 0.5f,
			interactionWidth, boxHeight, 0.02f, 0.05f, 0.07f, 0.92f);
		for (size_t line = 0; line < lines.size(); ++line)
			m_Renderer->DrawString(-interactionWidth * 0.5f + 14.0f,
				lowerCenterTop - 23.0f - static_cast<float>(line) * messageLineHeight,
				lines[line], 0.78f, 0.94f, 0.96f, 1.0f);
	}
	if (showControls)
	{
		const std::wstring controls = L"WASD 8방향 이동 · E 상호작용\n마우스 조준·공격 · Space 회피";
		const float helpBottom = std::max(lowerCenterTop, screenBottom + 44.0f) + panelGap;
		const float helpTop = helpBottom + messageVerticalPadding * 2.0f + messageLineHeight * 2.0f;
		drawHudMessage(controls, -controlsWidth * 0.5f, controlsWidth, helpBottom, helpTop,
			0.32f, 0.72f, 0.80f);
	}

	float sidePanelsTop = groundHud ? centerHeaderBottom - panelGap : screenTop;
	float bannerTop = 0.0f;
	float bannerBottom = 0.0f;
	const bool hostilityWarning = groundHud && !PurificationComplete() &&
		m_CampaignHostilityWarningUntil > m_TotalTime;
	const bool queenWarning = m_Mode == FirstLevel && m_CurrentShip == 2 &&
		m_CampaignGround[2].queenAnnouncementUntil > m_TotalTime;
	const bool redWarning = hostilityWarning || queenWarning;
	const bool entryObjective = groundHud && m_EntryObjectiveUntil > m_TotalTime;
	const bool queenRetreatNotice = m_Mode == FirstLevel && m_CurrentShip == 2 &&
		m_CampaignGround[2].queenRetreatNoticeUntil > m_TotalTime;
	const bool shipImpact = flightHud && m_ShipImpactFlash > 0.0f;
	if ((redWarning || queenRetreatNotice || entryObjective || shipImpact) && !m_Paused)
	{
		const float panelWidth = std::min(580.0f, width - 28.0f);
		const auto lines = WrapTextToWidth(
			shipImpact ? L"경고: 선체 충격 감지" : queenWarning ? L"공허종 여왕이 등장했습니다" :
			hostilityWarning ? L"당신은 너무 많은 아군을 사살했습니다. 모든 아군이 당신을 적으로 인식할 것입니다." :
			queenRetreatNotice ? L"여왕이 도주했습니다. 하지만 곧 돌아올 것입니다." :
				m_EntryObjective,
			panelWidth - 36.0f);
		constexpr float lineHeight = 26.0f;
		const float textHeight = static_cast<float>(lines.size()) * lineHeight;
		const float panelHeight = textHeight + 28.0f;
		const float centerY = std::min(0.0f, centerHeaderBottom - panelGap - panelHeight * 0.5f);
		bannerTop = centerY + panelHeight * 0.5f;
		bannerBottom = centerY - panelHeight * 0.5f;
		sidePanelsTop = bannerBottom - panelGap;
		const bool danger = redWarning || shipImpact;
		m_Renderer->DrawRect(0.0f, centerY, panelWidth, panelHeight,
			danger ? 0.22f : 0.025f, danger ? 0.015f : 0.10f,
			danger ? 0.025f : 0.24f, 0.86f);
		m_Renderer->DrawRect(0.0f, centerY + panelHeight * 0.5f - 2.0f, panelWidth, 4.0f,
			danger ? 1.0f : 0.12f, danger ? 0.045f : 0.60f,
			danger ? 0.075f : 1.0f, 0.90f);
		float y = centerY + textHeight * 0.5f - lineHeight + 5.0f;
		for (const std::wstring& line : lines)
		{
			m_Renderer->DrawString(-EstimatedTextWidth(line) * 0.5f, y, line,
				danger ? 1.0f : 0.42f, danger ? 0.10f : 0.78f,
				danger ? 0.15f : 1.0f, 0.96f);
			y -= lineHeight;
		}
	}
	if (m_Paused)
	{
		const float centerY = std::min(0.0f, centerHeaderBottom - panelGap - 52.5f);
		sidePanelsTop = centerY - 52.5f - panelGap;
		m_Renderer->DrawRect(0.0f, centerY, 300.0f, 105.0f, 0.01f, 0.015f, 0.025f, 0.95f);
		const std::wstring title = L"일시 정지";
		const std::wstring instruction = L"계속하려면 ESC를 누르십시오";
		m_Renderer->DrawString(-EstimatedTextWidth(title) * 0.5f, centerY + 12.0f,
			title, 0.76f, 0.90f, 0.94f, 1.0f);
		m_Renderer->DrawString(-EstimatedTextWidth(instruction) * 0.5f, centerY - 18.0f,
			instruction, 0.48f, 0.63f, 0.68f, 1.0f);
	}
	if (m_Mode == Complete)
	{
		const float centerY = std::min(height * 0.27f, missionBottom - panelGap - 52.5f);
		sidePanelsTop = std::min(sidePanelsTop, centerY - 52.5f - panelGap);
		m_Renderer->DrawRect(0.0f, centerY, 470.0f, 105.0f, 0.01f, 0.02f, 0.035f, 0.94f);
		m_Renderer->DrawString(-115.0f,
			centerY + 20.0f,
			m_CurrentShip == 4 ? L"아스테리온 임무 완료" : L"퀘스트 완료: 마지막 항로",
			0.32f,
			0.90f,
			0.92f,
			1.0f);
		m_Renderer->DrawString(-175.0f,
			centerY - 8.0f,
			m_CurrentShip == 4 ? L"베스퍼 준비 중 · E로 귀환" : L"새 목표: 구조 신호의 근원을 조사하십시오",
			0.70f,
			0.72f,
			0.82f,
			1.0f);
		m_Renderer->DrawString(
			-72.0f, centerY - 34.0f, L"R 키로 다시 시작", 0.48f, 0.65f, 0.70f, 1.0f);
	}

	if (showLevelUp)
	{
		constexpr float levelUpHeight = 101.0f;
		const float levelUpTop = centerHeaderBottom - panelGap;
		float centerY = std::min(75.0f, levelUpTop - levelUpHeight * 0.5f);
		if (bannerTop > bannerBottom)
			centerY = levelUpTop - levelUpHeight >= bannerTop + panelGap ?
				std::max(centerY, bannerTop + panelGap + levelUpHeight * 0.5f) :
				bannerBottom - panelGap - levelUpHeight * 0.5f;
		const auto drawCentered = [&](float y, const std::wstring& line, float r, float g, float b, float a) {
			m_Renderer->DrawString(-EstimatedTextWidth(line) * 0.5f, y, line, r, g, b, a);
		};
		const float pulse = 0.78f + std::sin(m_TotalTime * 8.0f) * 0.18f;
		m_Renderer->DrawRect(0.0f, centerY, levelUpWidth, levelUpHeight, 0.025f, 0.08f, 0.075f, 0.94f);
		drawCentered(centerY + 27.0f, L"레벨 상승", 0.30f, 1.0f, 0.72f, pulse);
		drawCentered(centerY + 5.0f, L"스탯 포인트 +" + std::to_wstring(StatPointsPerLevel),
			0.78f, 0.92f, 0.86f, 1.0f);
		drawCentered(centerY - 17.0f, L"[1] 화력  [2] 기동  [3] 생존", 0.78f, 0.92f, 0.86f, 1.0f);
		drawCentered(centerY - 39.0f, L"남은 스탯 포인트 " + std::to_wstring(m_StatPoints), 0.52f, 0.72f, 0.70f, 1.0f);
	}

	const float sidePanelsBottom = std::max(lowerLeftTop, lowerCenterTop) + panelGap;
	if (m_MessageTimer > 0.0f)
		drawHudMessage(m_Message, screenLeft + 14.0f, std::min(430.0f, maxSideWidth),
			sidePanelsBottom, std::min(sidePanelsTop, missionBottom - panelGap), 0.94f, 0.56f, 0.20f);
	if (m_DialogueTimer > 0.0f && groundHud)
	{
		constexpr float minimapBottomOffset = 124.0f + 95.0f;
		const float dialogueWidth = std::min(500.0f, maxSideWidth);
		const float dialogueBottom = std::max(screenBottom + progressionTopOffset, lowerCenterTop) + panelGap;
		drawHudMessage(m_Dialogue, screenRight - 14.0f - dialogueWidth, dialogueWidth, dialogueBottom,
			std::min(sidePanelsTop, screenTop - minimapBottomOffset - panelGap), 0.20f, 0.76f, 0.84f);
	}
}

void Game::RenderSpaceMinimap()
{
	const float centerX = m_Renderer->Width() * 0.5f - 145.0f;
	const float centerY = m_Renderer->Height() * 0.5f - 124.0f;
	m_Renderer->DrawDiamond(centerX, centerY, 258.0f, 190.0f,
		0.025f, 0.061f, 0.075f, 0.96f);
	m_Renderer->DrawString(centerX - 116.0f, centerY + 92.0f,
		L"우주 항로", 0.52f, 0.88f, 0.94f, 1.0f);
	auto project = [&](const WorldPoint& point) -> ScreenPoint {
		return {centerX + (point.x - SpaceBoundaryCenter.x) / SpaceBoundaryHalfWidth * 120.0f,
			centerY + (point.y - SpaceBoundaryCenter.y) / SpaceBoundaryHalfHeight * 87.0f};
	};
	for (int i = 0; i < 6; ++i)
	{
		const ScreenPoint planet = project(FixedShipPosition(i));
		const bool destination = !PurificationComplete() && i == m_TravelDestinationShip;
		m_Renderer->DrawEllipse(planet.x, planet.y, 8.0f, 8.0f,
			destination ? 1.0f : 0.52f, destination ? 0.74f : 0.70f, 0.38f, 1.0f);
	}
	const ScreenPoint player = project(m_ShipPosition);
	m_Renderer->DrawDiamond(player.x, player.y, 15.0f, 12.0f, 0.02f, 0.16f, 0.21f, 1.0f);
	m_Renderer->DrawDiamond(player.x, player.y, 11.0f, 8.0f, 0.22f, 0.92f, 1.0f, 1.0f);
}

void Game::RenderGroundDirectionArrows()
{
	if (m_PlayerHealth <= 0.0f)
		return;

	struct NearestTarget
	{
		const WorldPoint* position = nullptr;
		float distanceSquared = 0.0f;
	};
	auto consider = [this](NearestTarget& nearest, const WorldPoint& point)
	{
		const float dx = point.x - m_Player.x;
		const float dy = point.y - m_Player.y;
		const float distanceSquared = dx * dx + dy * dy;
		if (!nearest.position || distanceSquared < nearest.distanceSquared)
		{
			nearest.position = &point;
			nearest.distanceSquared = distanceSquared;
		}
	};

	const bool erebus = m_Mode == FirstLevel;
	NearestTarget record;
	if (erebus)
		for (const StoryDocument& document : m_StoryDocuments)
			if (!document.read)
				consider(record, document.position);
	if (m_CurrentShip == 3 && !m_AsterionWitnessHeard && !record.position)
		consider(record, AsterionWitnessPosition);

	const ScreenPoint origin = WorldToScreen(m_Player.x, m_Player.y);
	auto drawArrow = [this, &origin](const WorldPoint* target, float radius,
		float red, float green, float blue)
	{
		if (!target)
			return;
		const ScreenPoint screen = WorldToScreen(target->x, target->y);
		const float dx = screen.x - origin.x;
		const float dy = screen.y - origin.y;
		const float length = Length(dx, dy);
		if (length < 1.0f)
			return;
		const float x = dx / length;
		const float y = dy / length;
		const ScreenPoint tip = {origin.x + x * (radius + 10.0f),
			origin.y + y * (radius + 10.0f)};
		const ScreenPoint left = {origin.x + x * (radius - 7.0f) - y * 6.0f,
			origin.y + y * (radius - 7.0f) + x * 6.0f};
		const ScreenPoint right = {origin.x + x * (radius - 7.0f) + y * 6.0f,
			origin.y + y * (radius - 7.0f) - x * 6.0f};
		m_Renderer->DrawQuad(tip, left, right, right, red, green, blue, 0.96f);
	};

	if (PurificationComplete())
	{
		const WorldPoint boarding = BoardingPosition();
		drawArrow(&boarding, 120.0f, 0.22f, 0.92f, 1.0f);
		return;
	}
	if (m_Mode == FirstLevel && (m_CurrentShip == 2 || m_CurrentShip >= 4))
	{
		const WorldPoint* target = CampaignGroundObjectiveTarget();
		const WorldPoint dock = m_CurrentShip == 5 ? HeliosDockPosition() : FirstLevelPersonalShipDockPosition;
		const WorldPoint boarding = {dock.x, dock.y + 3.0f};
		if (m_CurrentShip == 5 && m_CampaignGround[5].reported)
			target = &boarding;
		drawArrow(target, 76.0f, 1.0f, 0.84f, 0.15f);
		return;
	}
	drawArrow(record.position, 76.0f, 1.0f, 0.84f, 0.15f);
	const WorldPoint& landing = erebus ? FirstLevelPersonalShipDockPosition :
		TutorialPersonalShipDockPosition;
	drawArrow(&landing, 120.0f, 0.22f, 0.92f, 1.0f);
}

void Game::RenderGameplayMinimap()
{
	const float centerX = m_Renderer->Width() * 0.5f - 145.0f;
	const float centerY = m_Renderer->Height() * 0.5f - 124.0f;
	// Inverse isometric projection gives the viewport extent along each world axis.
	const int radius = std::max(36, static_cast<int>(std::ceil(
		m_Renderer->Width() / TileWidth + m_Renderer->Height() / TileHeight)) + 6);
	const float tileSpan = static_cast<float>(radius * 2 + 1);
	const float scaleX = 123.0f / tileSpan;
	const float scaleY = 89.0f / tileSpan;
	const bool erebus = m_Mode == FirstLevel;
	m_Renderer->DrawDiamond(
		centerX, centerY, 258.0f, 190.0f, 0.025f, 0.061f, 0.075f, 0.96f);
	m_Renderer->DrawString(centerX - 116.0f, centerY + 92.0f,
		erebus ? std::wstring(FixedShipName(m_CurrentShip)) + L" · 주변 지형" : L"노크티스 · 주변 지형",
		0.52f, 0.88f, 0.94f, 1.0f);

	const int centerTileX = static_cast<int>(std::floor(m_Player.x + 0.5f));
	const int centerTileY = static_cast<int>(std::floor(m_Player.y + 0.5f));
	std::vector<Obstacle> footprints;
	if (!erebus)
	{
		for (const NoctisBuilding& building : NoctisBuildings)
			footprints.push_back(BuildMeshCollision(building.center.x, building.center.y,
				m_NoctisSystemsOnline ? building.poweredMesh : building.unpoweredMesh,
				NoctisBuildingScale, 0.0f, building.halfWidth, building.halfHeight));
	}
	else
	{
		for (const InteriorPropPlacement& prop : m_LevelInteriorProps)
		{
			if (!BuildingRenderer::IsBuilding(prop.meshName) ||
				std::fabs(prop.position.x - centerTileX) > radius + 7.0f ||
				std::fabs(prop.position.y - centerTileY) > radius + 7.0f)
				continue;
			footprints.push_back(BuildMeshCollision(prop.position.x, prop.position.y,
				prop.meshName, prop.scale, BuildingRenderer::Yaw(prop.meshName) + prop.rotation,
				prop.halfWidth, prop.halfHeight));
		}
	}
	const int minX = erebus ? centerTileX - radius : std::max(-34, centerTileX - radius);
	const int maxX = erebus ? centerTileX + radius : std::min(22, centerTileX + radius);
	const int minY = erebus ? centerTileY - radius : std::max(-34, centerTileY - radius);
	const int maxY = erebus ? centerTileY + radius : std::min(22, centerTileY + radius);
	auto project = [&](float x, float y) -> ScreenPoint
	{
		const float dx = x - centerTileX;
		const float dy = y - centerTileY;
		return {centerX + (dx - dy) * scaleX, centerY - (dx + dy) * scaleY};
	};
	for (int y = minY; y <= maxY; ++y)
	{
		int runStart = minX;
		int previous = 0;
		for (int x = minX; x <= maxX + 1; ++x)
		{
			int terrain = 0;
			const float tileX = static_cast<float>(x);
			const float tileY = static_cast<float>(y);
			if (x <= maxX &&
				(erebus ? IsFirstLevelWalkable(tileX, tileY) : IsTutorialFloor(tileX, tileY)))
			{
				terrain = erebus
					? (m_FirstLevelTiles[(y + m_FirstLevelSize / 2) * m_FirstLevelSize +
						x + m_FirstLevelSize / 2])
					: (IsNoctisForestPath(x, y) ? 3 : IsNoctisUrban(tileX, tileY) ? 2 : 1);
				for (const Obstacle& footprint : footprints)
				{
					if (std::fabs(x - footprint.x) <= footprint.halfWidth &&
						std::fabs(y - footprint.y) <= footprint.halfHeight)
					{
						terrain = 4;
						break;
					}
				}
			}
			if (terrain == previous)
				continue;
			if (previous != 0)
			{
				const bool building = previous == 4;
				m_Renderer->DrawQuad(project(runStart - 0.5f, y - 0.5f),
					project(x - 0.5f, y - 0.5f), project(x - 0.5f, y + 0.5f),
					project(runStart - 0.5f, y + 0.5f),
					building ? 0.55f : previous == 3 ? 0.79f * RoadBrightness : 0.14f,
					building ? 0.57f : previous == 3 ? 0.65f * RoadBrightness : 0.31f,
					building ? 0.62f : previous == 3 ? 0.17f * RoadBrightness : previous == 2 ? 0.37f : 0.18f, 1.0f);
			}
			runStart = x;
			previous = terrain;
		}
	}
	for (const VoidPortal& portal : m_VoidPortals)
	{
		if (portal.health <= 0 ||
			std::fabs(portal.position.x - centerTileX) > radius ||
			std::fabs(portal.position.y - centerTileY) > radius)
			continue;
		const ScreenPoint marker = project(portal.position.x, portal.position.y);
		const float diameter = 1.0f + 3.0f * portal.size;
		m_Renderer->DrawEllipse(marker.x, marker.y, diameter, diameter,
			0.30f, 0.055f, 0.48f, 1.0f);
	}
	for (const Enemy& enemy : m_Enemies)
	{
		if (enemy.kind != VoidKind::Queen || !enemy.active || enemy.health <= 0 ||
			std::fabs(enemy.position.x - centerTileX) > radius ||
			std::fabs(enemy.position.y - centerTileY) > radius)
			continue;

		const ScreenPoint marker = project(enemy.position.x, enemy.position.y);
		const float width = 17.0f + 1.5f * std::sin(2.0f * Pi * m_TotalTime / 1.2f);
		m_Renderer->DrawEllipse(marker.x, marker.y, width * 1.25f, width * 1.25f,
			1.0f, 0.015f, 0.035f, 0.24f);
		// Mirror two halves, leaving the eye triangles open to the terrain underneath.
		for (int side = -1; side <= 1; side += 2)
		{
			const auto point = [&](float x, float y) -> ScreenPoint
			{
				return {marker.x + side * width * x, marker.y + width * y};
			};
			const ScreenPoint crest = point(0.0f, 0.31f);
			const ScreenPoint notch = point(0.17f, 0.16f);
			const ScreenPoint horn = point(0.50f, 0.33f);
			const ScreenPoint cheek = point(0.25f, -0.11f);
			const ScreenPoint fang = point(0.33f, -0.32f);
			const ScreenPoint chin = point(0.0f, -0.12f);
			const ScreenPoint outerEye = point(0.245f, 0.125f);
			const ScreenPoint lowerEye = point(0.16f, -0.065f);
			const ScreenPoint innerEye = point(0.035f, -0.05f);
			const auto fill = [&](ScreenPoint a, ScreenPoint b, ScreenPoint c)
			{
				m_Renderer->DrawTriangle(a, side > 0 ? c : b, side > 0 ? b : c,
					1.0f, 0.012f, 0.035f, 1.0f);
			};
			fill(crest, notch, innerEye);
			fill(notch, outerEye, innerEye);
			fill(notch, horn, outerEye);
			fill(horn, cheek, outerEye);
			fill(cheek, lowerEye, outerEye);
			fill(cheek, fang, lowerEye);
			fill(fang, chin, lowerEye);
			fill(chin, innerEye, lowerEye);
			fill(chin, crest, innerEye);
		}
		break;
	}
	const auto projectPersistentMarker = [&](WorldPoint position) {
		const float dx = position.x - centerTileX;
		const float dy = position.y - centerTileY;
		const float extent = std::max(std::fabs(dx), std::fabs(dy));
		const float insetRadius = radius * 0.89f;
		const float factor = extent > radius ? insetRadius / extent : 1.0f;
		return project(centerTileX + dx * factor, centerTileY + dy * factor);
	};
	if (erebus && m_CurrentShip == 5)
	{
		const auto& defense = m_CampaignGround[5];
		for (int lane = 0; lane < 4; ++lane)
		{
			const auto marker = projectPersistentMarker(HeliosEntrancePosition(lane));
			const bool active = !defense.complete && lane == defense.entrance;
			const bool secured = defense.complete || lane < defense.entrance;
			m_Renderer->DrawDiamond(marker.x, marker.y, 17.0f, 15.0f, 0.10f, 0.09f, 0.07f, 1.0f);
			m_Renderer->DrawDiamond(marker.x, marker.y, 12.0f, 10.0f,
				active ? 0.36f : 0.18f, active ? 0.58f : secured ? 0.30f : 0.42f,
				active ? 1.0f : secured ? 0.62f : 0.84f, 1.0f);
		}
	}
	const WorldPoint dock = !erebus ? TutorialPersonalShipDockPosition :
		m_CurrentShip == 5 ? HeliosDockPosition() : FirstLevelPersonalShipDockPosition;
	const auto ship = projectPersistentMarker(dock);
	m_Renderer->DrawDiamond(ship.x, ship.y, 15.0f, 12.0f, 0.02f, 0.16f, 0.21f, 1.0f);
	m_Renderer->DrawDiamond(ship.x, ship.y, 11.0f, 8.0f, 0.22f, 0.92f, 1.0f, 1.0f);

	const float playerX = m_Player.x - centerTileX;
	const float playerY = m_Player.y - centerTileY;
	m_Renderer->DrawDiamond(centerX + (playerX - playerY) * scaleX,
		centerY - (playerX + playerY) * scaleY, 10.0f, 7.0f, 0.22f, 0.92f, 1.0f, 1.0f);
}
