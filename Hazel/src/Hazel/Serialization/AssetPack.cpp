#include "hzpch.h"
#include "AssetPack.h"

#include "Hazel/Asset/AssetManager/EditorAssetManager.h"
#include "Hazel/Project/ProjectSerializer.h"
#include "Hazel/Asset/AssetManager.h"
#include "Hazel/Asset/AssetImporter.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Scene/Prefab.h"
#include "Hazel/Scene/Scene.h"
#include "Hazel/Scene/SceneSerializer.h"
#include "Hazel/Asset/StaticMesh.h"
#include "Hazel/Asset/MaterialAsset.h"
#include "Hazel/Asset/SoundConfigAsset.h"
#include "Hazel/Asset/AnimationAsset.h"
#include "Hazel/Asset/AnimationControllerAsset.h"
#include "Hazel/Asset/SkeletonAsset.h"
#include "Hazel/Audio/AudioEngine.h"
#include "Hazel/Core/Application.h"

#include <chrono>
#include <vector>

namespace Hazel {

	AssetPack::AssetPack(const std::filesystem::path& path)
		: m_Path(path)
	{
	}

	Ref<Scene> AssetPack::LoadScene(AssetHandle sceneHandle)
	{
		auto it = m_File.Index.Scenes.find(sceneHandle);
		if (it == m_File.Index.Scenes.end())
			return nullptr;

		FileStreamReader stream(m_Path);
		return AssetImporter::DeserializeSceneFromAssetPack(stream, it->second);
	}

	Ref<Asset> AssetPack::LoadAsset(AssetHandle sceneHandle, AssetHandle assetHandle)
	{
		const AssetPackFile::AssetInfo* assetInfo = nullptr;

		if ((uint64_t)sceneHandle != 0)
		{
			auto it = m_File.Index.Scenes.find(sceneHandle);
			if (it != m_File.Index.Scenes.end())
			{
				auto assetIt = it->second.Assets.find(assetHandle);
				if (assetIt != it->second.Assets.end())
					assetInfo = &assetIt->second;
			}
		}

		if (!assetInfo)
		{
			for (const auto& [handle, sceneInfo] : m_File.Index.Scenes)
			{
				(void)handle;
				auto assetIt = sceneInfo.Assets.find(assetHandle);
				if (assetIt != sceneInfo.Assets.end())
				{
					assetInfo = &assetIt->second;
					break;
				}
			}
		}

		if (!assetInfo)
			return nullptr;

		FileStreamReader stream(m_Path);
		Ref<Asset> asset = AssetImporter::DeserializeFromAssetPack(stream, *assetInfo);
		if (asset)
			asset->Handle = assetHandle;
		return asset;
	}

	bool AssetPack::IsAssetHandleValid(AssetHandle assetHandle) const
	{
		return m_AssetHandleIndex.find(assetHandle) != m_AssetHandleIndex.end();
	}

	AssetType AssetPack::GetAssetType(AssetHandle sceneHandle, AssetHandle assetHandle) const
	{
		if ((uint64_t)sceneHandle != 0)
		{
			auto it = m_File.Index.Scenes.find(sceneHandle);
			if (it != m_File.Index.Scenes.end())
			{
				auto assetIt = it->second.Assets.find(assetHandle);
				if (assetIt != it->second.Assets.end())
					return (AssetType)assetIt->second.Type;
			}
		}

		for (const auto& [handle, sceneInfo] : m_File.Index.Scenes)
		{
			(void)handle;
			auto assetIt = sceneInfo.Assets.find(assetHandle);
			if (assetIt != sceneInfo.Assets.end())
				return (AssetType)assetIt->second.Type;
		}

		return AssetType::None;
	}

	bool AssetPack::RequiresSoundBank() const
	{
		for (const auto& [sceneHandle, sceneInfo] : m_File.Index.Scenes)
		{
			(void)sceneHandle;
			for (const auto& [assetHandle, assetInfo] : sceneInfo.Assets)
			{
				(void)assetHandle;
				if (assetInfo.Type == (uint16_t)AssetType::SoundConfig)
					return true;
			}
		}
		return false;
	}

	bool AssetPack::IsCurrentForActiveProject(const std::filesystem::path& packPath)
	{
		auto project = Project::GetActive();
		if (!project)
			return false;

		std::error_code ec;
		if (!std::filesystem::exists(packPath, ec))
			return false;

		const auto assetDirectory = project->GetAssetDirectory();
		const auto runtimePath = assetDirectory / "Project.hdat";
		if (!std::filesystem::exists(runtimePath, ec))
			return false;

		const auto packTime = std::filesystem::last_write_time(packPath, ec);
		if (ec)
			return false;

		const auto isGenerated = [](const std::filesystem::path& path)
		{
			const auto filename = path.filename().string();
			return filename == "AssetPack.hap"
				|| filename == "Project.hdat"
				|| filename == "SoundBank.hsb"
				|| filename == "AssetRegistry.hzr";
		};

		for (const auto& entry : std::filesystem::recursive_directory_iterator(assetDirectory, ec))
		{
			if (ec)
				return false;
			if (!entry.is_regular_file(ec) || ec)
				continue;
			if (isGenerated(entry.path()))
				continue;

			const auto relative = std::filesystem::relative(entry.path(), assetDirectory, ec);
			if (!ec && !relative.empty())
			{
				const auto first = relative.begin();
				if (first != relative.end() && first->generic_string() == "Scripts")
					continue;
			}

			const auto sourceTime = entry.last_write_time(ec);
			if (ec || sourceTime > packTime)
				return false;
		}

		return true;
	}

