#pragma once

#include <string>
#include <vector>

#include "ModelLibrary.h"
#include "PrototypeRenderer.h"
#include "SceneGraph.h"

class LocalMonitoringServer;

enum GameSpecialKey
{
	GameKeyLeft,
	GameKeyUp,
	GameKeyRight,
	GameKeyDown,
	GameKeyLeftShift,
	GameKeyRightShift
};

enum GameMouseInput
{
	GameMouseLeftButton,
	GameMouseButtonDown,
	GameMouseButtonUp
};

struct WorldPoint
{
	float x;
	float y;
};

struct ShipLevelProfile
{
	int shipIndex;
	const char* id;
	const wchar_t* name;
	WorldPoint spacePosition;
	int npcAlive;
	int npcTotal;
	int voidAlive;
	int voidTotal;
	const char* status;
	const char* atmosphereProfile;
	int fear;
	int contamination;
	int power;
};

enum InteriorObjectType
{
	CargoCrate,
	ControlConsole,
	MedicalPod,
	PowerRelay,
	CoolantPipe,
	EngineModule,
	HullWall
};

struct Obstacle
{
	float x;
	float y;
	float halfWidth;
	float halfHeight;
	float visualHeight;
	float r;
	float g;
	float b;
	InteriorObjectType type;
};

enum class VoidKind { Quadruped, Heavy, Ranged, Queen };
constexpr int QueenBaseHealth = 300;
constexpr float QueenVoidMeshScale = 28.0f;
constexpr float QueenAttackPoseDuration = 32.0f / 30.0f;
constexpr int QueenBurrowFrameCount = 14;
constexpr float QueenBurrowFrameRate = 15.0f;
constexpr float QueenBurrowDuration = QueenBurrowFrameCount / QueenBurrowFrameRate;
constexpr int QueenEmergeFrameCount = 17;
constexpr float QueenEmergeDuration = QueenEmergeFrameCount / QueenBurrowFrameRate;

constexpr int RangedVoidStatMultiplier = 2;
constexpr int HeavyVoidStatMultiplier = 3;
constexpr int RangedVoidMaxHealth = 5 * RangedVoidStatMultiplier;
constexpr int HeavyVoidMaxHealth = 30 * HeavyVoidStatMultiplier;
constexpr float EliteVoidMeshScale = 19.0f;

struct Enemy
{
	WorldPoint position;
	int health;
	bool active;
	float attackCooldown;
	WorldPoint homePosition;
	float wanderPhase;
	WorldPoint facingDirection;
	bool moving;
	float healthBarUntil = 0.0f;
	float hitFlashUntil = 0.0f;
	bool joinedAssault = false;
	int sourcePortal = -1;
	float raidRemaining = 0.0f;
	VoidKind kind = VoidKind::Quadruped;
	float walkPoseTime = 0.0f;
	float attackPoseTime = -1.0f;
	float bodyHalfWidth = 0.0f;
	float bodyHalfHeight = 0.0f;
	float burrowPoseTime = -1.0f;
	int queenRevivals = 0;
	int QueenAppearance() const { return queenRevivals + 1; }
	int QueenMaxHealth() const
	{
		return QueenBaseHealth + 50 * queenRevivals;
	}
	float dissolveStartedAt = -1.0f;
	float corpseExpiresAt = -1.0f;
	float emergePoseTime = -1.0f;
};

struct Projectile
{
	WorldPoint position;
	WorldPoint previousPosition;
	WorldPoint velocity;
	float life;
	float distanceTravelled;
	float maximumDistance;
	int damage;
	bool charged;
	int ownerType;
	int ownerId;
	bool friendlyNpcShot = false;
	bool targetsPlayerOnly = false;
	bool isSpreadShot = false;
};

struct ExperienceOrb
{
	WorldPoint position;
	float life;
};

struct StoryDocument
{
	WorldPoint position;
	int documentId;
	bool read;
	int readingOrder = -1;
};

