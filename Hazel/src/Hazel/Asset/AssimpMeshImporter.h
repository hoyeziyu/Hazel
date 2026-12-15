#pragma once

#include "Hazel/Asset/MeshSource.h"

#include <filesystem>

namespace Hazel {

	class AssimpMeshImporter
	{
	public:
		explicit AssimpMeshImporter(const std::filesystem::path& path);

		Ref<MeshSource> ImportToMeshSource() const;

		// First on-disk base-color image next to the source model. Empty if the mesh has no external albedo.
		std::filesystem::path FindAlbedoTexture() const;

	private:
		std::filesystem::path m_Path;
	};

}
