#include <Hazel.h>
#include <Hazel/Core/EntryPoint.h>
#include "EditorLayer.h"

#include <filesystem>
#include <string>


namespace Hazel {
	class HazelEditor : public Application
	{
	public:
		HazelEditor(int argc, char** argv) : Application("Hazel Editor")
		{
			std::filesystem::path startupProject;
			bool playOnStart = false;
			for (int i = 1; i < argc; ++i)
			{
				const std::string arg = argv[i] ? argv[i] : "";
				if (arg == "--play")
					playOnStart = true;
				else if (arg.size() >= 7 && arg.substr(arg.size() - 7) == ".hzproj")
					startupProject = arg;
			}

			PushLayer(new EditorLayer(startupProject, playOnStart));
		}
		~HazelEditor()
		{
		}
	};
	Application* CreateApplication(int argc, char** argv)
	{
		return new HazelEditor(argc, argv);
	}
}