struct LevelSurvivor
{
	static constexpr int VesperDirectorPattern = 10;
	static constexpr int WarWearyRefugeePattern = 11;
	static constexpr int WarWearySoldierPattern = 12;
	static constexpr int DisillusionedRefugeePattern = 13;
	static constexpr int DisillusionedSoldierPattern = 14;
	WorldPoint position;
	int survivorId;
	bool talked;
	int pattern;
	float health;
	float fear;
	float actionTimer;
	float fireCooldown;
	WorldPoint homePosition;
	bool armed;
	bool confused;
	WorldPoint aimDirection;
	int squadId;
	float healthBarUntil = 0.0f;
	float hitFlashUntil = 0.0f;
	WorldPoint fleeFrom = {};
	float fleeUntil = 0.0f;
	bool erebusReinforcement = false;
	float guardReplacementAt = 0.0f;
	float guardReportAt = 0.0f;
	int postwarLine = 0;

	void FleeFrom(WorldPoint threat, float now)
	{
		if (!confused && health > 0.0f)
		{
			fleeFrom = threat;
			fleeUntil = now + 2.0f;
		}
	}
};

struct MagazinePickup
{
	WorldPoint position;
	bool collected;
};

struct MapVisualTile
{
	WorldPoint position;
	int type;
	float variation;
};

struct InteriorPropPlacement
{
	WorldPoint position;
	std::string meshName;
	float scale;
	float rotation;
	float halfWidth;
	float halfHeight;
	Obstacle collision = {};
};

struct NeutralNpc
{
	WorldPoint position;
	bool dead;
	float animationOffset;
	int dialogueId;
	bool talked;
	float health;
	float healthBarUntil = 0.0f;
	float hitFlashUntil = 0.0f;
	float hostileFireCooldown = 0.0f;
};

struct Asteroid
{
	WorldPoint position;
	WorldPoint velocity;
	float radius;
	float collisionRadius;
	float rotation;
	float rotationSpeed;
};

class Game
{
  public:
	explicit Game(PrototypeRenderer* renderer);
	~Game();
	void Reset();
	void Update(float deltaSeconds);
	void Render();
	void Resize(int width, int height);

	void KeyDown(unsigned char key);
	void KeyUp(unsigned char key);
	void SpecialDown(int key);
	void SpecialUp(int key);
	void MouseMove(int x, int y);
	void MouseButton(int button, int state);

  private:
	enum GameMode
	{
		OnFoot,
		ShipControl,
		Transition,
		FirstLevel,
		Complete
	};
	enum QuestStage
	{
		InspectTerminal,
		CollectTutorialWeapon,
		FindCore,
		ActivateNoctisSystems,
		BoardPersonalShipToErebus,
		FlyToSignal,
		QuestComplete,
		CollectLevelWeapon,
		EarnExperience,
		AllocateStats,
		FirstLevelComplete,
		ExploreErebus,
		FlyToAsterion,
		BoardPersonalShipToNoctis,
		ReturnToNoctis,
		BoardPersonalShipToStation,
		FlyToStation
	};

