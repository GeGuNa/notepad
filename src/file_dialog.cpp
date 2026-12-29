#include "file_dialog.h"

#include "imgui.h"
#include "extras/IconsFontAwesome6.h"
#include "paths.h"
#include "theme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
	void CopyBuffer(char* buffer, size_t capacity, const std::string& text)
	{
		size_t length = std::min(text.size(), capacity - 1);
		std::memcpy(buffer, text.data(), length);
		buffer[length] = '\0';
	}

	void RightText(ImDrawList* drawList, float rightX, float y, ImU32 color, const std::string& text)
	{
		ImVec2 size = ImGui::CalcTextSize(text.c_str());
		drawList->AddText(ImVec2(rightX - size.x, y), color, text.c_str());
	}
}

void FileDialog::ShowOpen(const std::string& startDir)
{
	mode = Mode::Open;
	active = true;
	popupOpened = false;
	autoFocusName = false;
	overwriteArmed = false;
	selected = -1;
	error.clear();
	nameBuf[0] = '\0';
	std::error_code ec;
	std::string start = startDir;
	if (start.empty() || !fs::is_directory(start, ec))
		start = HomeDir();
	if (!Navigate(start))
		Navigate(HomeDir());
}

void FileDialog::ShowSave(const std::string& startDir, const std::string& defaultName)
{
	mode = Mode::Save;
	active = true;
	popupOpened = false;
	autoFocusName = true;
	overwriteArmed = false;
	selected = -1;
	error.clear();
	std::error_code ec;
	std::string start = startDir;
	if (start.empty() || !fs::is_directory(start, ec))
		start = HomeDir();
	if (!Navigate(start))
		Navigate(HomeDir());
	CopyBuffer(nameBuf, sizeof(nameBuf), defaultName.empty() ? std::string("untitled.txt") : defaultName);
}

bool FileDialog::Navigate(const std::string& rawPath)
{
	std::string input = TrimAscii(rawPath);
	if (input.empty())
	{
		error = "Enter a folder path.";
		return false;
	}
	if (input == "~")
	{
		input = HomeDir();
	}
	else if (input.rfind("~/", 0) == 0)
	{
		input = HomeDir() + input.substr(1);
	}
	std::error_code ec;
	fs::path p(input);
	if (p.is_relative())
		p = fs::path(dir.empty() ? HomeDir() : dir) / p;
	fs::path absolute = fs::absolute(p, ec);
	if (!ec)
		p = absolute;
	fs::path canonical = fs::weakly_canonical(p, ec);
	if (!ec)
		p = canonical;
	else
		p = p.lexically_normal();
	if (!fs::exists(p, ec) || !fs::is_directory(p, ec))
	{
		error = "Folder not found: " + p.string();
		return false;
	}
	std::vector<Entry> found;
	fs::directory_iterator it(p, fs::directory_options::skip_permission_denied, ec);
	if (ec)
	{
		error = "Cannot read folder: " + p.string();
		return false;
	}
	fs::directory_iterator end;
	while (it != end)
	{
		const fs::directory_entry& de = *it;
		std::string name = de.path().filename().string();
		if (!name.empty() && name[0] != '.')
		{
			std::error_code entryError;
			bool isDir = de.is_directory(entryError);
			if (!entryError)
			{
				Entry entry;
				entry.name = name;
				entry.isDir = isDir;
				if (!isDir)
				{
					std::uintmax_t size = de.file_size(entryError);
					if (!entryError)
						entry.size = size;
				}
				auto writeTime = de.last_write_time(entryError);
				if (!entryError)
				{
					auto systemTime = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
						writeTime - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
					std::time_t rawTime = std::chrono::system_clock::to_time_t(systemTime);
					std::tm* local = std::localtime(&rawTime);
					if (local != nullptr)
					{
						char buffer[32];
						std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", local);
						entry.modified = buffer;
					}
				}
				found.push_back(std::move(entry));
			}
		}
		it.increment(ec);
		if (ec)
			break;
	}
	std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) {
		if (a.isDir != b.isDir)
			return a.isDir > b.isDir;
		return LowerAscii(a.name) < LowerAscii(b.name);
	});
	entries = std::move(found);
	dir = p.string();
	CopyBuffer(pathBuf, sizeof(pathBuf), dir);
	selected = -1;
	error.clear();
	overwriteArmed = false;
	return true;
}

