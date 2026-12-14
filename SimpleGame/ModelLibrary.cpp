#include "stdafx.h"
#include "ModelLibrary.h"

#include <fstream>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

bool ModelLibrary::Load()
{
	m_Models.clear();
	m_Meshes.clear();
	m_MeshBounds.clear();
	m_StaticMeshCache.clear();

	const char* paths[] = {
		"./Data/Models.txt",
		"./SimpleGame/Data/Models.txt",
		"../../SimpleGame/Data/Models.txt",
	};

	for (int index = 0; index < 3; ++index)
	{
		if (LoadFile(paths[index]))
			break;
	}
	const char* meshPaths[] = {"./Data/RuntimeMeshes.txt",
		"./SimpleGame/Data/RuntimeMeshes.txt",
		"../../SimpleGame/Data/RuntimeMeshes.txt"};
	for (int index = 0; index < 3; ++index)
		if (LoadMeshFile(meshPaths[index]))
			break;
	const char* cityMeshPaths[] = {"./Data/PlanetaryCityMeshes.txt",
		"./SimpleGame/Data/PlanetaryCityMeshes.txt",
		"../../SimpleGame/Data/PlanetaryCityMeshes.txt"};
	for (const char* path : cityMeshPaths)
		if (LoadMeshFile(path))
			break;
	const char* emergencePaths[] = {"./Data/VoidEmergenceMeshes.txt",
		"./SimpleGame/Data/VoidEmergenceMeshes.txt", "../../SimpleGame/Data/VoidEmergenceMeshes.txt"};
	for (const char* path : emergencePaths)
		if (LoadMeshFile(path))
			break;
	const char* elitePaths[] = {"./Data/VoidEliteMeshes.txt",
		"./SimpleGame/Data/VoidEliteMeshes.txt", "../../SimpleGame/Data/VoidEliteMeshes.txt"};
	for (const char* path : elitePaths)
		if (LoadMeshFile(path))
			break;
	const char* motionPaths[] = {"./Data/VoidMotionMeshes.txt",
		"./SimpleGame/Data/VoidMotionMeshes.txt", "../../SimpleGame/Data/VoidMotionMeshes.txt"};
	for (const char* path : motionPaths)
		if (LoadMeshFile(path))
			break;
	const char* finalePaths[] = {"./Data/FinaleMeshes.txt", "./SimpleGame/Data/FinaleMeshes.txt",
		"../../SimpleGame/Data/FinaleMeshes.txt"};
	for (const char* path : finalePaths)
		if (LoadMeshFile(path))
			break;
	return !m_Models.empty() || !m_Meshes.empty();
}