	void UpdateOnFoot(float deltaSeconds);
	class PlayerCharacter;
	class HumanCharacter;
	class VoidCharacter;
	void UpdateGroundCharacters(float deltaSeconds);
	void DrawGroundCharacters();
	void UpdateShip(float deltaSeconds);
	void UpdateAsteroids(float deltaSeconds);
	void RespawnAsteroid(Asteroid& asteroid, size_t asteroidIndex);
	void AssignSurvivorSquads(std::vector<LevelSurvivor>& survivors);
	void ApplyProjectileHit(Enemy& enemy, int damage);
	void UpdateProjectiles(float deltaSeconds);
	void InteractWithErebus();
	void UpdateFirstLevel(float deltaSeconds);
	void UpdateErebusReinforcements(float deltaSeconds);
	void GenerateFirstLevel();
	void GenerateAsterion();
	void GenerateCampaignGround();
	void UpdateCampaignGround(float dt);
	void InteractCampaignGround();
	std::wstring CampaignGroundPrompt() const;
	std::wstring CampaignGroundObjective() const;
	const WorldPoint* CampaignGroundObjectiveTarget() const;
	WorldPoint HeliosDockPosition() const;
	WorldPoint HeliosEntrancePosition(int entrance) const;
	const WorldPoint* ActiveHeliosDevice() const;
	void DamageCampaignDefenseDevice(float damage);
	void DrawDefenseDeviceMesh(const char* mesh, float x, float y, float scale, float hitFlashUntil);
	void SpawnPurifierPortalClusters(int wave);
	Obstacle QueenGroundFootprint() const;
	void GeneratePurifierDefense();
	void PopulateFinaleAftermath();
	void PopulatePlanetAftermath();
	int NearbyFinaleRecord() const;
	void ReadFinaleRecord(StoryDocument& record);
	void UpdatePurifierDefense(float dt);
	bool LaunchQueenBroodPods(const Enemy& queen);
	void ChargeQueenBroodPods(const Enemy& queen, float dt);
	void UpdateQueenBroodPods(float dt);
	void DrawQueenBroodPods();
	void UpdatePurificationWave(float dt);
	void DrawPurificationWave();
	std::wstring PurifierDefenseObjective() const;
	bool IsNearPurifier() const;
	bool IsBlockedByLargeVoid(float x, float y, float radius) const;
	void CaptureDefenseEntry();
	void RestartHelios(const wchar_t* reason);
	WorldPoint HeliosGuardFacing(size_t survivorIndex) const;
	void DrawCampaignGroundObjects();
	void DrawPurifierBuilding();
	static constexpr int CampaignHostilityThreshold = 20;
	static constexpr int CampaignRecoveryTarget = 50;
	int m_CampaignInfamyKills = 0;
	int m_CampaignRecoveryKills = 0;
	float m_CampaignHostilityWarningUntil = 0.0f;
	bool NpcsHostileToPlayer() const
	{
		return !PurificationComplete() && m_CampaignInfamyKills >= CampaignHostilityThreshold;
	}
	void ResetKillProgress();
	void RecordFriendlyKill();
	struct CampaignGroundProgress
	{
		bool aftermathPopulationPlaced = false;
		static constexpr float HeliosDefenseSeconds = 90.0f;
		static constexpr int HeliosDeviceMaxHealth = 500;
		static constexpr int PurifierMaxHealth = 5000;
		bool hostile = false;
		bool started = false;
		bool complete = false;
		bool failed = false;
		bool reported = false;
		int entrance = 0;
		float elapsed = 0.0f;
		float recovery = 0.0f;
		float purifierHealth = PurifierMaxHealth;
		float purifierHealthBarUntil = 0.0f;
		float purifierHitFlashUntil = 0.0f;
		Obstacle purifierFootprint{};
		int purifierPortalWave = 0;
		float waveRadius = -1.0f;
		float respawnNoticeUntil = 0.0f;
		float heliosDeviceHealth = HeliosDeviceMaxHealth;
		float heliosDeviceHealthBarUntil = 0.0f;
		float heliosDeviceHitFlashUntil = 0.0f;
		float queenReturn = 0.0f;
		int queenEmergences = 0;
		int queenEntrance = -1;
		float broodPodAttackTime = 0.0f;
		float broodPodRetryAt = 0.0f;
		unsigned int broodPodCasts = 0;
		struct BroodPod
		{
			WorldPoint landing;
			WorldPoint approach;
			float initialHeight;
			float age = 0.0f;
			int hatchlings = 0;
		};
		std::vector<BroodPod> queenBroodPods;
		float queenAnnouncementUntil = 0.0f;
		float queenRetreatNoticeUntil = 0.0f;
		float failedRestartAt = 0.0f;
	};
	CampaignGroundProgress m_CampaignGround[6];
	struct DefenseEntryProgress
	{
		int level, experience, nextLevelExperience, statPoints, firepower, agility, vitality;
		float maxHealth;
		bool medicalDroneUsed;
	};
	DefenseEntryProgress m_DefenseEntry{};
	void RestoreDefenseEntry();
	class StoryCorpsePlacement
	{
	public:
		static bool Place(Game& game, WorldPoint preferred, WorldPoint facing, int role, int searchRadius = 8);
	};
	void SwapGroundState(int ship);
	int NearbyLandingPlanet() const;
	bool IsFirstLevelConnected(const std::vector<int>& tiles) const;
	bool IsFirstLevelWalkable(float x, float y) const;
	bool IsFirstLevelAreaWalkable(float x, float y, float radius) const;
	void AwardExperience(int amount, const WorldPoint& position);
	void ApplyStatInput();
	void HandleInteraction();
	void HandleAttack();
	int MagazineCapacity() const;
	void SetMessage(const std::wstring& message, float seconds);
	void SetDialogue(const std::wstring& dialogue, const WorldPoint& speakerPosition, float seconds);
	bool CanMoveTo(float x, float y, float radius = 0.28f) const;
	bool OverlapsObstacle(float x, float y, float radius, const Obstacle& obstacle) const;
	Obstacle BuildMeshCollision(float x,
		float y,
		const std::string& meshName,
		float scale,
		float rotation,
		float fallbackHalfWidth,
		float fallbackHalfHeight) const;
	Obstacle BuildObstacleCollision(const Obstacle& obstacle) const;
	void CacheBuildingCollisions(std::vector<InteriorPropPlacement>& props);
	void CacheNoctisBuildingCollisions();
	bool IsBlockedByInteriorProps(float x,
		float y,
		float radius,
		const std::vector<InteriorPropPlacement>& props) const;
	bool IsBlockedByInteriorFixture(float x, float y, float radius, bool firstLevel) const;
	bool IsTutorialFloor(float x, float y) const;
	bool IsTutorialAreaWalkable(float x, float y, float radius) const;
	bool IsNear(const WorldPoint& point, float distance) const;
	bool AllEnemiesDefeated() const;
	bool m_NoctisCombatCleared = false;
	void CreateVoidPortals();
	void UpdateVoidPortals(float deltaSeconds);
	void DrawVoidPortals();
	void DrawWorldHealthBars();
	bool AllStoryDocumentsRead() const;
	bool AreLevelEnginesActive() const;
	WorldPoint FixedShipPosition(int shipIndex) const;
	const wchar_t* FixedShipName(int shipIndex) const;
	ShipLevelProfile Level02AsterionProfile() const;
	ShipLevelProfile Level03VesperProfile() const;
	ShipLevelProfile Level04HeliosProfile() const;
	ShipLevelProfile Level05CentralRuinProfile() const;
	void BeginPersonalShipTravel(int destinationShip);
	bool IsInsideSpaceBoundary(const WorldPoint& point) const;
	ScreenPoint WorldToScreen(float x, float y, float height = 0.0f) const;
	std::wstring ObjectiveText() const;
	std::vector<std::wstring> ObjectiveLines() const;
	std::wstring InteractionText() const;
	std::string BuildMonitoringJson() const;
	std::string BuildMonitoringMapJson() const;
	void RebuildMonitoringMapCache();
	void PublishMonitoringState(float deltaSeconds, bool force = false);
	void PrecacheGameplayMeshes();
	Actor* CreateSceneActor(const std::string& name,
		float x,
		float y,
		float height,
		int layer,
		float sortOrder,
		const Actor::RenderFunction& renderFunction,
		Actor* parent = nullptr);

