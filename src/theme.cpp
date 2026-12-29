#include "theme.h"

namespace
{
	bool gDark = true;

	ImVec4 Rgb(int r, int g, int b, int a = 255)
	{
		return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
	}

	const TextEditor::Palette& DarkEditorPalette()
	{
		static const TextEditor::Palette palette = { {
			IM_COL32(212, 212, 212, 255),
			IM_COL32(86, 156, 214, 255),
			IM_COL32(181, 206, 168, 255),
			IM_COL32(206, 145, 120, 255),
			IM_COL32(206, 145, 120, 255),
			IM_COL32(212, 212, 212, 255),
			IM_COL32(197, 134, 192, 255),
			IM_COL32(220, 220, 220, 255),
			IM_COL32(220, 220, 170, 255),
			IM_COL32(181, 206, 168, 255),
			IM_COL32(106, 153, 85, 255),
			IM_COL32(106, 153, 85, 255),
			IM_COL32(30, 30, 30, 255),
			IM_COL32(212, 212, 212, 255),
			IM_COL32(38, 79, 120, 255),
			IM_COL32(244, 71, 71, 150),
			IM_COL32(229, 192, 123, 130),
			IM_COL32(133, 133, 133, 255),
			IM_COL32(255, 255, 255, 9),
			IM_COL32(255, 255, 255, 4),
			IM_COL32(255, 255, 255, 24),
		} };
		return palette;
	}

	const TextEditor::Palette& LightEditorPalette()
	{
		static const TextEditor::Palette palette = { {
			IM_COL32(36, 41, 47, 255),
			IM_COL32(5, 80, 174, 255),
			IM_COL32(9, 134, 88, 255),
			IM_COL32(163, 21, 21, 255),
			IM_COL32(163, 21, 21, 255),
			IM_COL32(36, 41, 47, 255),
			IM_COL32(130, 80, 223, 255),
			IM_COL32(36, 41, 47, 255),
			IM_COL32(10, 108, 116, 255),
			IM_COL32(9, 134, 88, 255),
			IM_COL32(0, 128, 0, 255),
			IM_COL32(0, 128, 0, 255),
			IM_COL32(255, 255, 255, 255),
			IM_COL32(0, 0, 0, 255),
			IM_COL32(173, 214, 255, 255),
			IM_COL32(244, 71, 71, 130),
			IM_COL32(229, 192, 123, 120),
			IM_COL32(122, 130, 140, 255),
			IM_COL32(234, 240, 248, 255),
			IM_COL32(246, 248, 251, 255),
			IM_COL32(208, 215, 222, 200),
		} };
		return palette;
	}
}