bool FileDialog::TryAccept()
{
	std::string name = TrimAscii(nameBuf);
	if (name.empty())
	{
		if (mode == Mode::Open && selected >= 0 && selected < static_cast<int>(entries.size()))
		{
			const Entry& entry = entries[selected];
			if (entry.isDir)
			{
				std::string target = (fs::path(dir) / entry.name).string();
				Navigate(target);
				return false;
			}
			name = entry.name;
			CopyBuffer(nameBuf, sizeof(nameBuf), name);
		}
		else
		{
			error = mode == Mode::Save ? "Enter a file name." : "Select a file to open.";
			overwriteArmed = false;
			return false;
		}
	}
	std::error_code ec;
	fs::path candidatePath(name);
	if (candidatePath.is_relative())
		candidatePath = fs::path(dir) / candidatePath;
	candidatePath = candidatePath.lexically_normal();
	bool exists = fs::exists(candidatePath, ec);
	bool isDir = exists && fs::is_directory(candidatePath, ec);
	if (isDir)
	{
		if (mode == Mode::Open)
		{
			overwriteArmed = false;
			Navigate(candidatePath.string());
		}
		else
		{
			error = "That path is a folder.";
			overwriteArmed = false;
		}
		return false;
	}
	if (mode == Mode::Open)
	{
		if (!exists)
		{
			error = "File not found: " + candidatePath.string();
			overwriteArmed = false;
			return false;
		}
		confirmPath = candidatePath.string();
		return true;
	}
	if (exists && !overwriteArmed)
	{
		overwriteArmed = true;
		error = "File already exists. Click Save again to overwrite it.";
		return false;
	}
	confirmPath = candidatePath.string();
	return true;
}