	void RenderInterior();
	class BuildingRenderer;
	class WorldVisibility;
	std::vector<InteriorPropPlacement> m_VisibleScenery;
	void RenderSpace();
	void RenderDestination();
	void RenderFirstLevel();
	void RenderInterface();
	void RenderGameplayMinimap();
	void RenderGroundDirectionArrows();
	void RenderSpaceMinimap();
	void DrawCharacter(const WorldPoint& point,
		float r,
		float g,
		float b,
		bool enemy,
		const WorldPoint& facingDirection,
		bool moving,
		bool dead = false,
		float attackPhase = 0.0f);
	void DrawNeutralNpc(const NeutralNpc& npc);
	class NpcRenderer;
	void DrawLevelSurvivor(const LevelSurvivor& survivor, size_t survivorIndex);
	void DrawFlightControlConsole(float x, float y, bool powered, bool infected);
	void CreateInteriorPropActors(const std::vector<InteriorPropPlacement>& props);
	void CreatePersonalShipInteriorActors(const WorldPoint& dockPosition);
	void DrawAsteroid(const Asteroid& asteroid);

	PrototypeRenderer* m_Renderer;
	LocalMonitoringServer* m_MonitoringServer;
	float m_MonitoringPublishTimer;
	unsigned int m_MonitoringSequence;
	unsigned int m_MonitoringMapRevision;
	std::string m_MonitoringMapJson;
	double m_EnemyAiTimeMs;
	double m_SurvivorAiTimeMs;
	double m_ProjectileCollisionTimeMs;
	double m_MonitoringJsonTimeMs;
	unsigned int m_MonitoringPayloadBytes;
	GameMode m_Mode;
	QuestStage m_Quest;
	bool m_Paused;
	bool m_CoreRecovered;
	bool m_NoctisSystemsOnline;
	bool m_ErebusSystemsOnline;
	int m_TutorialRecordOrder[3];
	std::wstring m_EntryObjective;
	float m_EntryObjectiveUntil = 0.0f;
	void ShowEntryObjective();
	void ReadFieldRecord(StoryDocument& document, const wchar_t* const* records);
	bool m_SignalChecked;
	bool m_MedicalDroneUsed;
	bool m_Keys[256];
	bool m_KeyPressed[256];
	bool m_SpecialKeys[512];
	bool m_MousePressed;
	int m_MouseX;
	int m_MouseY;