	bool AssetPack::CreateFromActiveProject(const std::filesystem::path& outputPath, std::atomic<float>& progress)
	{
		auto project = Project::GetActive();
		if (!project)
			return false;

		AssetImporter::Init();
		progress = 0.0f;

		AssetPackFile assetPackFile;
		const auto now = std::chrono::system_clock::now();
		const auto time = std::chrono::system_clock::to_time_t(now);
		std::tm localTime{};
		localtime_s(&localTime, &time);
		assetPackFile.Header.BuildVersion =
			(uint64_t)(localTime.tm_year + 1900) * 10000000000ULL +
			(uint64_t)(localTime.tm_mon + 1) * 100000000ULL +
			(uint64_t)localTime.tm_mday * 1000000ULL +
			(uint64_t)localTime.tm_hour * 10000ULL +
			(uint64_t)localTime.tm_min * 100ULL +
			(uint64_t)localTime.tm_sec;

		std::unordered_set<AssetHandle> sceneHandles = AssetManager::GetAllAssetsWithType(AssetType::Scene);
		if (sceneHandles.empty())
		{
			HZ_CORE_WARN("No scenes registered for AssetPack build");
			return false;
		}

		float progressIncrement = 0.15f / (float)sceneHandles.size();

		for (AssetHandle sceneHandle : sceneHandles)
		{
			const auto& metadata = project->GetAssetManager()->GetMetadata(sceneHandle);
			Ref<Scene> scene = CreateRef<Scene>();
			SceneSerializer serializer(scene);
			const auto scenePath = project->GetAssetManager()->GetFileSystemPath(metadata);

			if (!serializer.Deserialize(scenePath.string()))
			{
				HZ_CORE_WARN("Failed to deserialize scene for AssetPack: {}", metadata.FilePath.string());
				continue;
			}

			std::unordered_set<AssetHandle> sceneAssetList = scene->GetAssetList();
			// Prefab children are discovered while walking. A single pass never sees the
			// material that those children just added, so albedo textures stay out of the pack.
			std::vector<AssetHandle> pending(sceneAssetList.begin(), sceneAssetList.end());
			for (size_t index = 0; index < pending.size(); ++index)
			{
				const AssetHandle assetHandle = pending[index];
				auto include = [&](AssetHandle handle)
				{
					if ((uint64_t)handle == 0)
						return;
					if (sceneAssetList.insert(handle).second)
						pending.push_back(handle);
				};

				if (AssetManager::GetAssetType(assetHandle) == AssetType::Prefab)
				{
					if (auto prefab = AssetManager::GetAsset<Prefab>(assetHandle))
					{
						for (AssetHandle child : prefab->GetAssetList(true))
							include(child);
					}
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::StaticMesh)
				{
					if (auto staticMesh = AssetManager::GetAsset<StaticMesh>(assetHandle))
						include(staticMesh->GetMeshSource());
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::AnimationController)
				{
					if (auto controller = AssetManager::GetAsset<AnimationControllerAsset>(assetHandle))
					{
						include(controller->GetSkeletonAsset());
						for (const auto& state : controller->GetStates())
							include(state.AnimationAsset);
					}
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::Skeleton)
				{
					if (auto skeleton = AssetManager::GetAsset<SkeletonAsset>(assetHandle))
						include(skeleton->GetMeshSource());
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::Animation)
				{
					if (auto animation = AssetManager::GetAsset<AnimationAsset>(assetHandle))
						include(animation->GetSkeletonSource());
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::Material)
				{
					if (auto material = AssetManager::GetAsset<MaterialAsset>(assetHandle))
						include(material->AlbedoMap);
				}
				else if (AssetManager::GetAssetType(assetHandle) == AssetType::SoundConfig)
				{
					if (auto soundConfig = AssetManager::GetAsset<SoundConfigAsset>(assetHandle))
						include(soundConfig->DataSourceAsset);
				}
			}

			AssetPackFile::SceneInfo& sceneInfo = assetPackFile.Index.Scenes[sceneHandle];
			for (AssetHandle assetHandle : sceneAssetList)
			{
				AssetPackFile::AssetInfo& assetInfo = sceneInfo.Assets[assetHandle];
				assetInfo.Type = (uint16_t)AssetManager::GetAssetType(assetHandle);
			}

			progress.store(progress.load() + progressIncrement);
			Application::PumpEvents();
		}

		if (assetPackFile.Index.Scenes.empty())
			return false;

		ProjectSerializer runtimeSerializer(project);
		const auto runtimePath = project->GetAssetDirectory() / "Project.hdat";
		if (!runtimeSerializer.SerializeRuntime(runtimePath))
		{
			HZ_CORE_ERROR("Failed to write runtime project data to {}", runtimePath.string());
			return false;
		}

		const auto soundBankPath = project->GetAssetDirectory() / "SoundBank.hsb";
		if (!AudioEngine::Get().BuildSoundBank(soundBankPath))
			HZ_CORE_WARN("SoundBank build skipped — no SoundConfig assets reference wav files");

		Buffer emptyAppBinary;
		AssetPackSerializer::Serialize(outputPath, assetPackFile, emptyAppBinary, progress);
		return true;
	}

	Ref<AssetPack> AssetPack::Load(const std::filesystem::path& path)
	{
		Ref<AssetPack> assetPack = CreateRef<AssetPack>(path);
		if (!AssetPackSerializer::DeserializeIndex(path, assetPack->m_File))
			return nullptr;

		for (const auto& [sceneHandle, sceneInfo] : assetPack->m_File.Index.Scenes)
		{
			assetPack->m_AssetHandleIndex.insert(sceneHandle);
			for (const auto& [assetHandle, assetInfo] : sceneInfo.Assets)
			{
				(void)assetInfo;
				assetPack->m_AssetHandleIndex.insert(assetHandle);
			}
		}

		return assetPack;
	}

}
