#include "hzpch.h"
#include "Hazel/Script/ScriptBuilder.h"

#include "Hazel/Core/Log.h"

#include "Hazel/Project/Project.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <string>

namespace Hazel {

	static bool IsDependencyAssembly(const std::filesystem::path& dll, const std::filesystem::path& csproj)
	{
		const auto extension = dll.extension().string();
		if (extension != ".dll" && extension != ".DLL")
			return false;

		std::string name = dll.filename().string();
		std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		if (name == "coral.managed.dll" || name == "hazel-scriptcore.dll")
			return false;

		const std::string gameAssembly = csproj.stem().string() + ".dll";
		std::string gameLower = gameAssembly;
		std::transform(gameLower.begin(), gameLower.end(), gameLower.begin(), [](unsigned char c) { return (char)std::tolower(c); });
		return name != gameLower;
	}

	static void DeployScriptDependencies(const std::filesystem::path& outputPath, const std::filesystem::path& csproj)
	{
		const auto runtimeDir = Project::GetRuntimeDirectory();
		const std::filesystem::path destinations[] = {
			runtimeDir / "DotNet",
			runtimeDir
		};

		int copied = 0;
		std::error_code ec;
		for (const auto& entry : std::filesystem::directory_iterator(outputPath, ec))
		{
			if (ec || !entry.is_regular_file() || !IsDependencyAssembly(entry.path(), csproj))
				continue;

			for (const auto& destinationDir : destinations)
			{
				if (!std::filesystem::exists(destinationDir))
					continue;

				const auto destination = destinationDir / entry.path().filename();
				std::filesystem::copy_file(entry.path(), destination, std::filesystem::copy_options::overwrite_existing, ec);
				if (!ec)
					++copied;
			}
		}

		if (copied > 0)
			HZ_CORE_INFO("[Scripting] Deployed {} script dependency files next to the runtime", copied);
	}

	std::string ScriptBuilder::FormatBuildCommand(const std::filesystem::path& csproj, const std::filesystem::path& outputPath)
	{
		// generic_string uses forward slashes. A trailing backslash would escape the closing quote on cmd.exe.
		const std::string output = (outputPath / "").generic_string();
		const std::string intermediate = (outputPath / "Intermediates" / "").generic_string();
		return std::format(
			"dotnet build \"{}\" -c Debug --nologo"
			" -p:OutputPath=\"{}\""
			" -p:IntermediateOutputPath=\"{}\"",
			csproj.string(),
			output,
			intermediate);
	}

	bool ScriptBuilder::BuildScriptAssembly(const Ref<Project>& project)
	{
		if (!project)
		{
			HZ_CORE_ERROR("Cannot build scripts without an active project.");
			return false;
		}

		const auto csproj = project->GetScriptProjectPath();
		if (!std::filesystem::exists(csproj))
		{
			HZ_CORE_ERROR("Script project not found: {}", csproj.string());
			return false;
		}

		const auto outputPath = project->GetScriptModulePath();
		std::error_code ec;
		std::filesystem::create_directories(outputPath, ec);
		std::filesystem::create_directories(outputPath / "Intermediates", ec);

		const std::string command = FormatBuildCommand(csproj, outputPath);

		HZ_CORE_INFO("[Scripting] Building game scripts: {}", csproj.filename().string());
		const int result = std::system(command.c_str());
		if (result != 0)
		{
			HZ_CORE_ERROR("[Scripting] dotnet build failed (exit code {})", result);
			return false;
		}

		DeployScriptDependencies(outputPath, csproj);
		HZ_CORE_INFO("[Scripting] Built scripts to {}", outputPath.string());
		return true;
	}

}