void ModelLibrary::DrawMesh(PrototypeRenderer* renderer,
	const std::string& meshName,
	float x,
	float y,
	float scale,
	float rotation,
	float screenRotation,
	float heightScale,
	float localRotation,
	float localPivotX,
	float localPivotY,
	bool rotateAroundVisualCenter,
	const float* silhouetteColor,
	bool uprightNose,
	float opacity) const
{
	auto mesh = m_Meshes.find(meshName);
	if (mesh == m_Meshes.end())
		return;

	const bool planetaryMesh =
		meshName.compare(0, 5, "CITY_") == 0 || meshName.compare(0, 5, "TREE_") == 0 ||
		meshName.compare(0, 7, "PLANET_") == 0;
	const bool animatedPlanet = meshName.compare(0, 7, "PLANET_") == 0;
	CachedMeshProjection* projection = &m_AnimatedPlanetProjection;
	if (!animatedPlanet)
	{
		auto& projections = m_StaticMeshCache[meshName];
		for (auto cached = projections.begin(); cached != projections.end(); ++cached)
		{
			if (cached->scale == scale && cached->rotation == rotation &&
				cached->screenRotation == screenRotation && cached->heightScale == heightScale &&
				cached->localRotation == localRotation && cached->localPivotX == localPivotX &&
				cached->localPivotY == localPivotY &&
				cached->rotateAroundVisualCenter == rotateAroundVisualCenter &&
				cached->uprightNose == uprightNose)
			{
				if (renderer != nullptr)
					renderer->DrawTriangles(cached->triangles, x, y, silhouetteColor, opacity);
				std::rotate(cached, cached + 1, projections.end());
				return;
			}
		}
		// Bound animated poses per mesh so they cannot evict scenery projections.
		const size_t poseLimit = planetaryMesh ? 32 : 16;
		if (projections.size() >= poseLimit)
		{
			std::rotate(projections.begin(), projections.begin() + 1, projections.end());
		}
		else
		{
			projections.emplace_back();
		}
		projection = &projections.back();
	}
	CachedMeshProjection& cached = *projection;
	cached.scale = scale;
	cached.rotation = rotation;
	cached.screenRotation = screenRotation;
	cached.heightScale = heightScale;
	cached.localRotation = localRotation;
	cached.localPivotX = localPivotX;
	cached.localPivotY = localPivotY;
	cached.rotateAroundVisualCenter = rotateAroundVisualCenter;
	cached.uprightNose = uprightNose;

	const float cosine = std::cos(rotation);
	const float sine = std::sin(rotation);
	const float screenCosine = std::cos(screenRotation);
	const float screenSine = std::sin(screenRotation);
	const float localCosine = std::cos(localRotation);
	const float localSine = std::sin(localRotation);
	const bool cullBackFaces = planetaryMesh || uprightNose || meshName == "ship_wall_clean";
	auto* renderTriangles = &cached.triangles;
	renderTriangles->clear();
	renderTriangles->reserve(mesh->second.size());
	const float baseX = 0.0f;
	const float baseY = 0.0f;
	const auto uprightBounds = m_MeshBounds.find(meshName);
	const float uprightBase = uprightNose && uprightBounds != m_MeshBounds.end()
		? uprightBounds->second.halfHeight : 0.0f;
	float screenPivotX = 0.0f;
	float screenPivotY = 0.0f;
	if (rotateAroundVisualCenter)
	{
		// Screen-space rotation must use the projected volume center. Rotating
		// around the ground anchor makes tall meshes orbit instead of spin.
		const auto bounds = m_MeshBounds.find(meshName);
		if (bounds != m_MeshBounds.end())
		{
			const float pivotOffsetX = -localPivotX;
			const float pivotOffsetY = -localPivotY;
			const float localCenterX = localPivotX +
				pivotOffsetX * localCosine - pivotOffsetY * localSine;
			const float localCenterY = localPivotY +
				pivotOffsetX * localSine + pivotOffsetY * localCosine;
			const float rotatedCenterX =
				localCenterX * cosine - localCenterY * sine;
			const float rotatedCenterY =
				localCenterX * sine + localCenterY * cosine;
			screenPivotX = (rotatedCenterX - rotatedCenterY) * scale;
			screenPivotY =
				-(rotatedCenterX + rotatedCenterY) * scale * 0.5f +
				(uprightNose ? uprightBase : bounds->second.visualCenterHeight) *
					scale * heightScale;
		}
	}
	// Long roof and façade faces can straddle chimneys and rubble in depth.
	// Split all city buildings before projection so both levels use the same
	// cached painter order, including intact and unpowered buildings.
	std::vector<MeshTriangle> splitFaces;
	const bool cityBuilding = meshName.compare(0, 5, "CITY_") == 0;
	if (cityBuilding)
	{
		splitFaces = mesh->second;
		for (size_t i = 0; i < splitFaces.size();)
		{
			const MeshTriangle triangle = splitFaces[i];
			int edge = -1;
			float longestSquared = 1.0f;
			for (int a = 0; a < 3; ++a)
			{
				const int b = (a + 1) % 3;
				float squared = 0.0f;
				for (int axis = 0; axis < 3; ++axis)
				{
					const float delta = triangle.positions[a * 3 + axis] -
						triangle.positions[b * 3 + axis];
					squared += delta * delta;
				}
				if (squared > longestSquared)
				{
					longestSquared = squared;
					edge = a;
				}
			}
			if (edge < 0)
			{
				++i;
				continue;
			}
			const int a = edge * 3;
			const int b = ((edge + 1) % 3) * 3;
			MeshTriangle other = triangle;
			for (int axis = 0; axis < 3; ++axis)
			{
				const float midpoint = (triangle.positions[a + axis] + triangle.positions[b + axis]) * 0.5f;
				splitFaces[i].positions[b + axis] = midpoint;
				other.positions[a + axis] = midpoint;
			}
			splitFaces.push_back(other);
		}
	}
	for (const MeshTriangle& triangle : (cityBuilding ? splitFaces : mesh->second))
	{
		ColoredTriangle rendered = {};
		float rotatedPositions[9] = {};
		for (int vertex = 0; vertex < 3; ++vertex)
		{
			const float sourceX = triangle.positions[vertex * 3];
			const float meshY = triangle.positions[vertex * 3 + 1];
			const float meshZ = triangle.positions[vertex * 3 + 2];
			// Tip the authored -Y nose into +Z and anchor the tail at ground level.
			const float sourceY = uprightNose ? meshZ : meshY;
			const float localZ = uprightNose ? uprightBase - meshY : meshZ;
			const float pivotOffsetX = sourceX - localPivotX;
			const float pivotOffsetY = sourceY - localPivotY;
			const float localX = localPivotX +
				pivotOffsetX * localCosine - pivotOffsetY * localSine;
			const float localY = localPivotY +
				pivotOffsetX * localSine + pivotOffsetY * localCosine;
			const float rotatedX = localX * cosine - localY * sine;
			const float rotatedY = localX * sine + localY * cosine;
			rotatedPositions[vertex * 3] = rotatedX;
			rotatedPositions[vertex * 3 + 1] = rotatedY;
			rotatedPositions[vertex * 3 + 2] = localZ;
			const float projectedX = (rotatedX - rotatedY) * scale;
			// Match Game::WorldToScreen: increasing world X + Y moves toward the
			// lower half of the isometric plane, while positive height moves upward.
			// The previous positive planar term mirrored every mesh vertically, so
			// diagonal facing appeared opposite to its movement/aim direction.
			const float projectedY =
				-(rotatedX + rotatedY) * scale * 0.5f + localZ * scale * heightScale;
			const float pivotRelativeX = projectedX - screenPivotX;
			const float pivotRelativeY = projectedY - screenPivotY;
			rendered.points[vertex] = {
				baseX + pivotRelativeX * screenCosine - pivotRelativeY * screenSine,
				baseY + pivotRelativeX * screenSine + pivotRelativeY * screenCosine};
			// The planetary view looks down from +X, +Y, +Z. Screen height
			// is not camera depth and can draw far walls over near walls.
			rendered.depth += (planetaryMesh || uprightNose)
				? (rotatedX + rotatedY) * heightScale + localZ
				: rendered.points[vertex].y;
		}
		rendered.depth /= 3.0f;
		if (cullBackFaces)
		{
			const float signedScreenArea =
				(rendered.points[1].x - rendered.points[0].x) *
					(rendered.points[2].y - rendered.points[0].y) -
				(rendered.points[1].y - rendered.points[0].y) *
					(rendered.points[2].x - rendered.points[0].x);
			// The projection axes cross toward the far side of the scene.
			// An outward face toward the viewer therefore has negative area.
			if (signedScreenArea >= -0.0001f)
				continue;
		}
		const float edgeOneX = rotatedPositions[3] - rotatedPositions[0];
		const float edgeOneY = rotatedPositions[4] - rotatedPositions[1];
		const float edgeOneZ = rotatedPositions[5] - rotatedPositions[2];
		const float edgeTwoX = rotatedPositions[6] - rotatedPositions[0];
		const float edgeTwoY = rotatedPositions[7] - rotatedPositions[1];
		const float edgeTwoZ = rotatedPositions[8] - rotatedPositions[2];
		float normalX = edgeOneY * edgeTwoZ - edgeOneZ * edgeTwoY;
		float normalY = edgeOneZ * edgeTwoX - edgeOneX * edgeTwoZ;
		float normalZ = edgeOneX * edgeTwoY - edgeOneY * edgeTwoX;
		const float normalLength =
			std::sqrt(normalX * normalX + normalY * normalY + normalZ * normalZ);
		float light = 0.72f;
		if (normalLength > 0.00001f)
		{
			normalX /= normalLength;
			normalY /= normalLength;
			normalZ /= normalLength;
			const float diffuse = std::max(
				0.0f, normalX * -0.35f + normalY * -0.45f + normalZ * 0.82f);
			light = 0.56f + diffuse * 0.44f;
		}
		rendered.red = std::min(1.0f, triangle.red * light);
		rendered.green = std::min(1.0f, triangle.green * light);
		rendered.blue = std::min(1.0f, triangle.blue * light);
		rendered.alpha = 1.0f;
		renderTriangles->push_back(rendered);
	}
	std::sort(renderTriangles->begin(),
		renderTriangles->end(),
		[](const ColoredTriangle& left, const ColoredTriangle& right) {
			return left.depth < right.depth;
		});

	if (renderer != NULL)
	{
		renderer->DrawTriangles(
			*renderTriangles, x, y, silhouetteColor, opacity);
	}
}

