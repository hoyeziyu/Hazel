#pragma once

#include "Hazel/Core/Core.h"
#include "Hazel/Project/Project.h"

#include <filesystem>
#include <string>

namespace Hazel {

	class ScriptBuilder
	{
	public:
		static std::string FormatBuildCommand(const std::filesystem::path& tsconfig, const std::filesystem::path& outputPath);
		static bool BuildScriptAssembly(const Ref<Project>& project);
	};

}
