#include "raylib.h"
#include "rlImGui.h"
#include "imgui.h"
#include "imgui_internal.h"

#include "app.h"
#include "fonts.h"

#include <filesystem>
#include <initializer_list>
#include <string>

ImFont* gUIFont = nullptr;
ImFont* gMonoFont = nullptr;

namespace
{
	ImFont* LoadFirstFont(ImGuiIO& io, std::initializer_list<const char*> paths, float size)
	{
		for (const char* path : paths)
		{
			std::error_code ec;
			if (std::filesystem::exists(path, ec))
			{
				ImFont* font = io.Fonts->AddFontFromFileTTF(path, size);
				if (font != nullptr)
					return font;
			}
		}
		return nullptr;
	}

	void LoadFonts()
	{
		ImGuiIO& io = ImGui::GetIO();
		gMonoFont = LoadFirstFont(io, {
			"/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
			"/usr/share/fonts/TTF/DejaVuSansMono.ttf",
			"/usr/share/fonts/truetype/liberation2/LiberationMono-Regular.ttf",
			"/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf"
		}, 18.0f);
		gUIFont = LoadFirstFont(io, {
			"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
			"/usr/share/fonts/TTF/DejaVuSans.ttf",
			"/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf"
		}, 16.0f);
		if (gUIFont == nullptr)
			gUIFont = io.Fonts->AddFontDefault();
		if (gMonoFont == nullptr)
			gMonoFont = gUIFont;
		io.FontDefault = gUIFont;
	}
}

int main(int argc, char** argv)
{
	SetTraceLogLevel(LOG_WARNING);
	SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
	InitWindow(1280, 800, "Notepadd");
	if (!IsWindowReady())
		return 1;
	SetWindowMinSize(860, 540);
	SetExitKey(KEY_NULL);
	SetTargetFPS(60);

	rlImGuiSetLoadFontsCallback(LoadFonts);
	rlImGuiSetup(true);

	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.IniFilename = nullptr;
	if (GImGui != nullptr)
	{
		GImGui->ConfigNavWindowingKeyNext = 0;
		GImGui->ConfigNavWindowingKeyPrev = 0;
	}

	App app;
	if (argc > 1)
	{
		for (int i = 1; i < argc; ++i)
		{
			if (i == 1)
				app.OpenInitial(argv[i]);
			else
				app.OpenDropped(argv[i]);
		}
	}
	else
	{
		app.RestoreSession();
	}

	while (!app.ShouldQuit())
	{
		if (WindowShouldClose())
			app.RequestExit();
		if (IsFileDropped())
		{
			FilePathList dropped = LoadDroppedFiles();
			for (unsigned int i = 0; i < dropped.count; ++i)
				app.OpenDropped(dropped.paths[i]);
			UnloadDroppedFiles(dropped);
		}
		app.HandleWindow();

		BeginDrawing();
		ClearBackground(BLACK);
		rlImGuiBegin();
		app.Render();
		rlImGuiEnd();
		EndDrawing();
	}

	rlImGuiShutdown();
	CloseWindow();
	return 0;
}
