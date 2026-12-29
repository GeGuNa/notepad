#pragma once

#include "imgui.h"
#include "TextEditor.h"

namespace Theme
{
	void Apply(bool dark);

	ImU32 EditorBackground();
	ImU32 ChromeBackground();
	ImU32 PanelBackground();
	ImU32 BorderColor();
	ImU32 AccentColor();
	ImU32 FolderColor();
	ImU32 SuccessColor();
	ImU32 ErrorColor();

	const TextEditor::Palette& EditorPalette(bool dark);
}
