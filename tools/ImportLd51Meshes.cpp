#include "Hazel/Core/Core.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Asset/AssimpMeshImporter.h"
#include "Hazel/Asset/AssetSerializer.h"
#include "Hazel/Asset/MaterialAsset.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

#include <glm/glm.hpp>

namespace {

	struct MeshImportEntry
	{
		const char* SourceName;
		const char* MeshBaseName;
		uint64_t MeshSourceHandle;
		uint64_t StaticMeshHandle;
		uint64_t MaterialHandle;
		uint64_t TextureHandle;
		float AlbedoR;
		float AlbedoG;
		float AlbedoB;
	};

	const MeshImportEntry kEntries[] =
	{
		{ "Bridge.gltf", "Bridge", 17402389245123987301ull, 18402389245123987302ull, 16402389245123987601ull, 16402389245123987701ull, 1.0f, 1.0f, 1.0f },
		{ "SpikeTile.gltf", "SpikeTile", 17402389245123987303ull, 18402389245123987304ull, 16402389245123987602ull, 16402389245123987702ull, 1.0f, 1.0f, 1.0f },
		{ "Goal.gltf", "GoalLd51", 17402389245123987305ull, 18402389245123987306ull, 16402389245123987603ull, 16402389245123987703ull, 1.0f, 1.0f, 1.0f },
		{ "PressurePlate.gltf", "PressurePlate", 17402389245123987307ull, 18402389245123987308ull, 16402389245123987604ull, 0ull, 0.35f, 0.55f, 1.0f },
		{ "Axe.gltf", "Axe", 17402389245123987309ull, 18402389245123987310ull, 16402389245123987605ull, 16402389245123987705ull, 1.0f, 1.0f, 1.0f },
		{ "GrassTile.gltf", "GrassTileLd51", 17402389245123987311ull, 18402389245123987312ull, 16402389245123987606ull, 16402389245123987706ull, 1.0f, 1.0f, 1.0f },
		{ "LavaTile.gltf", "LavaTileLd51", 17402389245123987313ull, 18402389245123987314ull, 16402389245123987607ull, 16402389245123987707ull, 1.0f, 1.0f, 1.0f },
		{ "LavaTile_Deadly.gltf", "LavaTileDeadly", 17402389245123987315ull, 18402389245123987316ull, 16402389245123987608ull, 16402389245123987708ull, 1.0f, 1.0f, 1.0f },
		{ "Ocean.gltf", "OceanLd51", 17402389245123987317ull, 18402389245123987318ull, 16402389245123987609ull, 16402389245123987709ull, 1.0f, 1.0f, 1.0f },
		{ "Ocean_Deadly.gltf", "OceanDeadlyLd51", 17402389245123987319ull, 18402389245123987320ull, 16402389245123987610ull, 16402389245123987710ull, 1.0f, 1.0f, 1.0f },
		{ "DesertTile.gltf", "DesertTileLd51", 17402389245123987321ull, 18402389245123987322ull, 16402389245123987611ull, 16402389245123987711ull, 1.0f, 1.0f, 1.0f },
		{ "Desert_Deadly.gltf", "DesertDeadlyLd51", 17402389245123987323ull, 18402389245123987324ull, 16402389245123987612ull, 16402389245123987712ull, 1.0f, 1.0f, 1.0f },
	};

	bool WriteTextFile(const std::filesystem::path& path, const std::string& contents)
	{
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);

		std::ofstream out(path);
		if (!out)
			return false;