	WorldPoint m_Player;
	WorldPoint m_LastMoveDirection;
	float m_PlayerHealth;
	float m_PlayerHitFlashUntil = 0.0f;
	float m_PlayerDeathTimer;
	float m_AttackCooldown;
	float m_AttackFlash;
	bool m_LastPlayerShotCharged;
	float m_DodgeCooldown;
	float m_DodgeTimer;
	float m_DamageCooldown;
	float m_TotalTime;
	bool m_PlayerMoving;
	std::vector<Obstacle> m_Obstacles;
	std::vector<Obstacle> m_NoctisUnpoweredBuildingCollisions;
	std::vector<Obstacle> m_NoctisPoweredBuildingCollisions;
	struct VoidGatheringRules
	{
		int requiredCount = 0;
		float gatheringRadius = 0.0f;
		float patrolDetectionRadius = 0.0f;
	};
	VoidGatheringRules m_LevelVoidGatheringRules;
	struct VoidPopulationLimits
	{
		int shared = 48;
		int quadruped = 0;
		int ranged = 0;
		int heavy = 0;

		static VoidPopulationLimits PerKind(int quadruped, int ranged, int heavy)
		{
			return {0, quadruped, ranged, heavy, true};
		}

		int& SlotsFor(VoidKind kind)
		{
			if (!perKind)
				return shared;
			switch (kind)
			{
				case VoidKind::Heavy: return heavy;
				case VoidKind::Ranged: return ranged;
				default: return quadruped;
			}
		}
		bool perKind = false;
	};
	VoidPopulationLimits m_LevelVoidPopulationLimits;
	Obstacle m_HeavyVoidFootprint{};
	std::vector<InteriorPropPlacement> m_LevelInteriorProps;
	std::vector<Enemy> m_Enemies;
	struct VoidPortal
	{
		VoidPortal(WorldPoint position, int size, float timer,
			const ModelLibrary& models, bool invulnerable = false);
		int MaxHealth() const { return size * 16; }
		const char* MeshName() const;
		float MeshScale() const;
		WorldPoint GroundHalfExtents() const { return {hitHalfWidth, hitHalfHeight}; }
		bool IsHitBy(const WorldPoint& start, const WorldPoint& end) const;
		static void UpdateAll(Game& game, float deltaSeconds, bool advancedComposition);
		static void DispatchAssault(Game& game, float deltaSeconds);
		void Damage(int amount, float now);

		WorldPoint position;
		int size;
		int health;
		bool invulnerable;
		float timer;
		float healthBarUntil = 0.0f;
		float hitFlashUntil = 0.0f;
		float rebuildRemaining = 0.0f;
		unsigned int spawnWaves = 0;
		int clusterId = -1;
		int defenseEntrance = -1;

