#include "EditorLayer.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Hazel/Debug/Instrumentor.h"
#include "Hazel/Core/KeyCodes.h"
#include "Hazel/Core/Application.h"
#include "Hazel/Core/Input.h"
#include "Hazel/Core/Log.h"
#include "Hazel/Renderer/Framebuffer.h"
#include "Hazel/Renderer/RenderCommand.h"
#include "Hazel/Renderer/Renderer2D.h"
#include "Hazel/Renderer/SceneRenderer.h"
#include "Hazel/Scene/Components.h"
#include "Hazel/Scene/SceneSerializer.h"
#include "Hazel/Math/Math.h"
#include "Hazel/Project/Project.h"
#include "Hazel/Project/ProjectSerializer.h"
#include "Hazel/Script/ScriptEngine.h"
#include "Hazel/Script/ScriptBuilder.h"
#include "Hazel/Asset/AssetManager.h"
#include "Hazel/Asset/AssetManager/EditorAssetManager.h"
#include "Hazel/Asset/AssetManager/RuntimeAssetManager.h"
#include "Hazel/Audio/AudioEngine.h"
#include "Hazel/Serialization/AssetPack.h"
#include "Hazel/Scene/Prefab.h"
#include "Hazel/ImGui/ImGuiUtilities.h"
#include "Hazel/Utils/PlatformUtils.h"
#include "Hazel/Debug/RuntimeHUD.h"