		out << contents;
		return true;
	}

	std::string SerializeStaticMeshYaml(uint64_t meshSourceHandle)
	{
		return std::string("Mesh:\n  MeshSource: ") + std::to_string(meshSourceHandle) + "\n  SubmeshIndices: []\n";
	}

	bool NameContains(const std::string& value, const char* token)
	{
		std::string lower = value;
		for (char& c : lower)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return lower.find(token) != std::string::npos;
	}

	bool ImportPlayer(const std::filesystem::path& sourceDir, const std::filesystem::path& outputDir)
	{
		const std::filesystem::path sourcePath = sourceDir / "Player.gltf";
		if (!std::filesystem::exists(sourcePath))
		{
			std::cerr << "Missing source model: " << sourcePath.string() << std::endl;
			return false;
		}

		constexpr uint64_t kMeshSource = 17402389245123987325ull;
		constexpr uint64_t kStaticMesh = 18402389245123987326ull;
		constexpr uint64_t kSkeleton = 17402389245123987327ull;
		constexpr uint64_t kMoveAnim = 17402389245123987328ull;
		constexpr uint64_t kTeleportAnim = 17402389245123987329ull;
		constexpr uint64_t kController = 17402389245123987330ull;

		Hazel::AssimpMeshImporter importer(sourcePath);
		Hazel::Ref<Hazel::MeshSource> meshSource = importer.ImportToMeshSource();
		if (!meshSource || meshSource->GetAnimationCount() == 0 || !meshSource->HasSkeleton())
		{
			std::cerr << "Player.gltf did not import as a rigged mesh." << std::endl;
			return false;
		}

		meshSource->SetSourceModelPath("models/ld51/Player.gltf");

		Hazel::MeshSourceSerializer meshSourceSerializer;
		const std::filesystem::path meshDir = outputDir;
		const std::filesystem::path animDir = outputDir.parent_path() / "animations";
		if (!WriteTextFile(meshDir / "PlayerLd51.hmesh", meshSourceSerializer.SerializeToYAML(meshSource)))
			return false;
		if (!WriteTextFile(meshDir / "PlayerLd51.hsm", SerializeStaticMeshYaml(kMeshSource)))
			return false;

		if (!WriteTextFile(animDir / "PlayerLd51.hskel",
			std::string("Skeleton:\n  MeshSource: ") + std::to_string(kMeshSource) + "\n"))
			return false;

		uint32_t moveIndex = 0;
		uint32_t teleportIndex = meshSource->GetAnimationCount() > 1 ? 1u : 0u;
		for (uint32_t i = 0; i < meshSource->GetAnimationCount(); ++i)
		{
			const Hazel::AnimationClip* clip = meshSource->GetAnimation(i);
			if (!clip)
				continue;
			if (NameContains(clip->GetName(), "move"))
				moveIndex = i;
			if (NameContains(clip->GetName(), "teleport"))
				teleportIndex = i;
			std::cout << "Player clip " << i << ": " << clip->GetName() << std::endl;
		}

		auto writeAnim = [&](const char* fileName, uint64_t handle, uint32_t index, const char* name) {
			std::string yaml = "Animation:\n  AnimationSource: " + std::to_string(kMeshSource)
				+ "\n  SkeletonSource: " + std::to_string(kMeshSource)
				+ "\n  AnimationIndex: " + std::to_string(index)
				+ "\n  AnimationName: " + name + "\n";
			std::cout << fileName << ": Animation=" << handle << " index=" << index << std::endl;
			return WriteTextFile(animDir / fileName, yaml);
		};

		if (!writeAnim("PlayerMove.hanim", kMoveAnim, moveIndex, "Move"))
			return false;
		if (!writeAnim("PlayerTeleport.hanim", kTeleportAnim, teleportIndex, "Teleport"))
			return false;

		std::string controller =
			"AnimationController:\n"
			"  SkeletonAsset: " + std::to_string(kSkeleton) + "\n"
			"  States:\n"
			"    - Name: Move\n"
			"      AnimationAsset: " + std::to_string(kMoveAnim) + "\n"
			"      AnimationIndex: " + std::to_string(moveIndex) + "\n"
			"      Loop: true\n"
			"    - Name: Teleport\n"
			"      AnimationAsset: " + std::to_string(kTeleportAnim) + "\n"
			"      AnimationIndex: " + std::to_string(teleportIndex) + "\n"
			"      Loop: false\n";
		if (!WriteTextFile(animDir / "Player.hanimc", controller))
			return false;

		glm::vec3 minBounds(std::numeric_limits<float>::max());
		glm::vec3 maxBounds(std::numeric_limits<float>::lowest());
		for (const glm::vec3& position : meshSource->GetPositions())
		{
			minBounds = glm::min(minBounds, position);
			maxBounds = glm::max(maxBounds, position);
		}

		std::cout << "PlayerLd51: MeshSource=" << kMeshSource
			<< " StaticMesh=" << kStaticMesh
			<< " Skeleton=" << kSkeleton
			<< " Controller=" << kController
			<< " bones=" << meshSource->GetSkeleton()->GetNumBones()
			<< " animations=" << meshSource->GetAnimationCount()
			<< " boundsMin=(" << minBounds.x << ", " << minBounds.y << ", " << minBounds.z << ")"
			<< " boundsMax=(" << maxBounds.x << ", " << maxBounds.y << ", " << maxBounds.z << ")"
			<< std::endl;
		return true;
	}

} // namespace