namespace Theme
{
	void Apply(bool dark)
	{
		gDark = dark;
		ImGuiStyle& st = ImGui::GetStyle();

		st.WindowPadding = ImVec2(10, 10);
		st.FramePadding = ImVec2(8, 4);
		st.CellPadding = ImVec2(6, 4);
		st.ItemSpacing = ImVec2(8, 6);
		st.ItemInnerSpacing = ImVec2(6, 4);
		st.ScrollbarSize = 12.0f;
		st.GrabMinSize = 10.0f;

		st.WindowRounding = 8.0f;
		st.ChildRounding = 6.0f;
		st.FrameRounding = 4.0f;
		st.PopupRounding = 6.0f;
		st.ScrollbarRounding = 8.0f;
		st.GrabRounding = 4.0f;
		st.TabRounding = 6.0f;
		st.WindowBorderSize = 1.0f;
		st.ChildBorderSize = 1.0f;
		st.PopupBorderSize = 1.0f;
		st.FrameBorderSize = dark ? 0.0f : 1.0f;
		st.TabBorderSize = 0.0f;
		st.TabBarBorderSize = 0.0f;
		st.TabBarOverlineSize = 0.0f;
		st.WindowTitleAlign = ImVec2(0.0f, 0.5f);
		st.DisabledAlpha = 0.45f;
		st.TabCloseButtonMinWidthSelected = -1.0f;
		st.TabCloseButtonMinWidthUnselected = -1.0f;

		ImVec4* c = st.Colors;
		if (dark)
		{
			c[ImGuiCol_Text] = Rgb(223, 223, 223);
			c[ImGuiCol_TextDisabled] = Rgb(135, 135, 140);
			c[ImGuiCol_WindowBg] = Rgb(37, 37, 38);
			c[ImGuiCol_ChildBg] = Rgb(37, 37, 38);
			c[ImGuiCol_PopupBg] = Rgb(37, 37, 38);
			c[ImGuiCol_Border] = Rgb(60, 60, 62);
			c[ImGuiCol_BorderShadow] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_FrameBg] = Rgb(45, 45, 48);
			c[ImGuiCol_FrameBgHovered] = Rgb(56, 56, 60);
			c[ImGuiCol_FrameBgActive] = Rgb(66, 66, 72);
			c[ImGuiCol_TitleBg] = Rgb(45, 45, 48);
			c[ImGuiCol_TitleBgActive] = Rgb(45, 45, 48);
			c[ImGuiCol_TitleBgCollapsed] = Rgb(45, 45, 48);
			c[ImGuiCol_MenuBarBg] = Rgb(45, 45, 48);
			c[ImGuiCol_ScrollbarBg] = Rgb(30, 30, 30);
			c[ImGuiCol_ScrollbarGrab] = Rgb(66, 66, 66);
			c[ImGuiCol_ScrollbarGrabHovered] = Rgb(82, 82, 82);
			c[ImGuiCol_ScrollbarGrabActive] = Rgb(100, 100, 100);
			c[ImGuiCol_CheckMark] = Rgb(79, 193, 255);
			c[ImGuiCol_CheckboxSelectedBg] = Rgb(14, 99, 156);
			c[ImGuiCol_SliderGrab] = Rgb(14, 99, 156);
			c[ImGuiCol_SliderGrabActive] = Rgb(23, 128, 196);
			c[ImGuiCol_Button] = Rgb(58, 58, 62);
			c[ImGuiCol_ButtonHovered] = Rgb(72, 72, 78);
			c[ImGuiCol_ButtonActive] = Rgb(14, 99, 156);
			c[ImGuiCol_Header] = Rgb(42, 77, 105);
			c[ImGuiCol_HeaderHovered] = Rgb(46, 62, 78);
			c[ImGuiCol_HeaderActive] = Rgb(14, 99, 156);
			c[ImGuiCol_Separator] = Rgb(62, 62, 66);
			c[ImGuiCol_SeparatorHovered] = Rgb(14, 99, 156);
			c[ImGuiCol_SeparatorActive] = Rgb(23, 128, 196);
			c[ImGuiCol_ResizeGrip] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_ResizeGripHovered] = Rgb(14, 99, 156);
			c[ImGuiCol_ResizeGripActive] = Rgb(23, 128, 196);
			c[ImGuiCol_InputTextCursor] = Rgb(230, 230, 230);
			c[ImGuiCol_Tab] = Rgb(45, 45, 48);
			c[ImGuiCol_TabHovered] = Rgb(62, 62, 67);
			c[ImGuiCol_TabSelected] = Rgb(30, 30, 30);
			c[ImGuiCol_TabSelectedOverline] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_TabDimmed] = Rgb(45, 45, 48);
			c[ImGuiCol_TabDimmedSelected] = Rgb(30, 30, 30);
			c[ImGuiCol_TabDimmedSelectedOverline] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_PlotLines] = Rgb(156, 156, 156);
			c[ImGuiCol_PlotLinesHovered] = Rgb(255, 110, 89);
			c[ImGuiCol_PlotHistogram] = Rgb(230, 179, 0);
			c[ImGuiCol_PlotHistogramHovered] = Rgb(255, 153, 0);
			c[ImGuiCol_TableHeaderBg] = Rgb(45, 45, 48);
			c[ImGuiCol_TableBorderStrong] = Rgb(62, 62, 66);
			c[ImGuiCol_TableBorderLight] = Rgb(52, 52, 55);
			c[ImGuiCol_TableRowBg] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_TableRowBgAlt] = Rgb(255, 255, 255, 5);
			c[ImGuiCol_TextLink] = Rgb(79, 193, 255);
			c[ImGuiCol_TextSelectedBg] = Rgb(38, 79, 120);
			c[ImGuiCol_TreeLines] = Rgb(80, 80, 84);
			c[ImGuiCol_DragDropTarget] = Rgb(79, 193, 255);
			c[ImGuiCol_DragDropTargetBg] = Rgb(79, 193, 255, 40);
			c[ImGuiCol_UnsavedMarker] = Rgb(230, 230, 230);
			c[ImGuiCol_NavCursor] = Rgb(79, 193, 255);
			c[ImGuiCol_NavWindowingHighlight] = Rgb(255, 255, 255, 180);
			c[ImGuiCol_NavWindowingDimBg] = Rgb(0, 0, 0, 80);
			c[ImGuiCol_ModalWindowDimBg] = Rgb(0, 0, 0, 120);
		}
		else
		{
			c[ImGuiCol_Text] = Rgb(31, 35, 40);
			c[ImGuiCol_TextDisabled] = Rgb(120, 128, 138);
			c[ImGuiCol_WindowBg] = Rgb(243, 243, 243);
			c[ImGuiCol_ChildBg] = Rgb(243, 243, 243);
			c[ImGuiCol_PopupBg] = Rgb(255, 255, 255);
			c[ImGuiCol_Border] = Rgb(205, 205, 205);
			c[ImGuiCol_BorderShadow] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_FrameBg] = Rgb(255, 255, 255);
			c[ImGuiCol_FrameBgHovered] = Rgb(246, 248, 250);
			c[ImGuiCol_FrameBgActive] = Rgb(238, 241, 244);
			c[ImGuiCol_TitleBg] = Rgb(236, 236, 236);
			c[ImGuiCol_TitleBgActive] = Rgb(236, 236, 236);
			c[ImGuiCol_TitleBgCollapsed] = Rgb(236, 236, 236);
			c[ImGuiCol_MenuBarBg] = Rgb(238, 238, 238);
			c[ImGuiCol_ScrollbarBg] = Rgb(243, 243, 243);
			c[ImGuiCol_ScrollbarGrab] = Rgb(193, 193, 193);
			c[ImGuiCol_ScrollbarGrabHovered] = Rgb(168, 168, 168);
			c[ImGuiCol_ScrollbarGrabActive] = Rgb(143, 143, 143);
			c[ImGuiCol_CheckMark] = Rgb(9, 105, 218);
			c[ImGuiCol_CheckboxSelectedBg] = Rgb(9, 105, 218);
			c[ImGuiCol_SliderGrab] = Rgb(9, 105, 218);
			c[ImGuiCol_SliderGrabActive] = Rgb(5, 80, 174);
			c[ImGuiCol_Button] = Rgb(229, 232, 236);
			c[ImGuiCol_ButtonHovered] = Rgb(214, 219, 225);
			c[ImGuiCol_ButtonActive] = Rgb(196, 203, 211);
			c[ImGuiCol_Header] = Rgb(204, 228, 247);
			c[ImGuiCol_HeaderHovered] = Rgb(221, 235, 247);
			c[ImGuiCol_HeaderActive] = Rgb(182, 218, 245);
			c[ImGuiCol_Separator] = Rgb(214, 214, 214);
			c[ImGuiCol_SeparatorHovered] = Rgb(9, 105, 218);
			c[ImGuiCol_SeparatorActive] = Rgb(5, 80, 174);
			c[ImGuiCol_ResizeGrip] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_ResizeGripHovered] = Rgb(9, 105, 218);
			c[ImGuiCol_ResizeGripActive] = Rgb(5, 80, 174);
			c[ImGuiCol_InputTextCursor] = Rgb(31, 35, 40);
			c[ImGuiCol_Tab] = Rgb(229, 229, 229);
			c[ImGuiCol_TabHovered] = Rgb(218, 218, 218);
			c[ImGuiCol_TabSelected] = Rgb(255, 255, 255);
			c[ImGuiCol_TabSelectedOverline] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_TabDimmed] = Rgb(229, 229, 229);
			c[ImGuiCol_TabDimmedSelected] = Rgb(255, 255, 255);
			c[ImGuiCol_TabDimmedSelectedOverline] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_PlotLines] = Rgb(120, 128, 138);
			c[ImGuiCol_PlotLinesHovered] = Rgb(207, 34, 46);
			c[ImGuiCol_PlotHistogram] = Rgb(154, 103, 0);
			c[ImGuiCol_PlotHistogramHovered] = Rgb(191, 135, 0);
			c[ImGuiCol_TableHeaderBg] = Rgb(236, 236, 236);
			c[ImGuiCol_TableBorderStrong] = Rgb(212, 212, 212);
			c[ImGuiCol_TableBorderLight] = Rgb(228, 228, 228);
			c[ImGuiCol_TableRowBg] = Rgb(0, 0, 0, 0);
			c[ImGuiCol_TableRowBgAlt] = Rgb(0, 0, 0, 5);
			c[ImGuiCol_TextLink] = Rgb(9, 105, 218);
			c[ImGuiCol_TextSelectedBg] = Rgb(179, 212, 252);
			c[ImGuiCol_TreeLines] = Rgb(208, 215, 222);
			c[ImGuiCol_DragDropTarget] = Rgb(9, 105, 218);
			c[ImGuiCol_DragDropTargetBg] = Rgb(9, 105, 218, 30);
			c[ImGuiCol_UnsavedMarker] = Rgb(31, 35, 40);
			c[ImGuiCol_NavCursor] = Rgb(9, 105, 218);
			c[ImGuiCol_NavWindowingHighlight] = Rgb(0, 0, 0, 180);
			c[ImGuiCol_NavWindowingDimBg] = Rgb(220, 220, 220, 80);
			c[ImGuiCol_ModalWindowDimBg] = Rgb(0, 0, 0, 60);
		}
	}

	ImU32 EditorBackground()
	{
		return gDark ? IM_COL32(30, 30, 30, 255) : IM_COL32(255, 255, 255, 255);
	}

	ImU32 ChromeBackground()
	{
		return gDark ? IM_COL32(37, 37, 38, 255) : IM_COL32(243, 243, 243, 255);
	}

	ImU32 PanelBackground()
	{
		return gDark ? IM_COL32(43, 43, 45, 255) : IM_COL32(238, 238, 238, 255);
	}

	ImU32 BorderColor()
	{
		return gDark ? IM_COL32(60, 60, 62, 255) : IM_COL32(208, 208, 208, 255);
	}

	ImU32 AccentColor()
	{
		return gDark ? IM_COL32(79, 193, 255, 255) : IM_COL32(9, 105, 218, 255);
	}

	ImU32 FolderColor()
	{
		return gDark ? IM_COL32(220, 182, 122, 255) : IM_COL32(192, 149, 83, 255);
	}

	ImU32 SuccessColor()
	{
		return gDark ? IM_COL32(137, 209, 133, 255) : IM_COL32(26, 127, 55, 255);
	}

	ImU32 ErrorColor()
	{
		return gDark ? IM_COL32(244, 112, 112, 255) : IM_COL32(207, 34, 46, 255);
	}

	const TextEditor::Palette& EditorPalette(bool dark)
	{
		return dark ? DarkEditorPalette() : LightEditorPalette();
	}
}