#include <ImGuizmo.h>
#include <algorithm>
#include <atomic>
#include <fstream>
#include <limits>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace Hazel {

	namespace {

		void WriteDefaultScene(const std::filesystem::path& scenePath, const std::string& sceneName)
		{
			std::filesystem::create_directories(scenePath.parent_path());

			std::ofstream out(scenePath);
			out <<
				"Scene: " << sceneName << "\n"
				"Entities:\n"
				"  - Entity: 1\n"
				"    TagComponent:\n"
				"      Tag: Green Square\n"
				"    TransformComponent:\n"
				"      Translation: [0, 0, 0]\n"
				"      Rotation: [0, 0, 0]\n"
				"      Scale: [1, 1, 1]\n"
				"    SpriteRendererComponent:\n"
				"      Color: [0, 1, 0, 1]\n"
				"  - Entity: 3\n"
				"    TagComponent:\n"
				"      Tag: Cube\n"
				"    TransformComponent:\n"
				"      Translation: [0, 0.5, 0]\n"
				"      Rotation: [0, 0, 0]\n"
				"      Scale: [1, 1, 1]\n"
				"    MeshRendererComponent:\n"
				"      Color: [0.8, 0.3, 0.2, 1]\n"
				"      Visible: true\n"
				"  - Entity: 4\n"
				"    TagComponent:\n"
				"      Tag: Camera Entity\n"
				"    TransformComponent:\n"
				"      Translation: [0, 0, 0]\n"
				"      Rotation: [0, 0, 0]\n"
				"      Scale: [1, 1, 1]\n"
				"    CameraComponent:\n"
				"      Camera:\n"
				"        ProjectionType: 1\n"
				"        PerspectiveFOV: 45\n"
				"        PerspectiveNear: 0.01\n"
				"        PerspectiveFar: 1000\n"
				"        OrthographicSize: 10\n"
				"        OrthographicNear: -1\n"
				"        OrthographicFar: 1\n"
				"      Primary: true\n"
				"      FixedAspectRatio: false\n";
		}

		void DrawSceneTextComponentLabels(Scene* scene, const glm::mat4& viewProjection, ImDrawList* drawList,
			const ImVec2& imageMin, float viewportWidth, float viewportHeight)
		{
			if (!scene)
				return;

			scene->GetRegistry().view<TransformComponent, TextComponent>().each([&](entt::entity, TransformComponent& transform, TextComponent& text) {
				if (text.Text.empty())
					return;

				glm::vec3 position = transform.Translation + glm::vec3(0.0f, text.OffsetY, 0.0f);
				glm::vec4 clip = viewProjection * glm::vec4(position, 1.0f);
				if (clip.w <= 0.0f)
					return;

				glm::vec3 ndc = glm::vec3(clip) / clip.w;
				if (ndc.x < -1.0f || ndc.x > 1.0f || ndc.y < -1.0f || ndc.y > 1.0f || ndc.z < -1.0f || ndc.z > 1.0f)
					return;

				const float screenX = imageMin.x + (ndc.x * 0.5f + 0.5f) * viewportWidth;
				const float screenY = imageMin.y + (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportHeight;
				const ImVec2 textPos(screenX, screenY);
				const auto& c = text.Color;
				ImU32 textColor = IM_COL32(
					(int)(c.r * 255.0f),
					(int)(c.g * 255.0f),
					(int)(c.b * 255.0f),
					(int)(c.a * 255.0f));
				drawList->AddText(ImVec2(textPos.x + 1.0f, textPos.y + 1.0f), IM_COL32(0, 0, 0, 200), text.Text.c_str());
				drawList->AddText(textPos, textColor, text.Text.c_str());
			});
		}

		bool ProjectWorldToViewport(const glm::mat4& viewProjection, const glm::vec3& world, const ImVec2& imageMin, float viewportWidth, float viewportHeight, ImVec2& out)
		{
			const glm::vec4 clip = viewProjection * glm::vec4(world, 1.0f);
			if (clip.w <= 0.0f)
				return false;

			const glm::vec3 ndc = glm::vec3(clip) / clip.w;
			out.x = imageMin.x + (ndc.x * 0.5f + 0.5f) * viewportWidth;
			out.y = imageMin.y + (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportHeight;
			return ndc.z >= -1.0f && ndc.z <= 1.0f;
		}

		void DrawCameraAndAudioMarkers(Scene* scene, Entity selected, const glm::mat4& viewProjection, ImDrawList* drawList, const ImVec2& imageMin, float viewportWidth, float viewportHeight)
		{
			if (!scene)
				return;

			auto drawEdge = [&](const glm::vec3& a, const glm::vec3& b, ImU32 color)
			{
				ImVec2 sa, sb;
				if (!ProjectWorldToViewport(viewProjection, a, imageMin, viewportWidth, viewportHeight, sa))
					return;
				if (!ProjectWorldToViewport(viewProjection, b, imageMin, viewportWidth, viewportHeight, sb))
					return;
				drawList->AddLine(sa, sb, color, 1.5f);
			};

			scene->GetRegistry().view<TransformComponent, CameraComponent>().each([&](entt::entity entityID, TransformComponent& transform, CameraComponent& cameraComponent)
			{
				Entity entity{ entityID, scene };
				const bool isSelected = selected == entity;
				const glm::mat4 world = transform.GetTransform();
				const glm::mat4 inverseProjection = glm::inverse(cameraComponent.Camera.GetProjection());

				glm::vec3 nearCorners[4];
				glm::vec3 farCorners[4];
				const float ndc[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
				for (int i = 0; i < 4; i++)
				{
					glm::vec4 nearPoint = inverseProjection * glm::vec4(ndc[i][0], ndc[i][1], -1.0f, 1.0f);
					glm::vec4 farPoint = inverseProjection * glm::vec4(ndc[i][0], ndc[i][1], 1.0f, 1.0f);
					nearPoint /= nearPoint.w;
					farPoint /= farPoint.w;
					nearCorners[i] = glm::vec3(nearPoint);
					farCorners[i] = glm::vec3(farPoint);
				}

				glm::vec3 nearCenter(0.0f);
				glm::vec3 farCenter(0.0f);
				for (int i = 0; i < 4; i++)
				{
					nearCenter += nearCorners[i];
					farCenter += farCorners[i];
				}
				nearCenter *= 0.25f;
				farCenter *= 0.25f;
				const float depth = glm::length(farCenter - nearCenter);
				if (depth > 6.0f)
				{
					const float scale = 6.0f / depth;
					for (int i = 0; i < 4; i++)
						farCorners[i] = nearCorners[i] + (farCorners[i] - nearCorners[i]) * scale;
				}

				for (int i = 0; i < 4; i++)
				{
					nearCorners[i] = glm::vec3(world * glm::vec4(nearCorners[i], 1.0f));
					farCorners[i] = glm::vec3(world * glm::vec4(farCorners[i], 1.0f));
				}

				const ImU32 color = isSelected ? IM_COL32(255, 210, 70, 255) : IM_COL32(190, 170, 80, 180);
				for (int i = 0; i < 4; i++)
				{
					const int next = (i + 1) % 4;
					drawEdge(nearCorners[i], nearCorners[next], color);
					drawEdge(farCorners[i], farCorners[next], color);
					drawEdge(nearCorners[i], farCorners[i], color);
				}

				ImVec2 label;
				if (ProjectWorldToViewport(viewProjection, transform.Translation, imageMin, viewportWidth, viewportHeight, label) && entity.HasComponent<TagComponent>())
				{
					const char* name = entity.GetComponent<TagComponent>().Tag.c_str();
					drawList->AddText(ImVec2(label.x + 1.0f, label.y + 1.0f), IM_COL32(0, 0, 0, 200), name);
					drawList->AddText(label, color, name);
				}
			});

			scene->GetRegistry().view<TransformComponent, AudioComponent>().each([&](entt::entity entityID, TransformComponent& transform, AudioComponent&)
			{
				Entity entity{ entityID, scene };
				ImVec2 screen;
				if (!ProjectWorldToViewport(viewProjection, transform.Translation, imageMin, viewportWidth, viewportHeight, screen))
					return;

				const bool isSelected = selected == entity;
				const ImU32 color = isSelected ? IM_COL32(255, 190, 40, 255) : IM_COL32(220, 150, 40, 220);
				drawList->AddCircleFilled(screen, 7.0f, color);
				drawList->AddCircle(screen, 7.0f, IM_COL32(20, 20, 20, 255));
				if (entity.HasComponent<TagComponent>())
				{
					const char* name = entity.GetComponent<TagComponent>().Tag.c_str();
					drawList->AddText(ImVec2(screen.x + 11.0f, screen.y - 7.0f), IM_COL32(0, 0, 0, 200), name);
					drawList->AddText(ImVec2(screen.x + 10.0f, screen.y - 8.0f), color, name);
				}
			});
		}

	}

	EditorLayer::EditorLayer(const std::filesystem::path& startupProject, bool playOnStart)
		: Layer("EditorLayer"), m_EditorCamera(45.0f, 1280.0f, 720.0f, 0.1f, 1000.0f), m_StartupProject(startupProject), m_PlayOnStart(playOnStart)
	{
	}

	void EditorLayer::ConfigureEditorIni()
	{
		// ImGui only reads io.IniFilename on the first frame. Keep the string alive for the whole process.
		static std::string iniPath;
		wchar_t modulePath[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
		const std::filesystem::path path = std::filesystem::path(modulePath).parent_path() / "imgui.ini";

		std::error_code ec;
		if (std::filesystem::exists(path, ec))
		{
			std::string text;
			{
				std::ifstream in(path);
				text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
			}
			// Older layout docked "ViewPort", which is not the window the editor creates.
			// Close the stream first: on Windows an open ifstream keeps the file locked.
			if (text.find("[Window][ViewPort]") != std::string::npos)
				std::filesystem::remove(path, ec);

			const auto viewportHeader = text.find("[Window][Viewport]");
			if (viewportHeader != std::string::npos)
			{
				const auto nextHeader = text.find("\n[", viewportHeader + 1);
				const auto sizeKey = text.find("Size=", viewportHeader);
				if (sizeKey != std::string::npos && (nextHeader == std::string::npos || sizeKey < nextHeader))
				{
					int width = 0;
					for (const char* cursor = text.c_str() + sizeKey + 5; *cursor >= '0' && *cursor <= '9'; ++cursor)
						width = width * 10 + (*cursor - '0');
					// A saved split once left the viewport about 217px wide beside a huge stats pane.
					if (width > 0 && width < 360)
					{
						HZ_CORE_WARN("Editor layout viewport is {}px wide. Restoring the default dock.", width);
						std::filesystem::remove(path, ec);
					}
				}
			}
		}

		iniPath = path.string();
		ImGui::GetIO().IniFilename = iniPath.c_str();
		HZ_CORE_INFO("Editor layout file: {}", iniPath);
	}

	void EditorLayer::BuildDefaultDockLayout(uint32_t dockspaceId)
	{
		ImGui::DockBuilderRemoveNode(dockspaceId);
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetWindowSize());

		ImGuiID dockMain = dockspaceId;
		ImGuiID dockLeft = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.20f, nullptr, &dockMain);
		const ImGuiID dockRight = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.22f, nullptr, &dockMain);
		const ImGuiID dockBottom = ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.28f, nullptr, &dockMain);
		ImGuiID dockLeftTop = 0;
		const ImGuiID dockLeftBottom = ImGui::DockBuilderSplitNode(dockLeft, ImGuiDir_Down, 0.50f, nullptr, &dockLeftTop);

		ImGui::DockBuilderDockWindow("Scene Hierarchy", dockLeftTop);
		ImGui::DockBuilderDockWindow("Properties", dockLeftBottom);
		ImGui::DockBuilderDockWindow("Viewport", dockMain);
		ImGui::DockBuilderDockWindow("Content Browser", dockBottom);
		ImGui::DockBuilderDockWindow("Project", dockBottom);
		ImGui::DockBuilderDockWindow("Stats", dockRight);
		ImGui::DockBuilderFinish(dockspaceId);
		if (const char* iniFile = ImGui::GetIO().IniFilename)
		{
			ImGui::SaveIniSettingsToDisk(iniFile);
			HZ_CORE_INFO("Saved default editor layout to {} (exists={})", iniFile, std::filesystem::exists(iniFile));
		}
	}

	void EditorLayer::OnAttach()
	{
		HZ_PROFILE_FUNCTION();

		ConfigureEditorIni();

		FramebufferSpecification fbSpec;
		fbSpec.Width = 1280;
		fbSpec.Height = 720;
		fbSpec.Samples = 4;
		m_Framebuffer = Framebuffer::Create(fbSpec);

		m_SceneRenderer = CreateRef<SceneRenderer>();
		m_SceneRenderer->Init();

		m_EditorScene = CreateRef<Scene>();
		m_SceneHierarchyPanel.SetContext(m_EditorScene);

		m_ContentBrowserPanel.SetSceneActivatedCallback([this](const std::filesystem::path& absolutePath)
		{
			LoadScene(absolutePath);
		});

		m_ContentBrowserPanel.SetPrefabActivatedCallback([this](AssetHandle handle)
		{
			if (!m_EditorScene || m_SceneState == SceneState::Play)
				return;

			if (auto prefab = AssetManager::GetAsset<Prefab>(handle))
			{
				m_EditorScene->Instantiate(prefab);
				HZ_CORE_INFO("Instantiated prefab {}", (uint64_t)handle);
			}
		});

		TryOpenStartupProject();
	}

	void EditorLayer::OnDetach()
	{
		HZ_PROFILE_FUNCTION();
		OnSceneStop();
		CloseProject();
	}

	void EditorLayer::OnUpdate(Timestep ts)
	{
		HZ_PROFILE_FUNCTION();

		if (Hazel::FramebufferSpecification spec = m_Framebuffer->GetSpecification();
			m_ViewportSize.x > 0.0f && m_ViewportSize.y > 0.0f &&
			(spec.Width != m_ViewportSize.x || spec.Height != m_ViewportSize.y))
		{
			m_Framebuffer->Resize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
			m_EditorCamera.SetViewportSize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
			m_EditorScene->OnViewportResize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
			if (m_RuntimeScene)
				m_RuntimeScene->OnViewportResize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
		}

		if (m_SceneState == SceneState::Edit)
		{
			m_EditorCamera.SetActive(m_ViewportFocused && m_ViewportHovered);
			m_EditorCamera.OnUpdate(ts);
			m_EditorScene->OnUpdateEditor(ts);
		}
		else if (m_RuntimeScene && (m_ViewportFocused || m_ViewportHovered))
		{
			UpdateRuntimeCameraControls(ts);
		}

		if (m_SceneState == SceneState::Edit)
			CheckScriptAssemblyHotReload();

		Renderer2D::ResetStats();
		{
			HZ_PROFILE_SCOPE("Renderer Prep");
			m_Framebuffer->Bind();
			RenderCommand::SetClearColor({ 0.1f, 0.1f, 0.1f, 1 });
			RenderCommand::Clear();
		}
		{
			if (m_SceneState == SceneState::Edit)
				m_EditorScene->OnRenderEditor(*m_SceneRenderer, m_EditorCamera, m_ShowGrid);
			else if (m_RuntimeScene)
			{
				m_RuntimeScene->OnUpdateRuntime(ts);
				m_RuntimeScene->OnRenderRuntime(*m_SceneRenderer, m_ShowGrid);
			}

			m_Framebuffer->Unbind();
		}
	}

	void EditorLayer::OnImGuiRender()
	{
		HZ_PROFILE_FUNCTION();

		if (ImGui::BeginMainMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				if (ImGui::MenuItem("New Scene", "Ctrl+N"))
					NewScene();
				UI::SetTooltip("Create a new empty scene");

				if (ImGui::MenuItem("Open Scene...", "Ctrl+O"))
					OpenScene();
				UI::SetTooltip("Open a .hazel scene file");

				if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S"))
					SaveSceneAs();
				UI::SetTooltip("Save the current scene to a .hazel file");

				ImGui::Separator();

				if (ImGui::MenuItem("New Project..."))
					CreateProject();
				UI::SetTooltip("Create a new project (.hzproj) with default assets layout");

				if (ImGui::MenuItem("Open Project...", "Ctrl+Shift+O"))
					OpenProject();
				UI::SetTooltip("Open a project and load its Start Scene");

				if (ImGui::MenuItem("Save Project"))
					SaveProject();
				UI::SetTooltip("Save project settings; updates Start Scene if current scene is under assets/");

				if (ImGui::MenuItem("Close Project"))
					CloseProject();
				UI::SetTooltip("Save and close the active project");

				ImGui::Separator();

				if (ImGui::MenuItem("Exit"))
					Application::Get().Close();
				UI::SetTooltip("Close Hazelnut");

				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Build"))
			{
				if (ImGui::MenuItem("Build TypeScript"))
					BuildCSharpScripts();
				UI::SetTooltip("Compile the active project's TypeScript into JavaScript");

				if (ImGui::MenuItem("Reload Scripts"))
					ReloadCSharp();
				UI::SetTooltip("Reload the compiled JavaScript without restarting Hazelnut");

				ImGui::Separator();

				if (ImGui::MenuItem("Build Asset Pack"))
					BuildAssetPack();
				UI::SetTooltip("Bake scenes and dependencies to assets/AssetPack.hap");

				if (ImGui::MenuItem("Build Sound Bank"))
					BuildSoundBank();
				UI::SetTooltip("Package referenced .wav files into assets/SoundBank.hsb");

				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("View"))
			{
				if (ImGui::MenuItem("Show Grid", nullptr, m_ShowGrid))
					m_ShowGrid = !m_ShowGrid;
				UI::SetTooltip("Toggle editor viewport ground grid");

				if (ImGui::MenuItem("Reset Layout"))
					m_ResetDockLayout = true;
				UI::SetTooltip("Restore the default docked panels. Closing the editor writes imgui.ini next to Hazelnut.exe.");

				ImGui::EndMenu();
			}
			ImGui::EndMainMenuBar();
		}

		// Full-screen dock host (panels below dock into MyDockspace)
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);
		ImGui::SetNextWindowViewport(viewport->ID);

		ImGuiWindowFlags dockHostFlags = ImGuiWindowFlags_NoDocking;
		dockHostFlags |= ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
		dockHostFlags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::Begin("DockSpace Demo", nullptr, dockHostFlags);
		ImGui::PopStyleVar(3);

		ImGuiID dockspaceId = ImGui::GetID("MyDockspace");
		// DockSpace() creates an empty node, so the "is there a saved layout?" check has to happen first.
		const bool buildLayout = m_ResetDockLayout || (!m_DockLayoutReady && ImGui::DockBuilderGetNode(dockspaceId) == nullptr);
		ImGui::DockSpace(dockspaceId);
		if (buildLayout)
		{
			BuildDefaultDockLayout(dockspaceId);
			m_ResetDockLayout = false;
		}
		m_DockLayoutReady = true;
		ImGui::End();

		if (auto project = Project::GetActive())
		{
			ImGui::Begin("Project");

			const std::string nameLine = "Name: " + project->GetConfig().Name;
			UI::HoverRow(nameLine.c_str(), "Project display name");

			const std::string rootPath = project->GetConfig().ProjectDirectory.string();
			const std::string rootLine = "Root: " + rootPath;
			UI::HoverRow(rootLine.c_str(), "Project root directory\n%s", rootPath.c_str());

			const std::string assetsPath = project->GetAssetDirectory().string();
			const std::string assetsLine = "Assets: " + assetsPath;
			UI::HoverRow(assetsLine.c_str(), "Asset directory\n%s", assetsPath.c_str());

			const std::string startScenePath = project->GetStartScenePath().string();
			const std::string startSceneLine = "Start Scene: " + project->GetConfig().StartScene;
			UI::HoverRow(startSceneLine.c_str(), "Start scene (relative to assets)\n%s", startScenePath.c_str());

			const std::string registryPath = project->GetAssetRegistryPath().string();
			const std::string registryLine = "Registry: " + registryPath;
			UI::HoverRow(registryLine.c_str(), "Asset registry (.hzr)\n%s", registryPath.c_str());

			const std::string assetCountLine = "Registry Entries: " + std::to_string(AssetManager::GetRegistryEntryCount());
			UI::HoverRow(assetCountLine.c_str(), "Assets registered in AssetRegistry.hzr");

			if (m_ActiveScenePath)
			{
				const std::string openScenePath = m_ActiveScenePath->string();
				const std::string openSceneLine = "Open Scene: " + openScenePath;
				UI::HoverRow(openSceneLine.c_str(), "Currently open scene file\n%s", openScenePath.c_str());
			}

			if (!m_AssetPackStatus.empty())
				UI::HoverRow(m_AssetPackStatus.c_str(), "Last AssetPack build status");

			const std::string stateLine = std::string("State: ") + (m_SceneState == SceneState::Edit ? "Edit" : "Play");
			UI::HoverRow(stateLine.c_str(), m_SceneState == SceneState::Edit ? "Editing the scene" : "Running the baked AssetPack scene");

			ImGui::End();
		}

		m_SceneHierarchyPanel.OnImGuiRender();

		if (Project::GetActive())
			m_ContentBrowserPanel.OnImGuiRender();

		ImGui::Begin("Stats");
		auto stats = Renderer2D::GetStats();
		ImGui::Text("Renderer2D Stats:");
		ImGui::Text("Draw Calls: %d", stats.DrawCalls);
		ImGui::Text("Quads: %d", stats.QuadCount);
		ImGui::Text("Vertices: %d", stats.GetTotalVertexCount());
		ImGui::Text("Indices: %d", stats.GetTotalIndexCount());

		if (m_SceneRenderer)
		{
			const auto& sceneStats = m_SceneRenderer->GetStats();
			ImGui::Separator();
			ImGui::Text("SceneRenderer Stats:");
			ImGui::Text("Draw Calls: %d", sceneStats.DrawCalls);
			ImGui::Text("Triangles: %d", sceneStats.TriangleCount);
		}
		ImGui::End();

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ 0, 0 });
		ImGui::Begin("Viewport");
		m_ViewportFocused = ImGui::IsWindowFocused();
		m_ViewportHovered = ImGui::IsWindowHovered();
		const bool blockEditorEvents = m_SceneState != SceneState::Play && !m_ViewportFocused && !m_ViewportHovered;
		Application::Get().GetImGuiLayer()->BlockEvents(blockEditorEvents);

		UI_GizmoToolbar();
		UI_PlayToolbar();

		ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
		m_ViewportSize = { viewportPanelSize.x, viewportPanelSize.y };

		uint32_t textureID = m_Framebuffer->GetColorAttachmentRendererID();
		ImGui::Image((ImTextureID)(uintptr_t)textureID, ImVec2{ m_ViewportSize.x, m_ViewportSize.y }, ImVec2{ 0, 1 }, ImVec2{ 1, 0 });

		const ImVec2 imageMin = ImGui::GetItemRectMin();
		const ImVec2 imageMax = ImGui::GetItemRectMax();
		const bool imageHovered = ImGui::IsItemHovered();
		const bool altDown = Input::IsKeyPressed(HZ_KEY_LEFT_ALT) || Input::IsKeyPressed(HZ_KEY_RIGHT_ALT);
		if (m_SceneState == SceneState::Edit && imageHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !altDown && !ImGuizmo::IsOver())
			PickViewportEntity(imageMin.x, imageMin.y, imageMax.x, imageMax.y);

		if (m_SceneState == SceneState::Play)
		{
			const auto& hudLines = RuntimeHUD::GetLines();
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			const float viewportWidth = imageMax.x - imageMin.x;
			const float viewportHeight = imageMax.y - imageMin.y;

			float y = imageMin.y + 12.0f;
			for (const std::string& line : hudLines)
			{
				if (line.empty())
					continue;

				const ImVec2 textPos = ImVec2(imageMin.x + 12.0f, y);
				drawList->AddText(ImVec2(textPos.x + 1.0f, textPos.y + 1.0f), IM_COL32(0, 0, 0, 200), line.c_str());
				drawList->AddText(textPos, IM_COL32(255, 255, 255, 255), line.c_str());
				y += 22.0f;
			}

			if (m_RuntimeScene)
			{
				Entity cameraEntity = m_RuntimeScene->GetPrimaryCameraEntity();
				if (cameraEntity)
				{
					const auto& transform = cameraEntity.GetComponent<TransformComponent>();
					const auto& camera = cameraEntity.GetComponent<CameraComponent>().Camera;
					const glm::mat4 viewProjection = camera.GetProjection() * glm::inverse(transform.GetTransform());

					for (const RuntimeHUD::WorldLabelEntry& label : RuntimeHUD::GetWorldLabels())
					{
						if (!label.Active || label.Text.empty())
							continue;

						glm::vec4 clip = viewProjection * glm::vec4(label.Position, 1.0f);
						if (clip.w <= 0.0f)
							continue;

						glm::vec3 ndc = glm::vec3(clip) / clip.w;
						if (ndc.x < -1.0f || ndc.x > 1.0f || ndc.y < -1.0f || ndc.y > 1.0f || ndc.z < -1.0f || ndc.z > 1.0f)
							continue;

						const float screenX = imageMin.x + (ndc.x * 0.5f + 0.5f) * viewportWidth;
						const float screenY = imageMin.y + (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportHeight;
						const ImVec2 textPos(screenX, screenY);
						const auto& c = label.Color;
						ImU32 textColor = IM_COL32(
							(int)(c.r * 255.0f),
							(int)(c.g * 255.0f),
							(int)(c.b * 255.0f),
							(int)(c.a * 255.0f));
						drawList->AddText(ImVec2(textPos.x + 1.0f, textPos.y + 1.0f), IM_COL32(0, 0, 0, 200), label.Text.c_str());
						drawList->AddText(textPos, textColor, label.Text.c_str());
					}
				}
			}
		}
		else if (m_SceneState == SceneState::Edit && m_EditorScene)
		{
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			const float viewportWidth = imageMax.x - imageMin.x;
			const float viewportHeight = imageMax.y - imageMin.y;
			const glm::mat4 viewProjection = m_EditorCamera.GetProjectionMatrix() * m_EditorCamera.GetViewMatrix();
			DrawSceneTextComponentLabels(m_EditorScene.get(), viewProjection, drawList, imageMin, viewportWidth, viewportHeight);
			DrawCameraAndAudioMarkers(m_EditorScene.get(), m_SceneHierarchyPanel.GetSelectedEntity(), viewProjection, drawList, imageMin, viewportWidth, viewportHeight);
		}

		Entity selectedEntity = m_SceneHierarchyPanel.GetSelectedEntity();
		if (m_SceneState == SceneState::Edit && m_GizmoType != -1 && !selectedEntity)
		{
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			const char* hint = "Select an entity in Scene Hierarchy, then use W / E / R";
			drawList->AddText(ImVec2(imageMin.x + 13.0f, imageMin.y + 13.0f), IM_COL32(0, 0, 0, 200), hint);
			drawList->AddText(ImVec2(imageMin.x + 12.0f, imageMin.y + 12.0f), IM_COL32(255, 255, 255, 230), hint);
		}

		if (m_SceneState == SceneState::Edit && selectedEntity && selectedEntity.HasComponent<TextComponent>() && selectedEntity.HasComponent<TransformComponent>())
		{
			auto& text = selectedEntity.GetComponent<TextComponent>();
			auto& transform = selectedEntity.GetComponent<TransformComponent>();
			glm::vec3 anchor = transform.Translation;
			glm::vec3 labelPos = anchor + glm::vec3(0.0f, text.OffsetY, 0.0f);

			ImDrawList* drawList = ImGui::GetWindowDrawList();
			const float viewportWidth = imageMax.x - imageMin.x;
			const float viewportHeight = imageMax.y - imageMin.y;
			const glm::mat4 viewProjection = m_EditorCamera.GetProjectionMatrix() * m_EditorCamera.GetViewMatrix();

			auto projectToScreen = [&](const glm::vec3& worldPos, ImVec2& outScreen) -> bool {
				glm::vec4 clip = viewProjection * glm::vec4(worldPos, 1.0f);
				if (clip.w <= 0.0f)
					return false;

				glm::vec3 ndc = glm::vec3(clip) / clip.w;
				outScreen.x = imageMin.x + (ndc.x * 0.5f + 0.5f) * viewportWidth;
				outScreen.y = imageMin.y + (1.0f - (ndc.y * 0.5f + 0.5f)) * viewportHeight;
				return true;
			};

			ImVec2 anchorScreen{};
			ImVec2 handleScreen{};
			if (projectToScreen(anchor, anchorScreen) && projectToScreen(labelPos, handleScreen))
			{
				drawList->AddLine(anchorScreen, handleScreen, IM_COL32(255, 220, 80, 180), 2.0f);

				const float handleRadius = 7.0f;
				drawList->AddCircleFilled(handleScreen, handleRadius, IM_COL32(255, 220, 80, 255));
				drawList->AddCircle(handleScreen, handleRadius, IM_COL32(20, 20, 20, 255), 0, 1.5f);

				const ImVec2 mouse = ImGui::GetMousePos();
				const float dx = mouse.x - handleScreen.x;
				const float dy = mouse.y - handleScreen.y;
				const float distSq = dx * dx + dy * dy;

				if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && distSq <= (handleRadius + 4.0f) * (handleRadius + 4.0f) && m_ViewportHovered)
					m_TextOffsetDragging = true;

				if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
					m_TextOffsetDragging = false;

				if (m_TextOffsetDragging)
					text.OffsetY -= ImGui::GetIO().MouseDelta.y * 0.02f;
			}
		}

		if (m_SceneState == SceneState::Edit && selectedEntity && m_GizmoType != -1)
		{
			ImGuizmo::SetOrthographic(false);
			ImGuizmo::SetDrawlist();

			ImGuizmo::SetRect(imageMin.x, imageMin.y, imageMax.x - imageMin.x, imageMax.y - imageMin.y);

			glm::mat4 cameraView = m_EditorCamera.GetViewMatrix();
			const glm::mat4& cameraProjection = m_EditorCamera.GetProjectionMatrix();

			auto& tc = selectedEntity.GetComponent<TransformComponent>();
			glm::mat4 transform = tc.GetTransform();

			bool snap = Input::IsKeyPressed(HZ_KEY_LEFT_CONTROL);
			float snapValue = 0.5f;
			if (m_GizmoType == ImGuizmo::ROTATE)
				snapValue = 45.0f;

			float snapValues[3] = { snapValue, snapValue, snapValue };

			ImGuizmo::Manipulate(glm::value_ptr(cameraView), glm::value_ptr(cameraProjection),
				(ImGuizmo::OPERATION)m_GizmoType, ImGuizmo::LOCAL, glm::value_ptr(transform),
				nullptr, snap ? snapValues : nullptr);

			if (ImGuizmo::IsUsing())
			{
				glm::vec3 translation, rotation, scale;
				Math::DecomposeTransform(transform, translation, rotation, scale);

				glm::vec3 deltaRotation = rotation - tc.Rotation;
				tc.Translation = translation;
				tc.Rotation += deltaRotation;
				tc.Scale = scale;
			}
		}

		ImGui::End();
		ImGui::PopStyleVar();
	}

	namespace {

		bool RaycastLocalBox(const glm::vec3& origin, const glm::vec3& direction, const glm::vec3& boxMin, const glm::vec3& boxMax, float& tHit)
		{
			float tMin = 0.0f;
			float tMax = std::numeric_limits<float>::max();
			for (int axis = 0; axis < 3; axis++)
			{
				if (glm::abs(direction[axis]) < 1e-7f)
				{
					if (origin[axis] < boxMin[axis] || origin[axis] > boxMax[axis])
						return false;
					continue;
				}

				const float inverse = 1.0f / direction[axis];
				float t1 = (boxMin[axis] - origin[axis]) * inverse;
				float t2 = (boxMax[axis] - origin[axis]) * inverse;
				if (t1 > t2)
					std::swap(t1, t2);
				tMin = glm::max(tMin, t1);
				tMax = glm::min(tMax, t2);
				if (tMin > tMax)
					return false;
			}

			if (tMax < 0.0f)
				return false;
			tHit = tMin >= 0.0f ? tMin : tMax;
			return true;
		}

		bool RaycastTransformedBox(const glm::mat4& transform, const glm::vec3& rayOrigin, const glm::vec3& rayDirection, const glm::vec3& halfExtents, float& distance)
		{
			if (glm::abs(glm::determinant(transform)) < 1e-6f)
				return false;

			const glm::mat4 inverse = glm::inverse(transform);
			const glm::vec3 localOrigin = glm::vec3(inverse * glm::vec4(rayOrigin, 1.0f));
			const glm::vec3 localDirection = glm::vec3(inverse * glm::vec4(rayDirection, 0.0f));
			float t = 0.0f;
			if (!RaycastLocalBox(localOrigin, localDirection, -halfExtents, halfExtents, t))
				return false;

			const glm::vec3 worldHit = glm::vec3(transform * glm::vec4(localOrigin + localDirection * t, 1.0f));
			distance = glm::length(worldHit - rayOrigin);
			return true;
		}

	}

	void EditorLayer::PickViewportEntity(float minX, float minY, float maxX, float maxY)
	{
		if (!m_EditorScene)
			return;

		const float width = maxX - minX;
		const float height = maxY - minY;
		if (width <= 1.0f || height <= 1.0f)
			return;

		const ImVec2 mouse = ImGui::GetMousePos();
		const float mouseX = ((mouse.x - minX) / width) * 2.0f - 1.0f;
		const float mouseY = 1.0f - ((mouse.y - minY) / height) * 2.0f;

		const glm::mat4 inverseProjection = glm::inverse(m_EditorCamera.GetProjectionMatrix());
		const glm::mat4 inverseView = glm::inverse(m_EditorCamera.GetViewMatrix());
		glm::vec4 eye = inverseProjection * glm::vec4(mouseX, mouseY, -1.0f, 1.0f);
		eye = glm::vec4(eye.x, eye.y, -1.0f, 0.0f);
		const glm::vec3 rayDirection = glm::normalize(glm::vec3(inverseView * eye));
		const glm::vec3 rayOrigin = glm::vec3(inverseView[3]);

		Entity closestSprite;
		Entity closestMesh;
		Entity closestMarker;
		float spriteDistance = std::numeric_limits<float>::max();
		float meshDistance = std::numeric_limits<float>::max();
		float markerDistance = std::numeric_limits<float>::max();

		auto consider = [&](Entity entity, const glm::mat4& transform, const glm::vec3& halfExtents, Entity& closest, float& closestDistance)
		{
			float distance = 0.0f;
			if (!RaycastTransformedBox(transform, rayOrigin, rayDirection, halfExtents, distance))
				return;
			if (distance < closestDistance)
			{
				closestDistance = distance;
				closest = entity;
			}
		};

		auto& registry = m_EditorScene->GetRegistry();
		auto sprites = registry.view<TransformComponent, SpriteRendererComponent>();
		for (auto entityID : sprites)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			consider(entity, entity.GetComponent<TransformComponent>().GetTransform(), { 0.5f, 0.5f, 0.05f }, closestSprite, spriteDistance);
		}

		auto staticMeshes = registry.view<TransformComponent, StaticMeshComponent>();
		for (auto entityID : staticMeshes)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			if (!entity.GetComponent<StaticMeshComponent>().Visible)
				continue;
			consider(entity, entity.GetComponent<TransformComponent>().GetTransform(), { 0.5f, 0.5f, 0.5f }, closestMesh, meshDistance);
		}

		auto meshes = registry.view<TransformComponent, MeshRendererComponent>();
		for (auto entityID : meshes)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			if (!entity.GetComponent<MeshRendererComponent>().Visible)
				continue;
			consider(entity, entity.GetComponent<TransformComponent>().GetTransform(), { 0.5f, 0.5f, 0.5f }, closestMesh, meshDistance);
		}

		auto cameras = registry.view<TransformComponent, CameraComponent>();
		for (auto entityID : cameras)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			consider(entity, entity.GetComponent<TransformComponent>().GetTransform(), { 0.45f, 0.45f, 0.45f }, closestMarker, markerDistance);
		}

		auto audioSources = registry.view<TransformComponent, AudioComponent>();
		for (auto entityID : audioSources)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			consider(entity, entity.GetComponent<TransformComponent>().GetTransform(), { 0.45f, 0.45f, 0.45f }, closestMarker, markerDistance);
		}

		// 精灵盖在网格上。相机和音源只在没有点到精灵时，用它们自己的小盒子参与选择。
		Entity chosen;
		if (closestSprite)
			chosen = closestSprite;
		else if (closestMarker && (!closestMesh || markerDistance < meshDistance))
			chosen = closestMarker;
		else
			chosen = closestMesh;

		if (chosen && chosen.HasComponent<AudioComponent>())
			PreviewAudioComponent(chosen.GetComponent<AudioComponent>());
		m_SceneHierarchyPanel.SetSelectedEntity(chosen);
	}

	void EditorLayer::EnsureGizmoSelection()
	{
		if (m_SceneState != SceneState::Edit || !m_EditorScene)
			return;
		if (m_SceneHierarchyPanel.GetSelectedEntity())
			return;

		Entity fallback;
		auto view = m_EditorScene->GetRegistry().view<TransformComponent>();
		for (auto entityID : view)
		{
			Entity entity{ entityID, m_EditorScene.get() };
			if (entity.HasComponent<TagComponent>() && entity.GetComponent<TagComponent>().Tag == "Cube")
			{
				m_SceneHierarchyPanel.SetSelectedEntity(entity);
				return;
			}
			if (!fallback && (entity.HasComponent<StaticMeshComponent>() || entity.HasComponent<SpriteRendererComponent>() || entity.HasComponent<MeshRendererComponent>()))
				fallback = entity;
		}
		if (fallback)
			m_SceneHierarchyPanel.SetSelectedEntity(fallback);
	}

	void EditorLayer::UI_GizmoToolbar()
	{
		if (m_SceneState != SceneState::Edit)
			return;

		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{ 6, 6 });
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 8, 4 });

		if (ImGui::RadioButton("Q", m_GizmoType == -1))
			m_GizmoType = -1;
		UI::SetTooltip("Select (Q)");

		ImGui::SameLine();
		if (ImGui::RadioButton("W", m_GizmoType == ImGuizmo::TRANSLATE))
		{
			m_GizmoType = ImGuizmo::TRANSLATE;
			EnsureGizmoSelection();
		}
		UI::SetTooltip("Translate (W)");

		ImGui::SameLine();
		if (ImGui::RadioButton("E", m_GizmoType == ImGuizmo::ROTATE))
		{
			m_GizmoType = ImGuizmo::ROTATE;
			EnsureGizmoSelection();
		}
		UI::SetTooltip("Rotate (E)");

		ImGui::SameLine();
		if (ImGui::RadioButton("R", m_GizmoType == ImGuizmo::SCALE))
		{
			m_GizmoType = ImGuizmo::SCALE;
			EnsureGizmoSelection();
		}
		UI::SetTooltip("Scale (R)");

		ImGui::PopStyleVar(2);
	}

	void EditorLayer::UI_PlayToolbar()
	{
		if (m_SceneState == SceneState::Edit)
			ImGui::SameLine();

		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{ 12, 4 });

		const bool isPlaying = m_SceneState == SceneState::Play;
		if (isPlaying)
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{ 0.8f, 0.2f, 0.2f, 1.0f });

		if (ImGui::Button(isPlaying ? "Stop" : "Play"))
		{
			if (isPlaying)
				OnSceneStop();
			else
				OnScenePlay();
		}

		if (isPlaying)
			ImGui::PopStyleColor();

		UI::SetTooltip(isPlaying ? "Stop (Alt+P)" : "Play (Alt+P)");
		ImGui::PopStyleVar();
	}

	void EditorLayer::OnScenePlay()
	{
		if (m_SceneState == SceneState::Play)
			return;

		auto project = Project::GetActive();
		if (!project)
		{
			HZ_CORE_ERROR("Cannot enter Play mode without an active project.");
			return;
		}

		if (m_ActiveScenePath && m_EditorScene)
		{
			SceneSerializer serializer(m_EditorScene);
			serializer.Serialize(m_ActiveScenePath->string());
		}

		const auto outputPath = project->GetAssetDirectory() / "AssetPack.hap";
		std::atomic<float> progress = 0.0f;
		if (!AssetPack::CreateFromActiveProject(outputPath, progress))
		{
			HZ_CORE_ERROR("Play aborted: AssetPack build failed.");
			return;
		}

		auto pack = AssetPack::Load(outputPath);
		if (!pack)
		{
			HZ_CORE_ERROR("Play aborted: failed to load AssetPack.");
			return;
		}

		const AssetHandle sceneHandle = ResolveActiveSceneHandle();
		if ((uint64_t)sceneHandle == 0)
		{
			HZ_CORE_ERROR("Play aborted: active scene is not registered in the asset registry.");
			return;
		}

		Project::SetActiveRuntime(project, pack);

		const auto soundBankPath = project->GetAssetDirectory() / "SoundBank.hsb";
		if (pack->RequiresSoundBank())
		{
			if (!std::filesystem::exists(soundBankPath) || !AudioEngine::Get().LoadSoundBank(soundBankPath))
			{
				HZ_CORE_ERROR("Play aborted: SoundBank required but missing or invalid at {}", soundBankPath.string());
				Project::SetActive(project);
				return;
			}
		}
		else if (std::filesystem::exists(soundBankPath))
		{
			AudioEngine::Get().LoadSoundBank(soundBankPath);
		}

		auto runtimeAssetManager = Project::GetRuntimeAssetManager();
		if (!runtimeAssetManager)
		{
			HZ_CORE_ERROR("Play aborted: runtime asset manager unavailable.");
			Project::SetActive(project);
			return;
		}

		m_RuntimeScene = runtimeAssetManager->LoadScene(sceneHandle);
		if (!m_RuntimeScene)
		{
			HZ_CORE_ERROR("Play aborted: scene handle {} not found in AssetPack.", (uint64_t)sceneHandle);
			Project::SetActive(project);
			return;
		}

		m_SceneState = SceneState::Play;

		if (m_ViewportSize.x > 0.0f && m_ViewportSize.y > 0.0f)
			m_RuntimeScene->OnViewportResize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);

		ScriptEngine::GetMutable().SetCurrentScene(m_RuntimeScene);
		m_RuntimeScene->OnRuntimeStart();
		Input::SetCursorMode(CursorMode::Locked);
		HZ_CORE_INFO("Entered Play mode (AssetPack)");
	}

	void EditorLayer::OnSceneStop()
	{
		if (m_SceneState != SceneState::Play)
			return;

		Input::SetCursorMode(CursorMode::Normal);
		m_RuntimeScene->OnRuntimeStop();
		ScriptEngine::GetMutable().SetCurrentScene(nullptr);
		m_SceneState = SceneState::Edit;
		m_RuntimeScene = nullptr;

		if (Project::IsRuntimeActive())
		{
			if (auto project = Project::GetActive())
				Project::SetActive(project);
		}

		Project::ReloadScriptEngine();
		SyncScriptStorageAfterReload();
		HZ_CORE_INFO("Stopped Play mode");
	}

	AssetHandle EditorLayer::ResolveActiveSceneHandle() const
	{
		auto project = Project::GetActive();
		if (!project)
			return AssetHandle(0);

		auto assetManager = project->GetAssetManager();
		if (!assetManager)
			return AssetHandle(0);

		if (m_ActiveScenePath)
		{
			std::error_code ec;
			const auto relative = std::filesystem::relative(*m_ActiveScenePath, project->GetAssetDirectory(), ec);
			if (!ec)
			{
				const auto& metadata = assetManager->GetMetadata(relative);
				if (metadata.IsValid())
					return metadata.Handle;
			}
		}

		const auto& metadata = assetManager->GetMetadata(project->GetConfig().StartScene);
		return metadata.IsValid() ? metadata.Handle : AssetHandle(0);
	}

	void EditorLayer::UpdateRuntimeCameraControls(Timestep ts)
	{
		if (!m_RuntimeScene)
			return;

		Entity cameraEntity = m_RuntimeScene->GetPrimaryCameraEntity();
		if (!cameraEntity)
			return;

		auto& transform = cameraEntity.GetComponent<TransformComponent>();
		const float speed = 5.0f * ts;

		if (Input::IsKeyPressed(HZ_KEY_A) || Input::IsKeyPressed(HZ_KEY_LEFT))
			transform.Translation.x -= speed;
		if (Input::IsKeyPressed(HZ_KEY_D) || Input::IsKeyPressed(HZ_KEY_RIGHT))
			transform.Translation.x += speed;
		if (Input::IsKeyPressed(HZ_KEY_W) || Input::IsKeyPressed(HZ_KEY_UP))
			transform.Translation.y += speed;
		if (Input::IsKeyPressed(HZ_KEY_S) || Input::IsKeyPressed(HZ_KEY_DOWN))
			transform.Translation.y -= speed;
	}

	void EditorLayer::OnEvent(Event& e)
	{
		if (m_SceneState == SceneState::Edit)
			m_EditorCamera.OnEvent(e);

		EventDispatcher dispatcher(e);
		dispatcher.Dispatch<KeyPressedEvent>(HZ_BIND_EVENT_FN(EditorLayer::OnKeyPressed));
	}

	bool EditorLayer::OnKeyPressed(KeyPressedEvent& e)
	{
		if (e.GetRepeatCount() > 0)
			return false;

		bool control = Input::IsKeyPressed(HZ_KEY_LEFT_CONTROL) || Input::IsKeyPressed(HZ_KEY_RIGHT_CONTROL);
		bool shift = Input::IsKeyPressed(HZ_KEY_LEFT_SHIFT) || Input::IsKeyPressed(HZ_KEY_RIGHT_SHIFT);
		bool alt = Input::IsKeyPressed(HZ_KEY_LEFT_ALT) || Input::IsKeyPressed(HZ_KEY_RIGHT_ALT);

		switch (e.GetKeyCode())
		{
		case HZ_KEY_P:
			if (alt)
			{
				if (m_SceneState == SceneState::Edit)
					OnScenePlay();
				else
					OnSceneStop();
			}
			break;
		case HZ_KEY_N:
			if (control)
				NewScene();
			break;
		case HZ_KEY_O:
			if (control && shift)
				OpenProject();
			else if (control)
				OpenScene();
			break;
		case HZ_KEY_S:
			if (control && shift)
				SaveSceneAs();
			break;
		case HZ_KEY_Q:
			if (m_SceneState == SceneState::Edit && m_ViewportFocused && !ImGuizmo::IsUsing())
				m_GizmoType = -1;
			break;
		case HZ_KEY_W:
			if (m_SceneState == SceneState::Edit && m_ViewportFocused && !ImGuizmo::IsUsing())
			{
				m_GizmoType = ImGuizmo::TRANSLATE;
				EnsureGizmoSelection();
			}
			break;
		case HZ_KEY_E:
			if (m_SceneState == SceneState::Edit && m_ViewportFocused && !ImGuizmo::IsUsing())
			{
				m_GizmoType = ImGuizmo::ROTATE;
				EnsureGizmoSelection();
			}
			break;
		case HZ_KEY_R:
			if (m_SceneState == SceneState::Edit && m_ViewportFocused && !ImGuizmo::IsUsing())
			{
				m_GizmoType = ImGuizmo::SCALE;
				EnsureGizmoSelection();
			}
			break;
		}

		return false;
	}

	void EditorLayer::NewScene()
	{
		OnSceneStop();
		m_EditorScene = CreateRef<Scene>();
		m_EditorScene->OnViewportResize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
		m_SceneHierarchyPanel.SetContext(m_EditorScene);
		m_ActiveScenePath.reset();
	}

	bool EditorLayer::LoadScene(const std::filesystem::path& filepath)
	{
		if (!std::filesystem::exists(filepath))
		{
			HZ_CORE_ERROR("Scene file not found: {0}", filepath.string());
			return false;
		}

		OnSceneStop();
		m_EditorScene = CreateRef<Scene>();
		m_EditorScene->OnViewportResize((uint32_t)m_ViewportSize.x, (uint32_t)m_ViewportSize.y);
		m_SceneHierarchyPanel.SetContext(m_EditorScene);

		SceneSerializer serializer(m_EditorScene);
		if (!serializer.Deserialize(filepath.string()))
			return false;

		m_ActiveScenePath = std::filesystem::absolute(filepath);
		return true;
	}

	void EditorLayer::OpenScene()
	{
		if (auto filepath = FileDialogs::OpenFile("Hazel Scene (*.hazel)\0*.hazel\0"))
			LoadScene(*filepath);
	}

	void EditorLayer::SaveSceneAs()
	{
		if (auto filepath = FileDialogs::SaveFile("Hazel Scene (*.hazel)\0*.hazel\0"))
		{
			SceneSerializer serializer(m_EditorScene);
			serializer.Serialize(*filepath);
			m_ActiveScenePath = std::filesystem::absolute(*filepath);
		}
	}

	void EditorLayer::TryOpenStartupProject()
	{
		std::filesystem::path startupProject = m_StartupProject;
		if (startupProject.empty())
			startupProject = Project::GetRuntimeDirectory() / "SampleProject" / "Sample.hzproj";
		else if (!startupProject.is_absolute())
			startupProject = std::filesystem::absolute(startupProject);

		if (!std::filesystem::exists(startupProject))
		{
			HZ_CORE_ERROR("Startup project not found: {}", startupProject.string());
			return;
		}

		OpenProject(startupProject);
		if (m_PlayOnStart)
			OnScenePlay();
	}

	void EditorLayer::CreateProject()
	{
		if (auto filepath = FileDialogs::SaveFile("Hazel Project (*.hzproj)\0*.hzproj\0"))
		{
			const std::filesystem::path projectFile = std::filesystem::absolute(*filepath);
			const std::filesystem::path projectDir = projectFile.parent_path();
			const std::string projectName = projectFile.stem().string();

			std::filesystem::create_directories(projectDir / "assets" / "scenes");
			std::filesystem::create_directories(projectDir / "assets" / "textures");
			std::filesystem::create_directories(projectDir / "assets" / "meshes");
			std::filesystem::create_directories(projectDir / "assets" / "shaders");
			std::filesystem::create_directories(projectDir / "assets" / "fonts");

			const auto startSceneRelative = std::filesystem::path("scenes") / "Main.hazel";
			WriteDefaultScene(projectDir / "assets" / startSceneRelative, "Main");

			auto project = CreateRef<Project>();
			auto& config = project->GetConfig();
			config.Name = projectName;
			config.AssetDirectory = "assets";
			config.StartScene = startSceneRelative.generic_string();
			config.ProjectDirectory = projectDir;
			config.ProjectFilePath = projectFile;

			ProjectSerializer serializer(project);
			serializer.Serialize(projectFile);

			OpenProject(projectFile);
		}
	}

	void EditorLayer::OpenProject()
	{
		if (auto filepath = FileDialogs::OpenFile("Hazel Project (*.hzproj)\0*.hzproj\0"))
			OpenProject(std::filesystem::path(*filepath));
	}

	void EditorLayer::OpenProject(const std::filesystem::path& filepath)
	{
		if (!std::filesystem::exists(filepath))
		{
			HZ_CORE_ERROR("Project file not found: {0}", filepath.string());
			return;
		}

		if (Project::GetActive())
			CloseProject();

		auto project = CreateRef<Project>();
		ProjectSerializer serializer(project);
		if (!serializer.Deserialize(filepath))
			return;

		Project::SetActive(project);
		ScriptBuilder::BuildScriptAssembly(project);
		ScriptEngine::GetMutable().LoadProjectAssembly();
		m_ContentBrowserPanel.OnProjectChanged(project);
		HZ_CORE_INFO("Opened project '{0}'", project->GetConfig().Name);

		const auto startScenePath = project->GetStartScenePath();
		if (!project->GetConfig().StartScene.empty() && std::filesystem::exists(startScenePath))
		{
			if (!LoadScene(startScenePath))
				NewScene();
		}
		else
		{
			HZ_CORE_WARN("Start scene missing, creating empty scene: {0}", startScenePath.string());
			NewScene();
		}
	}

	void EditorLayer::SaveProject()
	{
		auto project = Project::GetActive();
		if (!project)
		{
			HZ_CORE_WARN("No active project to save.");
			return;
		}

		if (m_ActiveScenePath && Project::GetActive())
		{
			const auto& assetDir = project->GetAssetDirectory();
			std::error_code ec;
			const auto relative = std::filesystem::relative(*m_ActiveScenePath, assetDir, ec);
			if (!ec)
				project->GetConfig().StartScene = relative.generic_string();
		}

		ProjectSerializer serializer(project);
		serializer.Serialize(project->GetConfig().ProjectFilePath);
		HZ_CORE_INFO("Saved project '{0}'", project->GetConfig().Name);
	}

	void EditorLayer::BuildCSharpScripts()
	{
		auto project = Project::GetActive();
		if (!project)
		{
			HZ_CORE_WARN("No active project — cannot build TypeScript.");
			return;
		}

		if (ScriptBuilder::BuildScriptAssembly(project))
		{
			ScriptEngine::GetMutable().LoadProjectAssembly();
			SyncScriptStorageAfterReload();
		}
	}

	void EditorLayer::SyncScriptStorageAfterReload()
	{
		if (m_EditorScene)
			m_EditorScene->GetScriptStorage().SynchronizeStorage();
	}

	void EditorLayer::CheckScriptAssemblyHotReload()
	{
		if (!Project::GetActive() || m_SceneState == SceneState::Play)
			return;

		const auto dllPath = Project::GetScriptModuleFilePath();
		if (!std::filesystem::exists(dllPath))
		{
			m_ScriptDllWriteTime.reset();
			return;
		}

		std::error_code ec;
		const auto writeTime = std::filesystem::last_write_time(dllPath, ec);
		if (ec)
			return;

		if (!m_ScriptDllWriteTime.has_value())
		{
			m_ScriptDllWriteTime = writeTime;
			return;
		}

		if (writeTime == m_ScriptDllWriteTime.value())
			return;

		m_ScriptDllWriteTime = writeTime;
		ScriptEngine::GetMutable().LoadProjectAssembly();
		SyncScriptStorageAfterReload();
		HZ_CORE_INFO("[Scripting] Hot-reloaded TypeScript scripts");
	}

	void EditorLayer::ReloadCSharp()
	{
		if (m_SceneState == SceneState::Play)
		{
			HZ_CORE_WARN("Stop Play mode before reloading scripts.");
			return;
		}

		Project::ReloadScriptEngine();
		SyncScriptStorageAfterReload();

		if (Project::GetActive())
		{
			const auto dllPath = Project::GetScriptModuleFilePath();
			if (std::filesystem::exists(dllPath))
			{
				std::error_code ec;
				m_ScriptDllWriteTime = std::filesystem::last_write_time(dllPath, ec);
			}
		}

		HZ_CORE_INFO("Reloaded TypeScript scripts.");
	}

	void EditorLayer::BuildAssetPack()
	{
		auto project = Project::GetActive();
		if (!project)
		{
			m_AssetPackStatus = "AssetPack: no active project";
			HZ_CORE_WARN("Cannot build AssetPack without an active project.");
			return;
		}

		const auto outputPath = project->GetAssetDirectory() / "AssetPack.hap";
		std::atomic<float> progress = 0.0f;
		const bool success = AssetPack::CreateFromActiveProject(outputPath, progress);

		if (success)
		{
			m_AssetPackStatus = "AssetPack: built " + outputPath.filename().string();
			HZ_CORE_INFO("Built AssetPack at {}", outputPath.string());

			const auto soundBankPath = project->GetAssetDirectory() / "SoundBank.hsb";
			if (std::filesystem::exists(soundBankPath))
				HZ_CORE_INFO("SoundBank available at {}", soundBankPath.string());

			if (auto pack = AssetPack::Load(outputPath))
			{
				HZ_CORE_INFO("AssetPack index: {} scenes", pack->GetIndex().Index.Scenes.size());
				Project::SetActiveRuntime(project, pack);
				Project::SetActive(project);
			}
		}
		else
		{
			m_AssetPackStatus = "AssetPack: build failed";
			HZ_CORE_ERROR("Failed to build AssetPack.");
		}
	}

	void EditorLayer::BuildSoundBank()
	{
		auto project = Project::GetActive();
		if (!project)
		{
			HZ_CORE_WARN("Cannot build SoundBank without an active project.");
			return;
		}

		const auto outputPath = project->GetAssetDirectory() / "SoundBank.hsb";
		if (AudioEngine::Get().BuildSoundBank(outputPath))
			HZ_CORE_INFO("Built SoundBank at {}", outputPath.string());
		else
			HZ_CORE_ERROR("Failed to build SoundBank.");
	}

	void EditorLayer::CloseProject()
	{
		if (!Project::GetActive())
			return;

		OnSceneStop();
		SaveProject();
		Project::ClearActive();
		m_ContentBrowserPanel.OnProjectChanged(nullptr);
		NewScene();
		HZ_CORE_INFO("Closed active project.");
	}

}
