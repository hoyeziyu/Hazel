#include "hzpch.h"
#include "Hazel/Script/ScriptBuilder.h"

#include "Hazel/Core/Log.h"
#include "Hazel/Project/Project.h"

#include <cstdlib>
#include <filesystem>
#include <format>
#include <string>

namespace Hazel {

	std::string ScriptBuilder::FormatBuildCommand(const std::filesystem::path& tsconfig, const std::filesystem::path& outputPath)
	{
		(void)outputPath;
		return std::format("npx --yes -p typescript@5.7.2 tsc -p \"{}\"", tsconfig.generic_string());
	}

	bool ScriptBuilder::BuildScriptAssembly(const Ref<Project>& project)
	{
		if (!project)
		{
			HZ_CORE_ERROR("Cannot build scripts without an active project.");
			return false;
		}

		const auto tsconfig = project->GetAssetDirectory() / "Scripts" / "tsconfig.json";
		if (!std::filesystem::exists(tsconfig))
		{
			HZ_CORE_ERROR("TypeScript project not found: {}", tsconfig.string());
			return false;
		}

		std::error_code ec;
		std::filesystem::create_directories(project->GetScriptModulePath(), ec);

		const std::string command = FormatBuildCommand(tsconfig, project->GetScriptModulePath());
		HZ_CORE_INFO("[Scripting] Compiling TypeScript: {}", tsconfig.filename().string());
		const int result = std::system(command.c_str());
		if (result != 0)
		{
			HZ_CORE_ERROR("[Scripting] tsc failed (exit code {})", result);
			return false;
		}

		HZ_CORE_INFO("[Scripting] Built scripts to {}", project->GetScriptModulePath().string());
		return true;
	}

}