void ModelLibrary::PrecacheMesh(const std::string& meshName,
	float scale,
	float rotation,
	float screenRotation,
	float heightScale,
	float localRotation,
	float localPivotX,
	float localPivotY,
	bool rotateAroundVisualCenter) const
{
	DrawMesh(NULL,
		meshName,
		0.0f,
		0.0f,
		scale,
		rotation,
		screenRotation,
		heightScale,
		localRotation,
		localPivotX,
		localPivotY,
		rotateAroundVisualCenter);
}

bool ModelLibrary::OccludesIsometricPoint(
	const std::string& meshName, float x, float y, float z, float rotation) const
{
	const auto mesh = m_Meshes.find(meshName);
	if (mesh == m_Meshes.end())
		return false;
	// The camera ray advances equally along all three mesh axes.
	const float u = x - y;
	const float v = z - (x + y) * 0.5f;
	const float cosine = std::cos(rotation);
	const float sine = std::sin(rotation);
	auto uOf = [&](const float* p) { return (cosine - sine) * p[0] - (cosine + sine) * p[1]; };
	auto vOf = [&](const float* p) {
		return p[2] - ((cosine + sine) * p[0] + (cosine - sine) * p[1]) * 0.5f;
	};
	for (const MeshTriangle& triangle : mesh->second)
	{
		const float* p = triangle.positions;
		const float au = uOf(p), av = vOf(p);
		const float bu = uOf(p + 3) - au, bv = vOf(p + 3) - av;
		const float cu = uOf(p + 6) - au, cv = vOf(p + 6) - av;
		const float area = bu * cv - bv * cu;
		if (area >= -0.00001f)
			continue;
		const float b = ((u - au) * cv - (v - av) * cu) / area;
		const float c = (bu * (v - av) - bv * (u - au)) / area;
		if (b >= 0.0f && c >= 0.0f && b + c <= 1.0f &&
			p[2] + b * (p[5] - p[2]) + c * (p[8] - p[2]) > z + 0.001f)
			return true;
	}
	return false;
}