int main(int argc, char** argv)
{
	std::filesystem::path sourceDir = argc >= 2 ? argv[1] : "Hazelnut/LD51Project/assets/models/ld51";
	std::filesystem::path outputDir = argc >= 3 ? argv[2] : "Hazelnut/LD51Project/assets/meshes";

	if (!sourceDir.is_absolute())
		sourceDir = std::filesystem::current_path() / sourceDir;
	if (!outputDir.is_absolute())
		outputDir = std::filesystem::current_path() / outputDir;

	Hazel::Log::InitHeadless();

	Hazel::MeshSourceSerializer meshSourceSerializer;

	int imported = 0;
	for (const MeshImportEntry& entry : kEntries)
	{
		const std::filesystem::path sourcePath = sourceDir / entry.SourceName;
		if (!std::filesystem::exists(sourcePath))
		{
			std::cerr << "Missing source model: " << sourcePath.string() << std::endl;
			continue;
		}

		Hazel::AssimpMeshImporter importer(sourcePath);
		Hazel::Ref<Hazel::MeshSource> meshSource = importer.ImportToMeshSource();
		if (!meshSource)
		{
			std::cerr << "Failed to import: " << sourcePath.string() << std::endl;
			continue;
		}

		meshSource->SetSourceModelPath((std::filesystem::path("models/ld51") / entry.SourceName).generic_string());

		const std::filesystem::path meshSourcePath = outputDir / (std::string(entry.MeshBaseName) + ".hmesh");
		const std::filesystem::path staticMeshPath = outputDir / (std::string(entry.MeshBaseName) + ".hsm");

		if (!WriteTextFile(meshSourcePath, meshSourceSerializer.SerializeToYAML(meshSource)))
		{
			std::cerr << "Failed to write: " << meshSourcePath.string() << std::endl;
			continue;
		}

		if (!WriteTextFile(staticMeshPath, SerializeStaticMeshYaml(entry.MeshSourceHandle)))
		{
			std::cerr << "Failed to write: " << staticMeshPath.string() << std::endl;
			continue;
		}

		const std::filesystem::path albedoPath = importer.FindAlbedoTexture();
		const uint64_t albedoHandle = (!albedoPath.empty() && entry.TextureHandle != 0) ? entry.TextureHandle : 0;

		auto material = Hazel::MaterialAsset::Create();
		material->AlbedoColor = { entry.AlbedoR, entry.AlbedoG, entry.AlbedoB };
		material->Roughness = 0.5f;
		material->AlbedoMap = albedoHandle;

		Hazel::MaterialAssetSerializer materialSerializer;
		const std::filesystem::path materialPath = outputDir.parent_path() / "materials" / (std::string(entry.MeshBaseName) + ".hmaterial");
		if (!WriteTextFile(materialPath, materialSerializer.SerializeToYAML(material)))
		{
			std::cerr << "Failed to write: " << materialPath.string() << std::endl;
			continue;
		}

		std::cout << entry.MeshBaseName
			<< ": MeshSource=" << entry.MeshSourceHandle
			<< " StaticMesh=" << entry.StaticMeshHandle
			<< " Material=" << entry.MaterialHandle
			<< " Albedo=" << (albedoPath.empty() ? "(none)" : albedoPath.filename().string())
			<< std::endl;
		imported++;
	}

	const bool playerOk = ImportPlayer(sourceDir, outputDir);
	std::cout << "Imported " << imported << " / " << std::size(kEntries) << " LD51 meshes." << std::endl;
	return (imported == (int)std::size(kEntries) && playerOk) ? 0 : 1;
}