bool FileDialog::Draw(std::string& outPath)
{
	if (!active)
	{
		popupOpened = false;
		return false;
	}
	const char* popupTitle = mode == Mode::Open ? "Open File###FileDialog" : "Save File As###FileDialog";
	if (!popupOpened)
	{
		ImGui::OpenPopup(popupTitle);
		popupOpened = true;
	}
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	float width = std::min(940.0f, std::max(640.0f, viewport->WorkSize.x - 80.0f));
	float height = std::min(640.0f, std::max(460.0f, viewport->WorkSize.y - 80.0f));
	width = std::min(width, viewport->WorkSize.x * 0.94f);
	height = std::min(height, viewport->WorkSize.y * 0.94f);
	ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

	bool confirmed = false;
	if (ImGui::BeginPopupModal(popupTitle, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		bool wantClose = false;
		std::string pendingNavigate;
		float buttonSide = ImGui::GetFrameHeight();

		bool atRoot = fs::path(dir).parent_path() == fs::path(dir);
		ImGui::BeginDisabled(atRoot);
		if (ImGui::Button(ICON_FA_ARROW_UP, ImVec2(buttonSide, buttonSide)))
			pendingNavigate = ParentDir(dir);
		ImGui::EndDisabled();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Parent folder");
		ImGui::SameLine();
		if (ImGui::Button(ICON_FA_HOUSE, ImVec2(buttonSide, buttonSide)))
			pendingNavigate = HomeDir();
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Home folder");
		ImGui::SameLine();
		if (ImGui::Button(ICON_FA_ROTATE, ImVec2(buttonSide, buttonSide)))
			pendingNavigate = dir;
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Refresh");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (ImGui::InputTextWithHint("##path", "Folder path", pathBuf, sizeof(pathBuf), ImGuiInputTextFlags_EnterReturnsTrue))
			pendingNavigate = pathBuf;

		if (!pendingNavigate.empty())
		{
			Navigate(pendingNavigate);
			if (mode == Mode::Open)
				nameBuf[0] = '\0';
		}

		ImGui::Spacing();

		float lineHeight = ImGui::GetTextLineHeight();
		float messageHeight = lineHeight * 2.0f + 4.0f;
		float reserve = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y + messageHeight + ImGui::GetStyle().ItemSpacing.y + 30.0f + 10.0f;
		float listHeight = ImGui::GetContentRegionAvail().y - reserve;
		if (listHeight < 140.0f)
			listHeight = 140.0f;

		ImGui::BeginChild("##places", ImVec2(168.0f, listHeight), ImGuiChildFlags_Borders);
		ImGui::TextDisabled("Places");
		ImGui::Spacing();
		struct Place
		{
			const char* label;
			const char* icon;
			std::string path;
		};
		std::vector<Place> places;
		places.push_back({ "Home", ICON_FA_HOUSE, HomeDir() });
		std::string home = HomeDir();
		std::error_code placeError;
		const char* extraNames[] = { "Desktop", "Documents", "Downloads" };
		const char* extraIcons[] = { ICON_FA_DESKTOP, ICON_FA_FILE_LINES, ICON_FA_DOWNLOAD };
		for (int i = 0; i < 3; ++i)
		{
			std::string candidate = (fs::path(home) / extraNames[i]).string();
			if (fs::is_directory(candidate, placeError))
				places.push_back({ extraNames[i], extraIcons[i], candidate });
		}
		places.push_back({ "Root", ICON_FA_HARD_DRIVE, "/" });
		for (const Place& place : places)
		{
			std::string label = std::string(place.icon) + "  " + place.label;
			if (ImGui::Selectable(label.c_str(), false))
				pendingNavigate = place.path;
		}
		ImGui::EndChild();

		if (!pendingNavigate.empty())
		{
			Navigate(pendingNavigate);
			if (mode == Mode::Open)
				nameBuf[0] = '\0';
		}

		ImGui::SameLine();
		ImGui::BeginChild("##files", ImVec2(0, listHeight), ImGuiChildFlags_Borders);
		{
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			float fullWidth = ImGui::GetContentRegionAvail().x;
			float rowWidth = std::max(160.0f, fullWidth - ImGui::GetStyle().ScrollbarSize);
			float sizeColumn = 86.0f;
			float dateColumn = 132.0f;
			float rowHeight = lineHeight + 10.0f;
			ImU32 muted = ImGui::GetColorU32(ImGuiCol_TextDisabled);
			ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);

			ImVec2 headerPos = ImGui::GetCursorScreenPos();
			float headerHeight = lineHeight + 6.0f;
			drawList->AddText(ImVec2(headerPos.x + 8.0f, headerPos.y + 2.0f), muted, "Name");
			RightText(drawList, headerPos.x + rowWidth - dateColumn - 10.0f, headerPos.y + 2.0f, muted, "Size");
			RightText(drawList, headerPos.x + rowWidth - 8.0f, headerPos.y + 2.0f, muted, "Modified");
			ImGui::Dummy(ImVec2(1.0f, headerHeight));
			drawList->AddLine(ImVec2(headerPos.x, headerPos.y + headerHeight), ImVec2(headerPos.x + rowWidth, headerPos.y + headerHeight), Theme::BorderColor(), 1.0f);

			int activate = -1;
			std::string clickedFile;
			float nameArea = std::max(80.0f, rowWidth - sizeColumn - dateColumn - 16.0f);
			for (int i = 0; i < static_cast<int>(entries.size()); ++i)
			{
				const Entry& entry = entries[i];
				ImGui::PushID(i);
				bool wasSelected = selected == i;
				if (ImGui::Selectable("##row", wasSelected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(rowWidth, rowHeight)))
				{
					selected = i;
					if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
						activate = i;
					else if (!entry.isDir)
						clickedFile = entry.name;
				}
				ImGui::PopID();
				ImVec2 rowMin = ImGui::GetItemRectMin();
				ImVec2 rowMax = ImGui::GetItemRectMax();
				float textY = rowMin.y + (rowHeight - lineHeight) * 0.5f;
				std::string label = std::string(entry.isDir ? ICON_FA_FOLDER : ICON_FA_FILE_LINES) + "  " + entry.name;
				drawList->PushClipRect(rowMin, ImVec2(rowMin.x + nameArea, rowMax.y), true);
				drawList->AddText(ImVec2(rowMin.x + 8.0f, textY), entry.isDir ? Theme::FolderColor() : textColor, label.c_str());
				drawList->PopClipRect();
				if (!entry.isDir)
					RightText(drawList, rowMax.x - dateColumn - 10.0f, textY, muted, FormatFileSize(entry.size));
				if (!entry.modified.empty())
					RightText(drawList, rowMax.x - 8.0f, textY, muted, entry.modified);
			}
			if (entries.empty())
				ImGui::TextDisabled("This folder is empty.");
			if (!clickedFile.empty())
			{
				CopyBuffer(nameBuf, sizeof(nameBuf), clickedFile);
				overwriteArmed = false;
				error.clear();
			}
			if (activate >= 0 && activate < static_cast<int>(entries.size()))
			{
				const Entry entry = entries[activate];
				if (entry.isDir)
				{
					std::string target = (fs::path(dir) / entry.name).string();
					if (Navigate(target) && mode == Mode::Open)
						nameBuf[0] = '\0';
				}
				else
				{
					CopyBuffer(nameBuf, sizeof(nameBuf), entry.name);
					if (TryAccept())
					{
						outPath = confirmPath;
						confirmed = true;
						wantClose = true;
					}
				}
			}
		}
		ImGui::EndChild();

		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("File name:");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGuiInputTextFlags nameFlags = ImGuiInputTextFlags_EnterReturnsTrue;
		if (autoFocusName)
		{
			ImGui::SetKeyboardFocusHere();
			nameFlags |= ImGuiInputTextFlags_AutoSelectAll;
			autoFocusName = false;
		}
		bool enterName = ImGui::InputTextWithHint("##filename", mode == Mode::Open ? "Select a file or type a name" : "File name", nameBuf, sizeof(nameBuf), nameFlags);

		ImVec2 messagePos = ImGui::GetCursorScreenPos();
		float messageWidth = ImGui::GetContentRegionAvail().x;
		ImGui::Dummy(ImVec2(1.0f, messageHeight));
		if (!error.empty())
		{
			ImDrawList* drawList = ImGui::GetWindowDrawList();
			drawList->PushClipRect(messagePos, ImVec2(messagePos.x + messageWidth, messagePos.y + messageHeight), true);
			ImGui::SetCursorScreenPos(messagePos);
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Theme::ErrorColor()));
			ImGui::PushTextWrapPos(messagePos.x + messageWidth);
			ImGui::TextUnformatted(error.c_str());
			ImGui::PopTextWrapPos();
			ImGui::PopStyleColor();
			drawList->PopClipRect();
			ImGui::SetCursorScreenPos(ImVec2(messagePos.x, messagePos.y + messageHeight));
		}

		float buttonWidth = 98.0f;
		float buttonGap = 8.0f;
		float buttonsStart = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - (buttonWidth * 2.0f + buttonGap);
		if (buttonsStart > ImGui::GetCursorPosX())
			ImGui::SetCursorPosX(buttonsStart);
		if (ImGui::Button("Cancel", ImVec2(buttonWidth, 0.0f)))
			wantClose = true;
		ImGui::SameLine(0.0f, buttonGap);
		ImVec4 accent = ImGui::ColorConvertU32ToFloat4(Theme::AccentColor());
		ImVec4 accentHover = ImVec4(std::min(accent.x * 1.15f + 0.03f, 1.0f), std::min(accent.y * 1.15f + 0.03f, 1.0f), std::min(accent.z * 1.15f + 0.03f, 1.0f), 1.0f);
		ImVec4 accentActive = ImVec4(accent.x * 0.82f, accent.y * 0.82f, accent.z * 0.82f, 1.0f);
		ImGui::PushStyleColor(ImGuiCol_Button, accent);
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHover);
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, accentActive);
		ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
		bool primaryPressed = ImGui::Button(mode == Mode::Save ? "Save" : "Open", ImVec2(buttonWidth, 0.0f));
		ImGui::PopStyleColor(4);

		if (primaryPressed || enterName)
		{
			if (TryAccept())
			{
				outPath = confirmPath;
				confirmed = true;
				wantClose = true;
			}
			else if (enterName)
			{
				autoFocusName = true;
			}
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			wantClose = true;

		if (wantClose)
		{
			active = false;
			popupOpened = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	return confirmed;
}