float ModelLibrary::GetIsometricMeanRadius(const std::string& meshName, float fallback) const
{
	const auto mesh = m_Meshes.find(meshName);
	if (mesh == m_Meshes.end() || mesh->second.empty())
		return fallback;
	float minX = 1.0e9f, minY = 1.0e9f;
	float maxX = -1.0e9f, maxY = -1.0e9f;
	for (const MeshTriangle& triangle : mesh->second)
	{
		for (int i = 0; i < 9; i += 3)
		{
			const float* p = triangle.positions + i;
			const float x = p[0] - p[1];
			const float y = p[2] - (p[0] + p[1]) * 0.5f;
			minX = std::min(minX, x);
			maxX = std::max(maxX, x);
			minY = std::min(minY, y);
			maxY = std::max(maxY, y);
		}
	}
	return ((maxX - minX) + (maxY - minY)) * 0.25f;
}

float ModelLibrary::GetGroundedMeshHeight(const std::string& meshName, float fallback) const
{
	const auto bounds = m_MeshBounds.find(meshName);
	return bounds == m_MeshBounds.end() ? fallback : bounds->second.visualCenterHeight * 2.0f;
}

bool ModelLibrary::GetMeshHalfExtents(const std::string& meshName,
	float rotation,
	float& halfWidth,
	float& halfHeight) const
{
	const auto bounds = m_MeshBounds.find(meshName);
	if (bounds == m_MeshBounds.end())
		return false;

	const float absoluteCosine = std::fabs(std::cos(rotation));
	const float absoluteSine = std::fabs(std::sin(rotation));
	halfWidth = bounds->second.halfWidth * absoluteCosine +
		bounds->second.halfHeight * absoluteSine;
	halfHeight = bounds->second.halfWidth * absoluteSine +
		bounds->second.halfHeight * absoluteCosine;
	return true;
}

