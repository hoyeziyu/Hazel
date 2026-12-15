#include "Hazel/Core/Core.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Asset/AssimpMeshImporter.h"
#include "Hazel/Asset/AssetSerializer.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace {

	struct MeshImportEntry
	{
		const char* SourceName;
		const char* MeshBaseName;
		uint64_t MeshSourceHandle;
		uint64_t StaticMeshHandle;
	};

	const MeshImportEntry kEntries[] =
	{
		{ "Bridge.gltf", "Bridge", 17402389245123987301ull, 18402389245123987302ull },
		{ "SpikeTile.gltf", "SpikeTile", 17402389245123987303ull, 18402389245123987304ull },
		{ "Goal.gltf", "GoalLd51", 17402389245123987305ull, 18402389245123987306ull },
		{ "PressurePlate.gltf", "PressurePlate", 17402389245123987307ull, 18402389245123987308ull },
		{ "Axe.gltf", "Axe", 17402389245123987309ull, 18402389245123987310ull },
		{ "GrassTile.gltf", "GrassTileLd51", 17402389245123987311ull, 18402389245123987312ull },
		{ "LavaTile.gltf", "LavaTileLd51", 17402389245123987313ull, 18402389245123987314ull },
		{ "LavaTile_Deadly.gltf", "LavaTileDeadly", 17402389245123987315ull, 18402389245123987316ull },
		{ "Ocean.gltf", "OceanLd51", 17402389245123987317ull, 18402389245123987318ull },
		{ "Ocean_Deadly.gltf", "OceanDeadlyLd51", 17402389245123987319ull, 18402389245123987320ull },
		{ "DesertTile.gltf", "DesertTileLd51", 17402389245123987321ull, 18402389245123987322ull },
		{ "Desert_Deadly.gltf", "DesertDeadlyLd51", 17402389245123987323ull, 18402389245123987324ull },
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

		std::cout << entry.MeshBaseName
			<< ": MeshSource=" << entry.MeshSourceHandle
			<< " StaticMesh=" << entry.StaticMeshHandle << std::endl;
		imported++;
	}

	std::cout << "Imported " << imported << " / " << std::size(kEntries) << " LD51 meshes." << std::endl;
	return imported == (int)std::size(kEntries) ? 0 : 1;
}