	  private:
		float hitHalfWidth;
		float hitHalfHeight;
	};
	std::vector<VoidPortal> m_VoidPortals;
	size_t m_NextVoidPortal = 0;
	float m_VoidAssaultInterval = 30.0f;
	float m_VoidAssaultClusterRatio = 0.25f;
	float m_VoidAssaultTimer = 0.0f;
	std::vector<NeutralNpc> m_NeutralNpcs;
	std::vector<LevelSurvivor> m_TutorialSurvivors;
	std::vector<Projectile> m_Projectiles;
	std::vector<ExperienceOrb> m_ExperienceOrbs;
	float m_ReloadTimer;
	bool m_LevelWeaponCollected;
	int m_AmmoInMagazine;
	int m_ShotsFired;
	static constexpr int StatPointsPerLevel = 3;
	int ExperienceRequiredForNextLevel() const;
	int m_PlayerLevel;
	int m_Experience;
	int m_ExperienceToNextLevel;
	int m_StatPoints;
	int m_Firepower;
	int m_Agility;
	int m_Vitality;
	float m_PlayerMaxHealth;
	float m_LevelUpFlash;
	std::vector<int> m_FirstLevelTiles;
	std::vector<MapVisualTile> m_FirstLevelFloorVisuals;
	std::vector<WorldPoint> m_FirstLevelWallVisuals;
	std::vector<StoryDocument> m_StoryDocuments;
	static constexpr int ErebusRecordCount = 7;
	static constexpr int AsterionRecordCount = 4;
	std::vector<LevelSurvivor> m_LevelSurvivors;
	struct GroundState
	{
		bool visited = false;
		int size = 0;
		size_t nextPortal = 0;
		float assaultTimer = 0.0f;
		float assaultClusterRatio = 0.25f;
		VoidGatheringRules gathering;
		VoidPopulationLimits populationLimits;
		std::vector<int> tiles;
		std::vector<InteriorPropPlacement> props;
		std::vector<Enemy> enemies;
		std::vector<VoidPortal> portals;
		std::vector<LevelSurvivor> survivors;
		std::vector<StoryDocument> documents;
	};
	GroundState m_GroundStates[6];
	bool PurificationComplete() const
	{
		return m_CampaignGround[2].complete;
	}
	static void PurifyRegion(std::vector<Enemy>& enemies, std::vector<VoidPortal>& portals);
	void PlacePortalRemains();
	WorldPoint BoardingPosition() const;
	int DepartureDestination() const;
	void CompleteCampaign();
	static void PrepareLiberatedRegion(int ship, std::vector<LevelSurvivor>& survivors,
		std::vector<StoryDocument>& documents);
	int NearbyPostwarSpeaker() const;
	bool m_AsterionWitnessHeard = false;
	bool m_AsterionRouteComplete = false;
	struct ErebusReinforcementSite
	{
		WorldPoint positions[2];
	};
	std::vector<ErebusReinforcementSite> m_ErebusReinforcementSites;
	float m_ErebusReinforcementTimer = 0.0f;
	int m_ErebusReinforcementsDeployed = 0;
	int m_ErebusHostileReinforcementsDeployed = 0;
	int m_ErebusReinforcementRoll = 0;
	static constexpr int ErebusEngineCount = 12;
	WorldPoint m_LevelEnginePositions[ErebusEngineCount];
	bool m_LevelEngineActive[ErebusEngineCount];
	WorldPoint m_LevelControlPosition;
	int m_FirstLevelSize;
	unsigned int m_LevelSeed;
	ModelLibrary m_ModelLibrary;
	SceneGraph m_SceneGraph;

	WorldPoint m_ShipPosition;
	WorldPoint m_PreviousShipPosition;
	WorldPoint m_ShipVelocity;
	float m_ShipAngle;
	float m_ShipHealth;
	float m_ShipImpactFlash;
	float m_TransitionTimer;
	std::vector<Asteroid> m_Asteroids;
	unsigned int m_AsteroidSpawnCounter;
	int m_CurrentShip;
	int m_TravelDestinationShip;
	std::wstring m_Message;
	float m_MessageTimer;
	std::wstring m_Dialogue;
	WorldPoint m_DialogueSpeakerPosition;
	float m_DialogueTimer;
};