bool ModelLibrary::IsLoaded() const
{
	return !m_Models.empty() || !m_Meshes.empty();
}

void ModelLibrary::Draw(
	PrototypeRenderer* renderer, const std::string& modelName, float x, float y, float scale) const
{
	std::unordered_map<std::string, std::vector<ModelPrimitive>>::const_iterator model =
		m_Models.find(modelName);

	if (model == m_Models.end())
		return;

	for (size_t index = 0; index < model->second.size(); ++index)
	{
		const ModelPrimitive& primitive = model->second[index];
		float drawX = x + primitive.offsetX * scale;
		float drawY = y + primitive.offsetY * scale;
		float width = primitive.width * scale;
		float height = primitive.height * scale;

		if (primitive.type == ModelRect)
		{
			renderer->DrawRect(drawX,
				drawY,
				width,
				height,
				primitive.red,
				primitive.green,
				primitive.blue,
				primitive.alpha);
		}
		else if (primitive.type == ModelDiamond)
		{
			renderer->DrawDiamond(drawX,
				drawY,
				width,
				height,
				primitive.red,
				primitive.green,
				primitive.blue,
				primitive.alpha);
		}
		else
		{
			renderer->DrawEllipse(drawX,
				drawY,
				width,
				height,
				primitive.red,
				primitive.green,
				primitive.blue,
				primitive.alpha);
		}
	}
}

bool ModelLibrary::LoadFile(const char* path)
{
	std::ifstream file(path);
	if (!file.is_open())
		return false;

	std::string currentModel;
	std::string line;

	while (std::getline(file, line))
	{
		if (line.empty() || line[0] == '#')
			continue;

		std::istringstream stream(line);
		std::string command;
		stream >> command;

		if (command == "model")
		{
			stream >> currentModel;
			m_Models[currentModel] = std::vector<ModelPrimitive>();
			continue;
		}

		if (currentModel.empty())
			continue;

		ModelPrimitive primitive = {};
		if (command == "rect")
			primitive.type = ModelRect;
		else if (command == "diamond")
			primitive.type = ModelDiamond;
		else if (command == "ellipse")
			primitive.type = ModelEllipse;
		else
			continue;

		if (stream >> primitive.offsetX >> primitive.offsetY >> primitive.width >>
			primitive.height >> primitive.red >> primitive.green >> primitive.blue >>
			primitive.alpha)
		{
			m_Models[currentModel].push_back(primitive);
		}
	}

	return !m_Models.empty();
}

bool ModelLibrary::LoadMeshFile(const char* path)
{
	std::ifstream file(path);
	if (!file.is_open())
		return false;
	decltype(m_Meshes) loadedMeshes;
	std::string currentMesh;
	std::string line;
	while (std::getline(file, line))
	{
		if (line.empty() || line[0] == '#')
			continue;
		std::istringstream stream(line);
		std::string command;
		stream >> command;
		if (command == "mesh")
		{
			stream >> currentMesh;
			loadedMeshes[currentMesh] = std::vector<MeshTriangle>();
			continue;
		}
		if (command != "tri" || currentMesh.empty())
			continue;
		MeshTriangle triangle = {};
		bool valid = true;
		for (int value = 0; value < 9; ++value)
			valid = valid && static_cast<bool>(stream >> triangle.positions[value]);
		valid = valid && static_cast<bool>(stream >> triangle.red >> triangle.green >> triangle.blue);
		if (valid)
		{
			if (currentMesh.compare(0, 28, "replacement_tutorial_record_") == 0 ||
				currentMesh == "replacement_document_read" ||
				currentMesh == "replacement_document_unread")
			{
				// Lay the authored vertical display face-up before grounding the mesh.
				for (int vertex = 0; vertex < 9; vertex += 3)
				{
					const float y = triangle.positions[vertex + 1];
					triangle.positions[vertex + 1] = triangle.positions[vertex + 2];
					triangle.positions[vertex + 2] = -y;
				}
			}
			loadedMeshes[currentMesh].push_back(triangle);
		}
	}
	bool loadedAnyMesh = false;
	for (auto& meshEntry : loadedMeshes)
	{
		if (meshEntry.second.empty())
			continue;
		const bool preserveModelOrigin = meshEntry.first == "void_claw_left" ||
			meshEntry.first == "void_claw_right" || meshEntry.first.rfind("void_run_", 0) == 0 ||
			meshEntry.first.rfind("VOID_Quillcaster", 0) == 0 ||
			meshEntry.first.rfind("VOID_Shellbreaker", 0) == 0 ||
			meshEntry.first.rfind("VOID_Queen_", 0) == 0;
		float minimumX = 1.0e9f;
		float maximumX = -1.0e9f;
		float minimumY = 1.0e9f;
		float maximumY = -1.0e9f;
		float minimumZ = 1.0e9f;
		float maximumZ = -1.0e9f;
		for (const MeshTriangle& triangle : meshEntry.second)
		{
			for (int vertex = 0; vertex < 3; ++vertex)
			{
				minimumX = std::min(minimumX, triangle.positions[vertex * 3]);
				maximumX = std::max(maximumX, triangle.positions[vertex * 3]);
				minimumY = std::min(minimumY, triangle.positions[vertex * 3 + 1]);
				maximumY = std::max(maximumY, triangle.positions[vertex * 3 + 1]);
				minimumZ = std::min(minimumZ, triangle.positions[vertex * 3 + 2]);
				maximumZ = std::max(maximumZ, triangle.positions[vertex * 3 + 2]);
			}
		}
		const bool preserveGroundPivot = preserveModelOrigin ||
			meshEntry.first.compare(0, 5, "TREE_") == 0;
		const bool centerPlanet = meshEntry.first.compare(0, 7, "PLANET_") == 0;
		const float centerX = preserveGroundPivot ? 0.0f : (minimumX + maximumX) * 0.5f;
		const float centerY = preserveGroundPivot ? 0.0f : (minimumY + maximumY) * 0.5f;
		const float middleZ = (minimumZ + maximumZ) * 0.5f;
		// Orbital bodies rotate and draw around their center, not a ground contact.
		const float originZ = preserveModelOrigin ? 0.0f : (centerPlanet ? middleZ : minimumZ);
		m_MeshBounds[meshEntry.first] = {
			std::max(std::fabs(minimumX - centerX), std::fabs(maximumX - centerX)),
			std::max(std::fabs(minimumY - centerY), std::fabs(maximumY - centerY)),
			middleZ - originZ};
		for (MeshTriangle& triangle : meshEntry.second)
		{
			for (int vertex = 0; vertex < 3; ++vertex)
			{
				triangle.positions[vertex * 3] -= centerX;
				triangle.positions[vertex * 3 + 1] -= centerY;
				triangle.positions[vertex * 3 + 2] -= originZ;
			}
		}
		m_Meshes[meshEntry.first] = std::move(meshEntry.second);
		loadedAnyMesh = true;
	}
	const auto soldier = m_Meshes.find("humanoid_soldier");
	if (soldier != m_Meshes.end() && m_Meshes.count("humanoid_soldier_prone") == 0)
	{
		// Bake a 90-degree fall about the local X axis and rest the body on the deck.
		std::vector<MeshTriangle> prone = soldier->second;
		float minimumHeight = prone.front().positions[1];
		for (const MeshTriangle& triangle : prone)
			for (int vertex = 0; vertex < 3; ++vertex)
				minimumHeight = std::min(minimumHeight, triangle.positions[vertex * 3 + 1]);
		for (MeshTriangle& triangle : prone)
		{
			for (int vertex = 0; vertex < 3; ++vertex)
			{
				float* position = triangle.positions + vertex * 3;
				const float height = position[1] - minimumHeight;
				position[1] = -position[2];
				position[2] = height;
			}
		}
		m_Meshes.emplace("humanoid_soldier_prone", std::move(prone));
	}
	return loadedAnyMesh;
}
