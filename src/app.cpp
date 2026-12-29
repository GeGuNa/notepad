#include "app.h"

#include "fonts.h"
#include "languages.h"
#include "paths.h"
#include "theme.h"

#include "raylib.h"
#include "imgui.h"
#include "extras/IconsFontAwesome6.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace
{
	const char* kAppName = "Notepadd";
	const char* kAppVersion = "1.0.0";
	const float kStatusBarHeight = 26.0f;
	const float kMinZoom = 0.55f;
	const float kMaxZoom = 2.4f;

	void CopyText(char* destination, size_t capacity, const std::string& text)
	{
		size_t length = std::min(text.size(), capacity - 1);
		std::memcpy(destination, text.data(), length);
		destination[length] = '\0';
	}

	bool IsWordChar(char c)
	{
		unsigned char u = static_cast<unsigned char>(c);
		return std::isalnum(u) != 0 || c == '_';
	}

	void AdvanceUtf8(const std::string& text, size_t& index, size_t limit)
	{
		unsigned char lead = static_cast<unsigned char>(text[index]);
		size_t length = 1;
		if ((lead & 0xE0) == 0xC0)
			length = 2;
		else if ((lead & 0xF0) == 0xE0)
			length = 3;
		else if ((lead & 0xF8) == 0xF0)
			length = 4;
		++index;
		while (length > 1 && index < limit && (static_cast<unsigned char>(text[index]) & 0xC0) == 0x80)
		{
			++index;
			--length;
		}
	}

	TextEditor::Coordinates OffsetToCoordinates(const std::string& text, size_t offset, int tabSize)
	{
		if (offset > text.size())
			offset = text.size();
		TextEditor::Coordinates result(0, 0);
		size_t i = 0;
		while (i < offset)
		{
			unsigned char c = static_cast<unsigned char>(text[i]);
			if (c == '\n')
			{
				result.mLine++;
				result.mColumn = 0;
				++i;
			}
			else if (c == '\t')
			{
				result.mColumn = (result.mColumn / tabSize + 1) * tabSize;
				++i;
			}
			else if ((c & 0xC0) == 0x80)
			{
				++i;
			}
			else
			{
				result.mColumn++;
				if (i < offset)
				{
					size_t next = i;
					AdvanceUtf8(text, next, offset);
					i = next;
				}
			}
		}
		return result;
	}

	size_t CoordinatesToOffset(const std::string& text, const TextEditor::Coordinates& coordinates, int tabSize)
	{
		size_t lineStart = 0;
		int line = 0;
		while (line < coordinates.mLine)
		{
			size_t newline = text.find('\n', lineStart);
			if (newline == std::string::npos)
				return text.size();
			lineStart = newline + 1;
			++line;
		}
		size_t lineEnd = text.find('\n', lineStart);
		if (lineEnd == std::string::npos)
			lineEnd = text.size();
		size_t i = lineStart;
		int column = 0;
		while (i < lineEnd && column < coordinates.mColumn)
		{
			unsigned char c = static_cast<unsigned char>(text[i]);
			if (c == '\t')
			{
				column = (column / tabSize + 1) * tabSize;
				++i;
			}
			else if ((c & 0xC0) == 0x80)
			{
				++i;
			}
			else
			{
				column++;
				AdvanceUtf8(text, i, lineEnd);
			}
		}
		return i;
	}

	struct MatchRange
	{
		size_t start = 0;
		size_t length = 0;
	};

	bool IsWordBoundaryOk(const std::string& raw, size_t start, size_t length)
	{
		if (start > 0 && IsWordChar(raw[start - 1]))
			return false;
		size_t end = start + length;
		if (end < raw.size() && IsWordChar(raw[end]))
			return false;
		return true;
	}

	std::vector<MatchRange> FindAllMatches(const std::string& raw, const std::string& query, bool matchCase, bool wholeWord, bool useRegex, std::string& error)
	{
		std::vector<MatchRange> matches;
		error.clear();
		if (raw.empty() || query.empty())
			return matches;
		if (useRegex)
		{
			try
			{
				std::regex_constants::syntax_option_type flags = std::regex_constants::ECMAScript | std::regex_constants::optimize;
				if (!matchCase)
					flags |= std::regex_constants::icase;
				std::regex expression(query, flags);
				for (std::sregex_iterator it(raw.begin(), raw.end(), expression), end; it != end; ++it)
				{
					if (it->length() == 0)
						continue;
					size_t position = static_cast<size_t>(it->position());
					size_t length = static_cast<size_t>(it->length());
					if (wholeWord && !IsWordBoundaryOk(raw, position, length))
						continue;
					matches.push_back(MatchRange{ position, length });
					if (matches.size() >= 200000)
						break;
				}
			}
			catch (const std::regex_error&)
			{
				error = "Invalid regular expression";
				matches.clear();
			}
			return matches;
		}
		std::string haystack = matchCase ? raw : LowerAscii(raw);
		std::string needle = matchCase ? query : LowerAscii(query);
		size_t position = 0;
		while (true)
		{
			size_t found = haystack.find(needle, position);
			if (found == std::string::npos)
				break;
			if (!wholeWord || IsWordBoundaryOk(raw, found, needle.size()))
				matches.push_back(MatchRange{ found, needle.size() });
			position = found + 1;
		}
		return matches;
	}

	bool WildcardMatch(const std::string& text, const std::string& pattern)
	{
		size_t ti = 0;
		size_t pi = 0;
		size_t star = std::string::npos;
		size_t match = 0;
		while (ti < text.size())
		{
			if (pi < pattern.size() && (pattern[pi] == '?' || pattern[pi] == text[ti]))
			{
				++ti;
				++pi;
			}
			else if (pi < pattern.size() && pattern[pi] == '*')
			{
				star = pi++;
				match = ti;
			}
			else if (star != std::string::npos)
			{
				pi = star + 1;
				ti = ++match;
			}
			else
			{
				return false;
			}
		}
		while (pi < pattern.size() && pattern[pi] == '*')
			++pi;
		return pi == pattern.size();
	}

	std::string PdfEscape(const std::string& text)
	{
		std::string out;
		out.reserve(text.size() + 8);
		size_t i = 0;
		while (i < text.size())
		{
			unsigned char c = static_cast<unsigned char>(text[i]);
			if (c == '\t')
			{
				out += "    ";
				++i;
				continue;
			}
			unsigned int cp = c;
			int extra = 0;
			if ((c & 0xE0) == 0xC0) { extra = 1; cp = c & 0x1F; }
			else if ((c & 0xF0) == 0xE0) { extra = 2; cp = c & 0x0F; }
			else if ((c & 0xF8) == 0xF0) { extra = 3; cp = c & 0x07; }
			if (extra > 0)
			{
				if (i + static_cast<size_t>(extra) < text.size())
				{
					for (int k = 1; k <= extra; ++k)
						cp = (cp << 6) | (static_cast<unsigned char>(text[i + k]) & 0x3F);
				}
				i += 1 + static_cast<size_t>(extra);
			}
			else
			{
				++i;
			}
			if (cp == '(' || cp == ')' || cp == '\\')
			{
				out.push_back('\\');
				out.push_back(static_cast<char>(cp));
			}
			else if (cp >= 32 && cp <= 126)
			{
				out.push_back(static_cast<char>(cp));
			}
			else if (cp >= 160 && cp <= 255)
			{
				out.push_back(static_cast<char>(cp));
			}
			else
			{
				out.push_back('?');
			}
		}
		return out;
	}

	std::string BuildPlainPdf(const std::string& text)
	{
		std::vector<std::string> wrapped;
		size_t start = 0;
		while (start <= text.size())
		{
			size_t newline = text.find('\n', start);
			std::string line = (newline == std::string::npos) ? text.substr(start) : text.substr(start, newline - start);
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			while (line.size() > 96)
			{
				wrapped.push_back(line.substr(0, 96));
				line.erase(0, 96);
			}
			wrapped.push_back(line);
			if (newline == std::string::npos)
				break;
			start = newline + 1;
		}
		if (wrapped.empty())
			wrapped.push_back("");
		const int linesPerPage = 62;
		int pages = static_cast<int>((wrapped.size() + linesPerPage - 1) / linesPerPage);
		std::string pdf = "%PDF-1.4\n";
		std::vector<size_t> offsets;
		offsets.push_back(0);
		auto addObject = [&](const std::string& body) {
			offsets.push_back(pdf.size());
			pdf += std::to_string(offsets.size() - 1) + " 0 obj\n" + body + "\nendobj\n";
		};
		addObject("<< /Type /Catalog /Pages 2 0 R >>");
		std::string kids = "[";
		for (int i = 0; i < pages; ++i)
		{
			int pageObj = 4 + i * 2;
			kids += std::to_string(pageObj) + " 0 R ";
		}
		kids += "]";
		addObject("<< /Type /Pages /Kids " + kids + " /Count " + std::to_string(pages) + " >>");
		addObject("<< /Type /Font /Subtype /Type1 /BaseFont /Courier /Encoding /WinAnsiEncoding >>");
		for (int i = 0; i < pages; ++i)
		{
			int first = i * linesPerPage;
			int last = std::min<int>(static_cast<int>(wrapped.size()), first + linesPerPage);
			std::string stream = "BT\n/F1 9 Tf\n12 TL\n40 760 Td\n";
			for (int lineIndex = first; lineIndex < last; ++lineIndex)
			{
				stream += "(" + PdfEscape(wrapped[lineIndex]) + ") Tj\nT*\n";
			}
			stream += "ET";
			int contentObj = 5 + i * 2;
			addObject("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F1 3 0 R >> >> /Contents " + std::to_string(contentObj) + " 0 R >>");
			addObject("<< /Length " + std::to_string(stream.size()) + " >>\nstream\n" + stream + "\nendstream");
		}
		size_t xrefPosition = pdf.size();
		pdf += "xref\n0 " + std::to_string(offsets.size()) + "\n";
		pdf += "0000000000 65535 f \n";
		for (size_t i = 1; i < offsets.size(); ++i)
		{
			char buffer[32];
			snprintf(buffer, sizeof(buffer), "%010zu 00000 n \n", offsets[i]);
			pdf += buffer;
		}
		pdf += "trailer\n<< /Size " + std::to_string(offsets.size()) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xrefPosition) + "\n%%EOF\n";
		return pdf;
	}

	int VisualColumnCount(const std::string& line, int tabSize)
	{
		int columns = 0;
		for (size_t i = 0; i < line.size(); ++i)
		{
			unsigned char c = static_cast<unsigned char>(line[i]);
			if (c == '\t')
				columns = (columns / tabSize + 1) * tabSize;
			else if ((c & 0xC0) != 0x80)
				columns++;
		}
		return columns;
	}

	bool DetectSystemDarkTheme()
	{
#if defined(__linux__)
		FILE* pipe = popen("gsettings get org.gnome.desktop.interface color-scheme 2>/dev/null", "r");
		if (pipe != nullptr)
		{
			char buffer[128];
			std::string output;
			while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr)
				output += buffer;
			int status = pclose(pipe);
			if (status == 0)
			{
				if (output.find("prefer-dark") != std::string::npos)
					return true;
				if (output.find("default") != std::string::npos || output.find("prefer-light") != std::string::npos)
					return false;
			}
		}
		const char* gtkTheme = std::getenv("GTK_THEME");
		if (gtkTheme != nullptr && std::strstr(gtkTheme, "dark") != nullptr)
			return true;
#endif
		return false;
	}

	ImVec4 ColorToVec4(ImU32 color)
	{
		return ImGui::ColorConvertU32ToFloat4(color);
	}

	void CenterNextWindow()
	{
		ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImVec2 center(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
		ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	}
}

App::App()
{
	LoadConfig();
	darkTheme = ResolveDarkTheme();
	Theme::Apply(darkTheme);
	NewDocument();
}

App::~App()
{
	SaveConfig();
}

void App::LoadConfig()
{
	lastDir = HomeDir();
	std::ifstream in(fs::path(ConfigDir()) / "config.ini");
	if (!in)
		return;
	auto parseBool = [](const std::string& value) { return value == "1" || value == "true" || value == "yes"; };
	std::string line;
	while (std::getline(in, line))
	{
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		size_t separator = line.find('=');
		if (separator == std::string::npos)
			continue;
		std::string key = line.substr(0, separator);
		std::string value = line.substr(separator + 1);
		if (key == "theme")
		{
			if (value == "light")
				themeMode = ThemeMode::Light;
			else if (value == "system")
				themeMode = ThemeMode::System;
			else
				themeMode = ThemeMode::Dark;
		}
		else if (key == "last_dir")
			lastDir = value;
		else if (key == "whitespace")
			showWhitespace = parseBool(value);
		else if (key == "zoom")
		{
			try
			{
				float parsed = static_cast<float>(std::stod(value));
				zoom = std::clamp(parsed, kMinZoom, kMaxZoom);
			}
			catch (...)
			{
			}
		}
		else if (key == "font_size")
		{
			try
			{
				editorFontSize = std::clamp(std::stoi(value), 10, 36);
			}
			catch (...)
			{
			}
		}
		else if (key == "tab_size")
		{
			try
			{
				tabSize = std::clamp(std::stoi(value), 2, 8);
			}
			catch (...)
			{
			}
		}
		else if (key == "use_spaces")
			useSpaces = parseBool(value);
		else if (key == "word_wrap")
			wordWrap = parseBool(value);
		else if (key == "show_line_numbers")
			showLineNumbers = parseBool(value);
		else if (key == "auto_save")
			autoSaveEnabled = parseBool(value);
		else if (key == "auto_save_interval")
		{
			try
			{
				autoSaveInterval = std::clamp(std::stoi(value), 5, 300);
			}
			catch (...)
			{
			}
		}
		else if (key == "auto_close_brackets")
			autoCloseBrackets = parseBool(value);
		else if (key == "bracket_matching")
			bracketMatching = parseBool(value);
		else if (key == "recent")
		{
			if (!value.empty() && recentFiles.size() < 10)
				recentFiles.push_back(value);
		}
		else if (key == "session")
		{
			if (value.empty())
				continue;
			std::vector<std::string> parts;
			std::string current;
			for (char c : value)
			{
				if (c == '\x1F')
				{
					parts.push_back(current);
					current.clear();
				}
				else
				{
					current.push_back(c);
				}
			}
			parts.push_back(current);
			SessionItem item;
			if (parts.size() >= 8)
			{
				item.path = parts[0];
				item.title = parts[1];
				try
				{
					item.line = std::stoi(parts[2]);
					item.column = std::stoi(parts[3]);
					item.dirty = parts[4] == "1";
					item.backup = parts[5];
					int encoded = std::stoi(parts[6]);
					item.encoding = static_cast<TextEncoding>(std::clamp(encoded, 0, 4));
					item.crlf = parts[7] == "1";
				}
				catch (...)
				{
				}
			}
			else
			{
				item.path = value;
			}
			pendingSession.push_back(item);
		}
		else if (key == "session_pos")
		{
			if (!pendingSession.empty() && pendingSession.back().title.empty())
			{
				std::istringstream stream(value);
				stream >> pendingSession.back().line >> pendingSession.back().column;
			}
		}
		else if (key == "session_active")
		{
			try
			{
				pendingSessionActive = std::max(0, std::stoi(value));
			}
			catch (...)
			{
			}
		}
	}
	std::error_code ec;
	if (lastDir.empty() || !fs::is_directory(lastDir, ec))
		lastDir = HomeDir();
}

void App::SaveConfig()
{
	std::error_code ec;
	std::string configDirectory = ConfigDir();
	std::string backupDirectory = (fs::path(configDirectory) / "backups").string();
	fs::create_directories(configDirectory, ec);
	if (ec)
		return;
	std::error_code backupError;
	fs::remove_all(backupDirectory, backupError);
	fs::create_directories(backupDirectory, backupError);
	std::ofstream out(fs::path(configDirectory) / "config.ini", std::ios::trunc);
	if (!out)
		return;
	const char* themeName = themeMode == ThemeMode::Dark ? "dark" : (themeMode == ThemeMode::Light ? "light" : "system");
	out << "theme=" << themeName << "\n";
	out << "last_dir=" << lastDir << "\n";
	out << "whitespace=" << (showWhitespace ? "1" : "0") << "\n";
	out << "zoom=" << zoom << "\n";
	out << "font_size=" << editorFontSize << "\n";
	out << "tab_size=" << tabSize << "\n";
	out << "use_spaces=" << (useSpaces ? "1" : "0") << "\n";
	out << "word_wrap=" << (wordWrap ? "1" : "0") << "\n";
	out << "show_line_numbers=" << (showLineNumbers ? "1" : "0") << "\n";
	out << "auto_save=" << (autoSaveEnabled ? "1" : "0") << "\n";
	out << "auto_save_interval=" << autoSaveInterval << "\n";
	out << "auto_close_brackets=" << (autoCloseBrackets ? "1" : "0") << "\n";
	out << "bracket_matching=" << (bracketMatching ? "1" : "0") << "\n";
	for (const auto& recent : recentFiles)
		out << "recent=" << recent << "\n";
	int sessionIndex = 0;
	int activeSession = 0;
	int backupCounter = 0;
	for (int i = 0; i < static_cast<int>(docs.size()); ++i)
	{
		Document* doc = docs[i].get();
		if (doc->path.empty() && !doc->dirty)
			continue;
		if (i == active)
			activeSession = sessionIndex;
		std::string backupName;
		if (doc->dirty)
		{
			backupName = "backup-" + std::to_string(backupCounter++) + ".bin";
			std::ofstream backupOut(fs::path(backupDirectory) / backupName, std::ios::binary | std::ios::trunc);
			if (backupOut)
			{
				std::string text = doc->editor.GetText();
				backupOut.write(text.data(), static_cast<std::streamsize>(text.size()));
			}
		}
		TextEditor::Coordinates cursor = doc->editor.GetCursorPosition();
		std::string record = doc->path + '\x1F' + doc->title + '\x1F' + std::to_string(cursor.mLine) + '\x1F' + std::to_string(cursor.mColumn) +
			'\x1F' + (doc->dirty ? "1" : "0") + '\x1F' + backupName + '\x1F' + std::to_string(static_cast<int>(doc->encoding)) +
			'\x1F' + (doc->crlf ? "1" : "0");
		out << "session=" << record << "\n";
		++sessionIndex;
	}
	out << "session_active=" << activeSession << "\n";
}

void App::SetStatus(const std::string& message, int kind)
{
	statusMessage = message;
	statusKind = kind;
	statusTime = ImGui::GetTime();
}

void App::ApplyThemeAndPalettes()
{
	Theme::Apply(darkTheme);
	for (auto& doc : docs)
		doc->editor.SetPalette(Theme::EditorPalette(darkTheme));
}

bool App::ResolveDarkTheme() const
{
	if (themeMode == ThemeMode::Dark)
		return true;
	if (themeMode == ThemeMode::Light)
		return false;
	return DetectSystemDarkTheme();
}

void App::ZoomBy(float delta)
{
	SetZoom(zoom + delta);
}

void App::SetZoom(float value)
{
	zoom = std::clamp(value, kMinZoom, kMaxZoom);
}

Document* App::LeftDocument() const
{
	if (active < 0 || active >= static_cast<int>(docs.size()))
		return nullptr;
	return docs[active].get();
}

Document* App::Active() const
{
	if (splitEnabled && focusPane == 1 && splitDoc != nullptr && IndexOf(splitDoc) >= 0)
		return splitDoc;
	return LeftDocument();
}

void App::EnsureSplitValid()
{
	if (!splitEnabled)
	{
		splitDoc = nullptr;
		focusPane = 0;
		return;
	}
	Document* left = LeftDocument();
	if (docs.size() < 2 || left == nullptr)
	{
		splitEnabled = false;
		splitDoc = nullptr;
		focusPane = 0;
		return;
	}
	if (splitDoc == nullptr || splitDoc == left || IndexOf(splitDoc) < 0)
	{
		splitDoc = nullptr;
		for (auto& doc : docs)
		{
			if (doc.get() != left)
			{
				splitDoc = doc.get();
				break;
			}
		}
	}
	if (splitDoc == nullptr || splitDoc == left)
	{
		splitEnabled = false;
		focusPane = 0;
	}
}

int App::IndexOf(const Document* doc) const
{
	for (int i = 0; i < static_cast<int>(docs.size()); ++i)
	{
		if (docs[i].get() == doc)
			return i;
	}
	return -1;
}

void App::ApplyEditorSettings()
{
	for (auto& doc : docs)
	{
		TextEditor& editor = doc->editor;
		editor.SetTabSize(tabSize);
		editor.SetUseSpaces(useSpaces);
		editor.SetShowWhitespaces(showWhitespace);
		editor.SetShowLineNumbers(showLineNumbers);
		editor.SetWordWrap(wordWrap);
		editor.SetAutoCloseBrackets(autoCloseBrackets);
		editor.SetHighlightMatchingBrackets(bracketMatching);
	}
}

void App::SetupDocumentVisuals(Document* doc)
{
	doc->editor.SetPalette(Theme::EditorPalette(darkTheme));
	int languageIndex = FindLanguageIndex(doc->languageId);
	doc->editor.SetLanguageDefinition(GetLanguages()[languageIndex].definition);
	doc->editor.SetTabSize(tabSize);
	doc->editor.SetUseSpaces(useSpaces);
	doc->editor.SetShowWhitespaces(showWhitespace);
	doc->editor.SetShowLineNumbers(showLineNumbers);
	doc->editor.SetWordWrap(wordWrap);
	doc->editor.SetAutoCloseBrackets(autoCloseBrackets);
	doc->editor.SetHighlightMatchingBrackets(bracketMatching);
}

Document* App::NewDocument()
{
	auto created = std::make_unique<Document>();
	created->uid = nextUid++;
	created->title = "untitled-" + std::to_string(untitledCounter++);
	created->languageId = "text";
	Document* doc = created.get();
	SetupDocumentVisuals(doc);
	docs.push_back(std::move(created));
	active = static_cast<int>(docs.size()) - 1;
	pendingSelect = active;
	focusEditor = true;
	focusPane = 0;
	findState.info.clear();
	findState.infoError = false;
	EnsureSplitValid();
	return doc;
}

void App::EnsureDocument()
{
	if (docs.empty())
	{
		NewDocument();
		return;
	}
	if (active < 0 || active >= static_cast<int>(docs.size()))
	{
		active = std::clamp(active, 0, static_cast<int>(docs.size()) - 1);
		pendingSelect = active;
		focusEditor = true;
	}
	EnsureSplitValid();
}

void App::RemoveDocument(Document* doc)
{
	int index = IndexOf(doc);
	if (index < 0)
		return;
	bool wasActive = index == active;
	bool wasSplit = doc == splitDoc;
	docs.erase(docs.begin() + index);
	if (wasSplit)
	{
		splitDoc = nullptr;
		focusPane = 0;
	}
	if (docs.empty())
	{
		active = -1;
		splitEnabled = false;
		splitDoc = nullptr;
		focusPane = 0;
		return;
	}
	if (index < active)
	{
		active--;
	}
	else if (wasActive)
	{
		active = std::min(index, static_cast<int>(docs.size()) - 1);
		pendingSelect = active;
		focusEditor = true;
		focusPane = 0;
	}
	if (docs.size() < 2)
	{
		splitEnabled = false;
		splitDoc = nullptr;
		focusPane = 0;
	}
	else
	{
		EnsureSplitValid();
	}
}

void App::SelectDocument(int index)
{
	if (index < 0 || index >= static_cast<int>(docs.size()))
		return;
	if (active != index)
	{
		active = index;
		pendingSelect = index;
		focusEditor = true;
		focusPane = 0;
		findState.info.clear();
		findState.infoError = false;
	}
	EnsureSplitValid();
}

void App::NextTab(int delta)
{
	int count = static_cast<int>(docs.size());
	if (count <= 1)
		return;
	int target = ((active + delta) % count + count) % count;
	if (target != active)
		pendingSelect = target;
}

void App::SetDocumentLanguage(Document* doc, const std::string& languageId)
{
	if (doc == nullptr)
		return;
	int index = FindLanguageIndex(languageId);
	doc->languageId = GetLanguages()[index].id;
	doc->editor.SetLanguageDefinition(GetLanguages()[index].definition);
	focusEditor = true;
}

void App::SetDocumentEncoding(Document* doc, TextEncoding encoding)
{
	if (doc == nullptr || doc->encoding == encoding)
		return;
	doc->encoding = encoding;
	doc->dirty = (doc->editor.GetText() != doc->savedText) || doc->crlf != doc->savedCrlf || doc->encoding != doc->savedEncoding;
	SetStatus(std::string("Encoding set to ") + EncodingName(encoding), 0);
}

void App::AddRecent(const std::string& path)
{
	recentFiles.erase(std::remove(recentFiles.begin(), recentFiles.end(), path), recentFiles.end());
	recentFiles.insert(recentFiles.begin(), path);
	if (recentFiles.size() > 10)
		recentFiles.resize(10);
}

void App::ShowError(const std::string& title, const std::string& body)
{
	errorModal.title = title;
	errorModal.body = body;
	errorModal.requested = true;
}

void App::RequestOpenDialog()
{
	deferredDialog = DeferredDialog();
	deferredDialog.pending = true;
	deferredDialog.save = false;
	deferredDialog.purpose = DialogPurpose::Open;
	deferredDialog.dir = lastDir.empty() ? HomeDir() : lastDir;
}

void App::RequestSaveAs(Document* doc, AfterSave after)
{
	if (doc == nullptr)
		return;
	deferredDialog = DeferredDialog();
	deferredDialog.pending = true;
	deferredDialog.save = true;
	deferredDialog.purpose = DialogPurpose::SaveDoc;
	deferredDialog.doc = doc;
	deferredDialog.after = after;
	if (doc->path.empty())
	{
		deferredDialog.dir = lastDir.empty() ? HomeDir() : lastDir;
		deferredDialog.name = doc->title + ".txt";
	}
	else
	{
		deferredDialog.dir = ParentDir(doc->path);
		deferredDialog.name = FileName(doc->path);
	}
}

void App::RequestExportDialog(Document* doc, DialogPurpose purpose)
{
	if (doc == nullptr)
		return;
	deferredDialog = DeferredDialog();
	deferredDialog.pending = true;
	deferredDialog.save = true;
	deferredDialog.purpose = purpose;
	deferredDialog.doc = doc;
	deferredDialog.after = AfterSave::None;
	deferredDialog.dir = doc->path.empty() ? (lastDir.empty() ? HomeDir() : lastDir) : ParentDir(doc->path);
	std::string base = doc->path.empty() ? doc->title : fs::path(doc->path).stem().string();
	deferredDialog.name = base + (purpose == DialogPurpose::ExportPdf ? ".pdf" : ".html");
}

void App::ProcessDeferredDialog()
{
	if (!deferredDialog.pending)
		return;
	DeferredDialog request = deferredDialog;
	deferredDialog = DeferredDialog();
	if (request.save)
	{
		fileDialog.ShowSave(request.dir, request.name);
		dialogPurpose = request.purpose;
		dialogDoc = request.doc;
		dialogAfter = request.after;
	}
	else
	{
		fileDialog.ShowOpen(request.dir);
		dialogPurpose = DialogPurpose::Open;
		dialogDoc = nullptr;
		dialogAfter = AfterSave::None;
	}
}

void App::SaveDocument(Document* doc, AfterSave after)
{
	if (doc == nullptr)
		return;
	if (doc->path.empty())
	{
		RequestSaveAs(doc, after);
		return;
	}
	if (WriteDocument(doc, doc->path))
		FinishAfterSave(doc, after);
}

bool App::WriteDocument(Document* doc, const std::string& path, bool silent)
{
	std::string normalized = NormalizePath(path);
	std::string text = doc->editor.GetText();
	std::string error;
	if (!WriteTextFile(normalized, text, doc->crlf, doc->encoding, error))
	{
		if (silent)
			SetStatus("Auto-save failed: " + normalized, 2);
		else
			ShowError("Save Failed", error);
		return false;
	}
	bool pathChanged = normalized != doc->path;
	doc->path = normalized;
	doc->title = FileName(normalized);
	if (pathChanged)
	{
		std::string detected = DetectLanguageByPath(normalized);
		if (detected != "text" && detected != doc->languageId)
		{
			doc->languageId = detected;
			doc->editor.SetLanguageDefinition(GetLanguages()[FindLanguageIndex(detected)].definition);
		}
	}
	doc->dirty = false;
	doc->savedText = text;
	doc->savedCrlf = doc->crlf;
	doc->savedEncoding = doc->encoding;
	doc->externalChange = false;
	RefreshDiskTimestamp(doc);
	if (!silent)
	{
		lastDir = ParentDir(normalized);
		AddRecent(normalized);
		SetStatus("Saved " + normalized, 1);
	}
	else
	{
		SetStatus("Auto-saved " + normalized, 1);
	}
	return true;
}

void App::FinishAfterSave(Document* doc, AfterSave after)
{
	if (after == AfterSave::CloseDoc)
	{
		RemoveDocument(doc);
		EnsureDocument();
	}
	else if (after == AfterSave::CloseAll)
	{
		RemoveDocument(doc);
		ProceedCloseAll();
	}
	else if (after == AfterSave::Exit)
	{
		ProceedExit();
	}
}

Document* App::OpenPath(const std::string& rawPath, bool allowReuse)
{
	std::string normalized = NormalizePath(rawPath);
	std::error_code ec;
	if (!fs::exists(normalized, ec) || !fs::is_regular_file(normalized, ec))
	{
		ShowError("Open Failed", "File not found:\n" + normalized);
		return nullptr;
	}
	for (int i = 0; i < static_cast<int>(docs.size()); ++i)
	{
		if (!docs[i]->path.empty() && docs[i]->path == normalized)
		{
			SelectDocument(i);
			focusEditor = true;
			focusPane = 0;
			SetStatus("Already open: " + normalized, 0);
			return docs[i].get();
		}
	}
	std::string content;
	std::string error;
	bool crlf = false;
	TextEncoding encoding = TextEncoding::Utf8;
	if (!ReadTextFile(normalized, content, crlf, encoding, error))
	{
		ShowError("Open Failed", error);
		return nullptr;
	}
	Document* current = LeftDocument();
	bool reuse = allowReuse && current != nullptr && current->path.empty() && !current->dirty &&
		current->editor.GetTotalLines() == 1 && current->editor.GetText().empty();
	Document* target = nullptr;
	if (reuse)
	{
		target = current;
	}
	else
	{
		auto created = std::make_unique<Document>();
		created->uid = nextUid++;
		target = created.get();
		docs.push_back(std::move(created));
	}
	target->path = normalized;
	target->title = FileName(normalized);
	target->crlf = crlf;
	target->encoding = encoding;
	target->dirty = false;
	target->savedText = content;
	target->savedCrlf = crlf;
	target->savedEncoding = encoding;
	target->languageId = DetectLanguageByPath(normalized);
	SetupDocumentVisuals(target);
	target->editor.SetText(content);
	target->editor.SetCursorPosition(TextEditor::Coordinates(0, 0));
	active = IndexOf(target);
	pendingSelect = active;
	focusEditor = true;
	focusPane = 0;
	EnsureSplitValid();
	lastDir = ParentDir(normalized);
	AddRecent(normalized);
	findState.info.clear();
	findState.infoError = false;
	RefreshDiskTimestamp(target);
	SetStatus("Opened " + normalized, 1);
	return target;
}

void App::OpenInitial(const std::string& path)
{
	OpenPath(path, true);
}

void App::RestoreSession()
{
	if (pendingSession.empty())
		return;
	std::vector<Document*> opened(pendingSession.size(), nullptr);
	std::string backupDirectory = (fs::path(ConfigDir()) / "backups").string();
	auto readBackup = [&](const std::string& name, std::string& out) -> bool {
		if (name.empty())
			return false;
		std::ifstream in(fs::path(backupDirectory) / name, std::ios::binary);
		if (!in)
			return false;
		out.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		return in.good() || in.eof();
	};
	std::error_code ec;
	for (size_t i = 0; i < pendingSession.size(); ++i)
	{
		const SessionItem& item = pendingSession[i];
		std::string backupContent;
		bool haveBackup = item.dirty && readBackup(item.backup, backupContent);
		bool pathExists = !item.path.empty() && fs::exists(item.path, ec) && fs::is_regular_file(item.path, ec);
		if (!pathExists && !haveBackup)
			continue;
		if (!haveBackup)
		{
			opened[i] = OpenPath(item.path, true);
			continue;
		}
		Document* current = LeftDocument();
		bool reuse = current != nullptr && current->path.empty() && !current->dirty &&
			current->editor.GetTotalLines() == 1 && current->editor.GetText().empty();
		Document* target = nullptr;
		if (reuse)
		{
			target = current;
		}
		else
		{
			auto created = std::make_unique<Document>();
			created->uid = nextUid++;
			target = created.get();
			docs.push_back(std::move(created));
		}
		target->path = pathExists ? NormalizePath(item.path) : "";
		target->title = !item.title.empty() ? item.title : (pathExists ? FileName(target->path) : "untitled-" + std::to_string(untitledCounter++));
		target->crlf = item.crlf;
		target->encoding = item.encoding;
		target->savedText.clear();
		target->savedCrlf = false;
		target->savedEncoding = TextEncoding::Utf8;
		target->dirty = true;
		if (pathExists)
		{
			std::string diskContent;
			bool diskCrlf = false;
			TextEncoding diskEncoding = TextEncoding::Utf8;
			std::string diskError;
			if (ReadTextFile(target->path, diskContent, diskCrlf, diskEncoding, diskError))
			{
				target->savedText = diskContent;
				target->savedCrlf = diskCrlf;
				target->savedEncoding = diskEncoding;
			}
		}
		target->languageId = pathExists ? DetectLanguageByPath(target->path) : DetectLanguageByPath(target->title);
		SetupDocumentVisuals(target);
		target->editor.SetText(backupContent);
		if (target->savedText == backupContent && target->savedCrlf == target->crlf && target->savedEncoding == target->encoding)
			target->dirty = false;
		if (pathExists)
			RefreshDiskTimestamp(target);
		active = IndexOf(target);
		pendingSelect = active;
		focusEditor = true;
		focusPane = 0;
		opened[i] = target;
	}
	bool anyOpened = false;
	for (Document* doc : opened)
	{
		if (doc != nullptr)
			anyOpened = true;
	}
	if (anyOpened)
	{
		for (size_t i = 0; i < opened.size(); ++i)
		{
			Document* doc = opened[i];
			if (doc == nullptr)
				continue;
			std::vector<std::string> lines = doc->editor.GetTextLines();
			int lineCount = static_cast<int>(lines.size());
			int line = std::clamp(pendingSession[i].line, 0, std::max(0, lineCount - 1));
			int maxColumn = 0;
			if (line >= 0 && line < lineCount)
				maxColumn = VisualColumnCount(lines[line], doc->editor.GetTabSize());
			int column = std::clamp(pendingSession[i].column, 0, maxColumn);
			doc->editor.SetCursorPosition(TextEditor::Coordinates(line, column));
		}
		int chosen = -1;
		int sessionActive = std::clamp(pendingSessionActive, 0, static_cast<int>(opened.size()) - 1);
		if (opened[sessionActive] != nullptr)
			chosen = IndexOf(opened[sessionActive]);
		for (int distance = 1; distance < static_cast<int>(opened.size()) && chosen < 0; ++distance)
		{
			int higher = sessionActive + distance;
			int lower = sessionActive - distance;
			if (higher < static_cast<int>(opened.size()) && opened[higher] != nullptr)
				chosen = IndexOf(opened[higher]);
			else if (lower >= 0 && opened[lower] != nullptr)
				chosen = IndexOf(opened[lower]);
		}
		if (chosen < 0)
		{
			for (int i = static_cast<int>(opened.size()) - 1; i >= 0; --i)
			{
				if (opened[i] != nullptr)
				{
					chosen = IndexOf(opened[i]);
					break;
				}
			}
		}
		if (chosen >= 0)
		{
			active = chosen;
			pendingSelect = active;
			focusEditor = true;
			focusPane = 0;
		}
		for (auto& doc : docs)
		{
			if (doc->title.rfind("untitled-", 0) == 0)
			{
				try
				{
					int number = std::stoi(doc->title.substr(9));
					if (number >= untitledCounter)
						untitledCounter = number + 1;
				}
				catch (...)
				{
				}
			}
		}
	}
	pendingSession.clear();
	statusMessage.clear();
	statusKind = 0;
	EnsureSplitValid();
}

void App::OpenDropped(const std::string& path)
{
	std::error_code ec;
	if (!fs::is_regular_file(path, ec))
	{
		SetStatus("Cannot open folder: " + path, 2);
		return;
	}
	OpenPath(path, true);
}

void App::OpenRecent(const std::string& path)
{
	std::error_code ec;
	if (!fs::exists(path, ec) || !fs::is_regular_file(path, ec))
	{
		recentFiles.erase(std::remove(recentFiles.begin(), recentFiles.end(), path), recentFiles.end());
		ShowError("Open Failed", "File not found:\n" + path);
		return;
	}
	OpenPath(path, true);
}

void App::RequestCloseDocument(Document* doc)
{
	if (doc == nullptr || pendingMode != PendingMode::None)
		return;
	if (doc->dirty)
	{
		pendingDoc = doc;
		pendingMode = PendingMode::CloseDoc;
		return;
	}
	RemoveDocument(doc);
	EnsureDocument();
}

void App::ProceedCloseAll()
{
	if (pendingMode != PendingMode::None)
		return;
	for (int i = static_cast<int>(docs.size()) - 1; i >= 0; --i)
	{
		if (!docs[i]->dirty)
			RemoveDocument(docs[i].get());
	}
	for (auto& doc : docs)
	{
		if (doc->dirty)
		{
			pendingDoc = doc.get();
			pendingMode = PendingMode::CloseAll;
			return;
		}
	}
	EnsureDocument();
}

void App::RefreshDiskTimestamp(Document* doc)
{
	if (doc == nullptr || doc->path.empty())
	{
		if (doc != nullptr)
			doc->hasDiskTimestamp = false;
		return;
	}
	std::error_code ec;
	doc->diskTimestamp = fs::last_write_time(doc->path, ec);
	doc->hasDiskTimestamp = !ec;
}

void App::ReloadDocumentFromDisk(Document* doc)
{
	if (doc == nullptr || doc->path.empty())
		return;
	std::string content;
	std::string error;
	bool crlf = false;
	TextEncoding encoding = TextEncoding::Utf8;
	if (!ReadTextFile(doc->path, content, crlf, encoding, error))
	{
		ShowError("Reload Failed", error);
		return;
	}
	doc->crlf = crlf;
	doc->encoding = encoding;
	doc->editor.SetText(content);
	doc->editor.SetCursorPosition(TextEditor::Coordinates(0, 0));
	doc->savedText = content;
	doc->savedCrlf = crlf;
	doc->savedEncoding = encoding;
	doc->dirty = false;
	doc->externalChange = false;
	RefreshDiskTimestamp(doc);
	findState.info.clear();
	findState.infoError = false;
	focusEditor = true;
	SetStatus("Reloaded " + doc->path, 1);
}

void App::RequestReloadDocument(Document* doc)
{
	if (doc == nullptr || doc->path.empty() || pendingMode != PendingMode::None)
		return;
	if (doc->dirty)
	{
		pendingDoc = doc;
		pendingMode = PendingMode::ReloadDoc;
		return;
	}
	ReloadDocumentFromDisk(doc);
}

void App::CheckExternalChanges(double now)
{
	if (now - lastExternalCheck < 1.5)
		return;
	lastExternalCheck = now;
	std::error_code ec;
	for (auto& docPtr : docs)
	{
		Document* doc = docPtr.get();
		if (doc->path.empty() || !doc->hasDiskTimestamp)
			continue;
		fs::file_time_type current = fs::last_write_time(doc->path, ec);
		if (ec)
			continue;
		if (current != doc->diskTimestamp)
		{
			if (!doc->externalChange)
			{
				doc->externalChange = true;
				SetStatus("File changed on disk: " + doc->path + " (File > Reload from Disk)", 0);
			}
		}
	}
}

void App::RequestCloseAll()
{
	if (pendingMode != PendingMode::None)
		return;
	ProceedCloseAll();
}

void App::ProceedExit()
{
	if (pendingMode != PendingMode::None)
		return;
	for (auto& doc : docs)
	{
		if (doc->dirty)
		{
			pendingDoc = doc.get();
			pendingMode = PendingMode::Exit;
			return;
		}
	}
	shouldQuit = true;
}

void App::RequestExit()
{
	if (shouldQuit || pendingMode != PendingMode::None)
		return;
	if (fullscreenRequested)
		return;
	if (fileDialog.IsActive() || goTo.open || goTo.requested || errorModal.open || errorModal.requested ||
		aboutOpen || aboutRequested || shortcutsOpen || shortcutsRequested)
		return;
	ProceedExit();
}

App::AfterSave App::ToAfterSave(PendingMode mode) const
{
	if (mode == PendingMode::CloseDoc)
		return AfterSave::CloseDoc;
	if (mode == PendingMode::CloseAll)
		return AfterSave::CloseAll;
	if (mode == PendingMode::Exit)
		return AfterSave::Exit;
	return AfterSave::None;
}

void App::HandleDiscard(Document* doc, PendingMode mode)
{
	if (mode == PendingMode::CloseDoc)
	{
		RemoveDocument(doc);
		EnsureDocument();
	}
	else if (mode == PendingMode::CloseAll)
	{
		RemoveDocument(doc);
		ProceedCloseAll();
	}
	else if (mode == PendingMode::Exit)
	{
		RemoveDocument(doc);
		ProceedExit();
	}
}

void App::HandleWindow()
{
	if (fullscreenRequested)
	{
		fullscreenRequested = false;
		ToggleFullscreen();
	}
}

void App::OpenFind(bool withReplace)
{
	Document* doc = Active();
	if (doc == nullptr)
		return;
	if (doc->editor.HasSelection())
	{
		std::string selected = doc->editor.GetSelectedText();
		if (!selected.empty() && selected.find('\n') == std::string::npos && selected.size() < sizeof(findState.findBuf))
			CopyText(findState.findBuf, sizeof(findState.findBuf), selected);
	}
	findState.open = true;
	findState.showReplace = withReplace;
	findState.focusFind = true;
	findState.selectFind = true;
	findState.focusReplace = false;
	findState.info.clear();
	findState.infoError = false;
}

void App::CloseFind()
{
	findState.open = false;
	findState.showReplace = false;
	findState.info.clear();
	findState.infoError = false;
	focusEditor = true;
}

bool App::SearchNext(bool forward)
{
	Document* doc = Active();
	if (doc == nullptr)
		return false;
	std::string query = findState.findBuf;
	if (query.empty())
	{
		findState.info = "Enter text to find";
		findState.infoError = true;
		return false;
	}
	std::string raw = doc->editor.GetText();
	std::string regexError;
	std::vector<MatchRange> matches = FindAllMatches(raw, query, findState.matchCase, findState.wholeWord, findState.useRegex, regexError);
	if (!regexError.empty())
	{
		findState.info = regexError;
		findState.infoError = true;
		return false;
	}
	if (matches.empty())
	{
		findState.info = "Not found";
		findState.infoError = true;
		return false;
	}
	int tabSize = doc->editor.GetTabSize();
	bool hasSelection = doc->editor.HasSelection();
	size_t selectedStart = 0;
	size_t selectedEnd = 0;
	size_t cursorOffset = 0;
	if (hasSelection)
	{
		selectedStart = CoordinatesToOffset(raw, doc->editor.GetSelectionStart(), tabSize);
		selectedEnd = CoordinatesToOffset(raw, doc->editor.GetSelectionEnd(), tabSize);
	}
	else
	{
		cursorOffset = CoordinatesToOffset(raw, doc->editor.GetCursorPosition(), tabSize);
	}
	MatchRange chosen;
	bool found = false;
	bool wrapped = false;
	if (forward)
	{
		size_t anchor = hasSelection ? selectedEnd : cursorOffset;
		for (const MatchRange& match : matches)
		{
			if (match.start >= anchor)
			{
				chosen = match;
				found = true;
				break;
			}
		}
		if (!found)
		{
			if (!findState.wrap)
			{
				findState.info = "No more matches";
				findState.infoError = true;
				return false;
			}
			chosen = matches.front();
			wrapped = true;
		}
	}
	else
	{
		size_t anchor = hasSelection ? selectedStart : cursorOffset;
		for (auto it = matches.rbegin(); it != matches.rend(); ++it)
		{
			if (it->start < anchor)
			{
				chosen = *it;
				found = true;
				break;
			}
		}
		if (!found)
		{
			if (!findState.wrap)
			{
				findState.info = "No more matches";
				findState.infoError = true;
				return false;
			}
			chosen = matches.back();
			wrapped = true;
		}
	}
	TextEditor::Coordinates start = OffsetToCoordinates(raw, chosen.start, tabSize);
	TextEditor::Coordinates end = OffsetToCoordinates(raw, chosen.start + chosen.length, tabSize);
	doc->editor.SetSelection(start, end);
	if (forward)
	{
		doc->editor.SetCursorPosition(start);
		doc->editor.SetCursorPosition(end);
	}
	else
	{
		doc->editor.SetCursorPosition(end);
		doc->editor.SetCursorPosition(start);
	}
	if (hasSelection && chosen.start == selectedStart)
	{
		findState.info = "Wrapped";
		findState.infoError = false;
	}
	else if (wrapped)
	{
		findState.info = "Wrapped around";
		findState.infoError = false;
	}
	else
	{
		findState.info.clear();
		findState.infoError = false;
	}
	return true;
}

void App::ReplaceCurrent()
{
	Document* doc = Active();
	if (doc == nullptr)
		return;
	std::string query = findState.findBuf;
	if (query.empty())
	{
		findState.info = "Enter text to find";
		findState.infoError = true;
		return;
	}
	std::string raw = doc->editor.GetText();
	int tabSize = doc->editor.GetTabSize();
	bool selectionMatches = false;
	if (doc->editor.HasSelection())
	{
		size_t start = CoordinatesToOffset(raw, doc->editor.GetSelectionStart(), tabSize);
		size_t end = CoordinatesToOffset(raw, doc->editor.GetSelectionEnd(), tabSize);
		if (end <= raw.size() && end > start)
		{
			std::string selected = raw.substr(start, end - start);
			std::string regexError;
			std::vector<MatchRange> check = FindAllMatches(selected, query, findState.matchCase, findState.wholeWord, findState.useRegex, regexError);
			if (regexError.empty() && check.size() == 1 && check[0].start == 0 && check[0].length == selected.size())
				selectionMatches = true;
		}
	}
	if (!selectionMatches)
	{
		if (!SearchNext(true))
			return;
		raw = doc->editor.GetText();
	}
	size_t start = CoordinatesToOffset(raw, doc->editor.GetSelectionStart(), tabSize);
	size_t end = CoordinatesToOffset(raw, doc->editor.GetSelectionEnd(), tabSize);
	if (end > raw.size() || end < start)
	{
		findState.info = "Not found";
		findState.infoError = true;
		return;
	}
	std::string selected = raw.substr(start, end - start);
	std::string replacement = findState.replaceBuf;
	if (findState.useRegex)
	{
		try
		{
			std::regex_constants::syntax_option_type flags = std::regex_constants::ECMAScript | std::regex_constants::optimize;
			if (!findState.matchCase)
				flags |= std::regex_constants::icase;
			std::regex expression(query, flags);
			replacement = std::regex_replace(selected, expression, findState.replaceBuf, std::regex_constants::format_first_only);
		}
		catch (const std::regex_error&)
		{
			findState.info = "Invalid regular expression";
			findState.infoError = true;
			return;
		}
	}
	doc->editor.ReplaceSelection(replacement);
	SearchNext(true);
	findState.info = "Replaced 1 occurrence";
	findState.infoError = false;
}

void App::ReplaceAll()
{
	Document* doc = Active();
	if (doc == nullptr)
		return;
	std::string query = findState.findBuf;
	if (query.empty())
	{
		findState.info = "Enter text to find";
		findState.infoError = true;
		return;
	}
	std::string raw = doc->editor.GetText();
	std::string regexError;
	std::vector<MatchRange> matches = FindAllMatches(raw, query, findState.matchCase, findState.wholeWord, findState.useRegex, regexError);
	if (!regexError.empty())
	{
		findState.info = regexError;
		findState.infoError = true;
		return;
	}
	if (matches.empty())
	{
		findState.info = "Not found";
		findState.infoError = true;
		return;
	}
	std::string replacement = findState.replaceBuf;
	std::regex expression;
	bool hasExpression = false;
	if (findState.useRegex)
	{
		try
		{
			std::regex_constants::syntax_option_type flags = std::regex_constants::ECMAScript | std::regex_constants::optimize;
			if (!findState.matchCase)
				flags |= std::regex_constants::icase;
			expression = std::regex(query, flags);
			hasExpression = true;
		}
		catch (const std::regex_error&)
		{
			findState.info = "Invalid regular expression";
			findState.infoError = true;
			return;
		}
	}
	std::string result;
	result.reserve(raw.size());
	size_t last = 0;
	for (const MatchRange& match : matches)
	{
		result.append(raw, last, match.start - last);
		if (hasExpression)
		{
			try
			{
				result += std::regex_replace(raw.substr(match.start, match.length), expression, replacement, std::regex_constants::format_first_only);
			}
			catch (const std::regex_error&)
			{
				result += replacement;
			}
		}
		else
		{
			result += replacement;
		}
		last = match.start + match.length;
	}
	result.append(raw, last, raw.size() - last);
	if (result != raw)
	{
		doc->editor.SelectAll();
		doc->editor.ReplaceSelection(result);
	}
	size_t count = matches.size();
	findState.info = "Replaced " + std::to_string(count) + (count == 1 ? " occurrence" : " occurrences");
	findState.infoError = false;
}

void App::RequestGoTo()
{
	Document* doc = Active();
	if (doc == nullptr)
		return;
	goTo.line = doc->editor.GetCursorPosition().mLine + 1;
	goTo.requested = true;
}

bool App::ModalActive() const
{
	return pendingMode != PendingMode::None || deferredDialog.pending || fileDialog.IsActive() ||
		goTo.open || goTo.requested || errorModal.open || errorModal.requested ||
		aboutOpen || aboutRequested || shortcutsOpen || shortcutsRequested ||
		prefsOpen || prefsRequested || findInFiles.open || findInFiles.requested;
}

void App::HandleShortcuts()
{
	ImGuiIO& io = ImGui::GetIO();
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_N))
	{
		NewDocument();
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O))
	{
		RequestOpenDialog();
		return;
	}
	if (ImGui::IsKeyPressed(ImGuiKey_F11))
		fullscreenRequested = true;
	Document* doc = Active();
	if (doc == nullptr)
		return;
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Tab) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_PageUp))
		NextTab(-1);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Tab) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_PageDown))
		NextTab(1);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S))
	{
		RequestSaveAs(doc, AfterSave::None);
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
	{
		SaveDocument(doc, AfterSave::None);
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_W))
	{
		RequestCloseDocument(doc);
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_F))
	{
		OpenFindInFiles();
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Comma))
	{
		prefsRequested = true;
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_P))
	{
		PrintDocument(doc);
		return;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F))
		OpenFind(false);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_H))
		OpenFind(true);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_G))
		RequestGoTo();
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Slash))
		ToggleComment(doc);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
		DuplicateSelectionOrLine(doc);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Alt | ImGuiKey_UpArrow))
		MoveSelectedLines(doc, -1);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Alt | ImGuiKey_DownArrow))
		MoveSelectedLines(doc, 1);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_UpArrow))
	{
		doc->editor.AddCursorAbove();
		focusEditor = true;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Alt | ImGuiKey_DownArrow))
	{
		doc->editor.AddCursorBelow();
		focusEditor = true;
	}
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Equal) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Equal) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd))
		ZoomBy(0.1f);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Minus) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract))
		ZoomBy(-0.1f);
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_0) || ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Keypad0))
		SetZoom(1.0f);
	if (ImGui::IsKeyPressed(ImGuiKey_F3))
	{
		bool forward = !io.KeyShift;
		if (findState.findBuf[0] == '\0')
			OpenFind(false);
		else
			SearchNext(forward);
	}
	if (ImGui::IsKeyPressed(ImGuiKey_Escape))
	{
		if (findState.open)
		{
			CloseFind();
		}
		else if (doc->editor.HasExtraCursors())
		{
			doc->editor.ClearExtraCursors();
		}
		else if (doc->editor.HasSelection())
		{
			TextEditor::Coordinates cursor = doc->editor.GetCursorPosition();
			doc->editor.SetSelection(cursor, cursor);
			focusEditor = true;
		}
	}
}

namespace
{
	std::vector<std::string> SplitLines(const std::string& raw)
	{
		std::vector<std::string> lines;
		size_t start = 0;
		while (true)
		{
			size_t newline = raw.find('\n', start);
			if (newline == std::string::npos)
			{
				lines.push_back(raw.substr(start));
				break;
			}
			lines.push_back(raw.substr(start, newline - start));
			start = newline + 1;
		}
		if (lines.empty())
			lines.push_back("");
		return lines;
	}

	std::string JoinLines(const std::vector<std::string>& lines)
	{
		std::string raw;
		for (size_t i = 0; i < lines.size(); ++i)
		{
			if (i > 0)
				raw.push_back('\n');
			raw += lines[i];
		}
		return raw;
	}

	void ApplyEditorText(TextEditor& editor, const std::string& newText)
	{
		editor.SelectAll();
		editor.ReplaceSelection(newText);
	}

	std::string TrimDisplay(const std::string& text)
	{
		size_t start = 0;
		size_t end = text.size();
		while (start < end && (text[start] == ' ' || text[start] == '\t' || text[start] == '\r'))
			++start;
		while (end > start && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r'))
			--end;
		std::string result = text.substr(start, end - start);
		if (result.size() > 180)
			result = result.substr(0, 177) + "...";
		return result;
	}
}

void App::AutoSaveTick(double now)
{
	if (!autoSaveEnabled)
		return;
	for (auto& doc : docs)
	{
		if (!doc->path.empty() && doc->dirty)
			WriteDocument(doc.get(), doc->path, true);
	}
}

bool App::ExportHtmlFile(Document* doc, const std::string& path)
{
	if (doc == nullptr)
		return false;
	std::string normalized = NormalizePath(path);
	std::string html = doc->editor.ExportHtml();
	std::ofstream out(normalized, std::ios::binary | std::ios::trunc);
	if (!out)
	{
		ShowError("Export Failed", "Cannot open file for writing:\n" + normalized);
		return false;
	}
	out.write(html.data(), static_cast<std::streamsize>(html.size()));
	out.flush();
	if (!out.good())
	{
		ShowError("Export Failed", "Failed to write file:\n" + normalized);
		return false;
	}
	SetStatus("Exported HTML to " + normalized, 1);
	return true;
}

bool App::ExportPdfFile(Document* doc, const std::string& path)
{
	if (doc == nullptr)
		return false;
	std::string normalized = NormalizePath(path);
	std::string pdf = BuildPlainPdf(doc->editor.GetText());
	std::ofstream out(normalized, std::ios::binary | std::ios::trunc);
	if (!out)
	{
		ShowError("Export Failed", "Cannot open file for writing:\n" + normalized);
		return false;
	}
	out.write(pdf.data(), static_cast<std::streamsize>(pdf.size()));
	out.flush();
	if (!out.good())
	{
		ShowError("Export Failed", "Failed to write file:\n" + normalized);
		return false;
	}
	SetStatus("Exported PDF to " + normalized, 1);
	return true;
}

void App::PrintDocument(Document* doc)
{
	if (doc == nullptr)
		return;
	std::error_code ec;
	std::string directory = ConfigDir();
	fs::create_directories(directory, ec);
	std::string pdfPath = (fs::path(directory) / "print.pdf").string();
	std::string pdf = BuildPlainPdf(doc->editor.GetText());
	std::ofstream out(pdfPath, std::ios::binary | std::ios::trunc);
	if (!out)
	{
		ShowError("Print Failed", "Cannot create temporary print file:\n" + pdfPath);
		return;
	}
	out.write(pdf.data(), static_cast<std::streamsize>(pdf.size()));
	out.close();
	std::string command = "lp \"" + pdfPath + "\" >/dev/null 2>&1";
	int result = std::system(command.c_str());
	if (result == 0)
	{
		SetStatus("Sent to printer: " + doc->title, 1);
	}
	else
	{
		ShowError("Print Failed", "Could not send the document to a printer.\nMake sure CUPS 'lp' is available and a printer is configured.\nYou can still use File > Export as PDF.");
	}
}

void App::OpenFindInFiles()
{
	if (findInFiles.folder[0] == '\0')
		CopyText(findInFiles.folder, sizeof(findInFiles.folder), lastDir.empty() ? HomeDir() : lastDir);
	findInFiles.requested = true;
	findInFiles.focusFind = true;
}

void App::RunFindInFiles(bool replace)
{
	findInFiles.infoError = false;
	findInFiles.info.clear();
	std::string query = findInFiles.findBuf;
	if (query.empty())
	{
		findInFiles.info = "Enter text to find";
		findInFiles.infoError = true;
		return;
	}
	std::string folder = TrimAscii(findInFiles.folder);
	if (folder.empty())
		folder = lastDir;
	if (folder == "~")
		folder = HomeDir();
	else if (folder.rfind("~/", 0) == 0)
		folder = HomeDir() + folder.substr(1);
	std::error_code ec;
	fs::path root(folder);
	if (root.is_relative())
		root = fs::path(lastDir.empty() ? HomeDir() : lastDir) / root;
	root = fs::weakly_canonical(root, ec);
	if (ec || !fs::is_directory(root, ec))
	{
		findInFiles.info = "Folder not found";
		findInFiles.infoError = true;
		return;
	}
	std::regex expression;
	bool hasExpression = false;
	if (findInFiles.useRegex)
	{
		try
		{
			std::regex_constants::syntax_option_type flags = std::regex_constants::ECMAScript | std::regex_constants::optimize;
			if (!findInFiles.matchCase)
				flags |= std::regex_constants::icase;
			expression = std::regex(query, flags);
			hasExpression = true;
		}
		catch (const std::regex_error&)
		{
			findInFiles.info = "Invalid regular expression";
			findInFiles.infoError = true;
			return;
		}
	}
	std::vector<std::string> filters;
	{
		std::string rawFilters = findInFiles.filterBuf;
		std::string current;
		for (char c : rawFilters)
		{
			if (c == ';' || c == ',')
			{
				std::string trimmed = TrimAscii(current);
				if (!trimmed.empty())
					filters.push_back(LowerAscii(trimmed));
				current.clear();
			}
			else
			{
				current.push_back(c);
			}
		}
		std::string trimmed = TrimAscii(current);
		if (!trimmed.empty())
			filters.push_back(LowerAscii(trimmed));
	}
	auto fileMatchesFilters = [&](const std::string& name) -> bool {
		if (filters.empty())
			return true;
		std::string lower = LowerAscii(name);
		for (const auto& pattern : filters)
		{
			if (pattern == "*" || pattern == "*.*")
				return true;
			if (WildcardMatch(lower, pattern))
				return true;
		}
		return false;
	};
	std::vector<std::string> files;
	auto collectEntry = [&](const fs::directory_entry& entry) {
		std::string name = entry.path().filename().string();
		if (name.empty() || name[0] == '.')
			return;
		std::error_code entryError;
		if (entry.is_directory(entryError))
			return;
		if (!entry.is_regular_file(entryError))
			return;
		if (!fileMatchesFilters(name))
			return;
		std::uintmax_t size = entry.file_size(entryError);
		if (entryError || size > 5 * 1024 * 1024)
			return;
		files.push_back(entry.path().string());
	};
	if (findInFiles.includeSubdirs)
	{
		fs::recursive_directory_iterator iterator(root, fs::directory_options::skip_permission_denied, ec);
		fs::recursive_directory_iterator end;
		while (!ec && iterator != end)
		{
			if (!iterator->is_directory(ec))
				collectEntry(*iterator);
			else
			{
				std::string name = iterator->path().filename().string();
				if (!name.empty() && name[0] == '.')
					iterator.disable_recursion_pending();
			}
			iterator.increment(ec);
		}
	}
	else
	{
		fs::directory_iterator iterator(root, fs::directory_options::skip_permission_denied, ec);
		fs::directory_iterator end;
		while (!ec && iterator != end)
		{
			collectEntry(*iterator);
			iterator.increment(ec);
		}
	}
	std::sort(files.begin(), files.end());
	if (!replace)
		findInFiles.results.clear();
	size_t totalMatches = 0;
	size_t matchedFiles = 0;
	size_t replacedFiles = 0;
	size_t failedFiles = 0;
	const size_t maxResults = 3000;
	for (const auto& file : files)
	{
		std::string raw;
		bool crlf = false;
		TextEncoding encoding = TextEncoding::Utf8;
		std::string readError;
		if (!ReadTextFile(file, raw, crlf, encoding, readError))
			continue;
		std::string regexError;
		std::vector<MatchRange> matches = FindAllMatches(raw, query, findInFiles.matchCase, findInFiles.wholeWord, findInFiles.useRegex, regexError);
		if (!regexError.empty())
		{
			findInFiles.info = regexError;
			findInFiles.infoError = true;
			return;
		}
		if (matches.empty())
			continue;
		if (!replace)
		{
			matchedFiles++;
			for (const MatchRange& match : matches)
			{
				int line = 1;
				for (size_t i = 0; i < match.start && i < raw.size(); ++i)
				{
					if (raw[i] == '\n')
						line++;
				}
				size_t lineStart = raw.rfind('\n', match.start == 0 ? 0 : match.start - 1);
				lineStart = (lineStart == std::string::npos) ? 0 : lineStart + 1;
				size_t lineEnd = raw.find('\n', match.start);
				if (lineEnd == std::string::npos)
					lineEnd = raw.size();
				FindInFilesResult result;
				result.path = file;
				result.line = line;
				result.start = match.start;
				result.length = match.length;
				result.preview = TrimDisplay(raw.substr(lineStart, lineEnd - lineStart));
				findInFiles.results.push_back(std::move(result));
				totalMatches++;
				if (findInFiles.results.size() >= maxResults)
					break;
			}
			if (findInFiles.results.size() >= maxResults)
				break;
		}
		else
		{
			std::string result;
			result.reserve(raw.size());
			size_t last = 0;
			for (const MatchRange& match : matches)
			{
				result.append(raw, last, match.start - last);
				if (hasExpression)
				{
					try
					{
						result += std::regex_replace(raw.substr(match.start, match.length), expression, findInFiles.replaceBuf, std::regex_constants::format_first_only);
					}
					catch (const std::regex_error&)
					{
						result += findInFiles.replaceBuf;
					}
				}
				else
				{
					result += findInFiles.replaceBuf;
				}
				last = match.start + match.length;
			}
			result.append(raw, last, raw.size() - last);
			std::string writeError;
			if (!WriteTextFile(file, result, crlf, encoding, writeError))
			{
				failedFiles++;
				continue;
			}
			replacedFiles++;
			totalMatches += matches.size();
			matchedFiles++;
			std::string normalized = NormalizePath(file);
			for (auto& doc : docs)
			{
				if (!doc->dirty && !doc->path.empty() && doc->path == normalized)
				{
					doc->editor.SetText(result);
					doc->savedText = result;
					doc->savedCrlf = crlf;
					doc->savedEncoding = encoding;
					doc->crlf = crlf;
					doc->encoding = encoding;
					doc->dirty = false;
					doc->editor.SetCursorPosition(TextEditor::Coordinates(0, 0));
				}
			}
		}
	}
	if (!replace)
	{
		if (totalMatches == 0)
		{
			findInFiles.info = "No matches found";
			findInFiles.infoError = true;
		}
		else
		{
			findInFiles.info = "Found " + std::to_string(totalMatches) + (totalMatches == 1 ? " match" : " matches") + " in " + std::to_string(matchedFiles) + (matchedFiles == 1 ? " file" : " files");
			if (totalMatches >= maxResults)
				findInFiles.info += " (limit reached)";
		}
	}
	else
	{
		findInFiles.results.clear();
		if (matchedFiles == 0)
		{
			findInFiles.info = "No matches found";
			findInFiles.infoError = true;
		}
		else
		{
			findInFiles.info = "Replaced " + std::to_string(totalMatches) + (totalMatches == 1 ? " occurrence" : " occurrences") + " in " + std::to_string(replacedFiles) + (replacedFiles == 1 ? " file" : " files");
			if (failedFiles > 0)
				findInFiles.info += " (" + std::to_string(failedFiles) + " failed)";
		}
	}
}

void App::ToggleComment(Document* doc)
{
	if (doc == nullptr)
		return;
	std::string token = doc->editor.GetLanguageDefinition().mSingleLineComment;
	if (token.empty())
		token = "#";
	std::string raw = doc->editor.GetText();
	std::vector<std::string> lines = SplitLines(raw);
	int lineCount = static_cast<int>(lines.size());
	int startLine = 0;
	int endLine = 0;
	if (doc->editor.HasSelection())
	{
		TextEditor::Coordinates selectionStart = doc->editor.GetSelectionStart();
		TextEditor::Coordinates selectionEnd = doc->editor.GetSelectionEnd();
		startLine = selectionStart.mLine;
		endLine = selectionEnd.mLine;
		if (selectionEnd.mColumn == 0 && endLine > startLine)
			endLine--;
	}
	else
	{
		startLine = endLine = doc->editor.GetCursorPosition().mLine;
	}
	startLine = std::clamp(startLine, 0, lineCount - 1);
	endLine = std::clamp(endLine, startLine, lineCount - 1);
	bool anyNonEmpty = false;
	bool allCommented = true;
	for (int i = startLine; i <= endLine; ++i)
	{
		const std::string& line = lines[i];
		size_t pos = line.find_first_not_of(" \t");
		if (pos == std::string::npos)
			continue;
		anyNonEmpty = true;
		if (line.compare(pos, token.size(), token) != 0)
		{
			allCommented = false;
			break;
		}
	}
	if (!anyNonEmpty)
		return;
	for (int i = startLine; i <= endLine; ++i)
	{
		std::string& line = lines[i];
		size_t pos = line.find_first_not_of(" \t");
		if (pos == std::string::npos)
			continue;
		if (allCommented)
		{
			line.erase(pos, token.size());
			if (pos < line.size() && line[pos] == ' ')
				line.erase(pos, 1);
		}
		else
		{
			line.insert(pos, token + " ");
		}
	}
	std::string newRaw = JoinLines(lines);
	if (newRaw == raw)
		return;
	ApplyEditorText(doc->editor, newRaw);
	int tab = doc->editor.GetTabSize();
	TextEditor::Coordinates newStart(startLine, 0);
	TextEditor::Coordinates newEnd(endLine, VisualColumnCount(lines[endLine], tab));
	doc->editor.SetSelection(newStart, newEnd);
	doc->editor.SetCursorPosition(newStart);
	doc->editor.SetCursorPosition(newEnd);
	focusEditor = true;
}

void App::DuplicateSelectionOrLine(Document* doc)
{
	if (doc == nullptr)
		return;
	std::string raw = doc->editor.GetText();
	int tab = doc->editor.GetTabSize();
	if (doc->editor.HasSelection())
	{
		TextEditor::Coordinates selectionStart = doc->editor.GetSelectionStart();
		TextEditor::Coordinates selectionEnd = doc->editor.GetSelectionEnd();
		size_t start = CoordinatesToOffset(raw, selectionStart, tab);
		size_t end = CoordinatesToOffset(raw, selectionEnd, tab);
		if (end > start)
		{
			std::string selection = raw.substr(start, end - start);
			std::string newRaw = raw.substr(0, end) + selection + raw.substr(end);
			ApplyEditorText(doc->editor, newRaw);
			TextEditor::Coordinates newStart = OffsetToCoordinates(newRaw, end, tab);
			TextEditor::Coordinates newEnd = OffsetToCoordinates(newRaw, end + selection.size(), tab);
			doc->editor.SetSelection(newStart, newEnd);
			doc->editor.SetCursorPosition(newStart);
			doc->editor.SetCursorPosition(newEnd);
			focusEditor = true;
			return;
		}
	}
	TextEditor::Coordinates cursor = doc->editor.GetCursorPosition();
	std::vector<std::string> lines = SplitLines(raw);
	int lineIndex = std::clamp(cursor.mLine, 0, static_cast<int>(lines.size()) - 1);
	std::string duplicated = lines[lineIndex];
	lines.insert(lines.begin() + lineIndex + 1, duplicated);
	std::string newRaw = JoinLines(lines);
	ApplyEditorText(doc->editor, newRaw);
	int newLine = std::min(lineIndex + 1, static_cast<int>(lines.size()) - 1);
	int column = std::clamp(cursor.mColumn, 0, VisualColumnCount(lines[newLine], tab));
	doc->editor.SetCursorPosition(TextEditor::Coordinates(newLine, column));
	focusEditor = true;
}

void App::MoveSelectedLines(Document* doc, int direction)
{
	if (doc == nullptr || direction == 0)
		return;
	std::string raw = doc->editor.GetText();
	std::vector<std::string> lines = SplitLines(raw);
	int lineCount = static_cast<int>(lines.size());
	bool hadSelection = doc->editor.HasSelection();
	int startLine = 0;
	int endLine = 0;
	int column = 0;
	if (hadSelection)
	{
		TextEditor::Coordinates selectionStart = doc->editor.GetSelectionStart();
		TextEditor::Coordinates selectionEnd = doc->editor.GetSelectionEnd();
		startLine = selectionStart.mLine;
		endLine = selectionEnd.mLine;
		if (selectionEnd.mColumn == 0 && endLine > startLine)
			endLine--;
	}
	else
	{
		TextEditor::Coordinates cursor = doc->editor.GetCursorPosition();
		startLine = endLine = cursor.mLine;
		column = cursor.mColumn;
	}
	startLine = std::clamp(startLine, 0, lineCount - 1);
	endLine = std::clamp(endLine, startLine, lineCount - 1);
	if (direction < 0)
	{
		if (startLine <= 0)
			return;
		std::string previous = lines[startLine - 1];
		lines.erase(lines.begin() + startLine - 1);
		lines.insert(lines.begin() + endLine, previous);
		startLine--;
		endLine--;
	}
	else
	{
		if (endLine + 1 >= lineCount)
			return;
		std::string next = lines[endLine + 1];
		lines.erase(lines.begin() + endLine + 1);
		lines.insert(lines.begin() + startLine, next);
		startLine++;
		endLine++;
	}
	std::string newRaw = JoinLines(lines);
	ApplyEditorText(doc->editor, newRaw);
	int tab = doc->editor.GetTabSize();
	if (hadSelection)
	{
		TextEditor::Coordinates newStart(startLine, 0);
		TextEditor::Coordinates newEnd(endLine, VisualColumnCount(lines[endLine], tab));
		doc->editor.SetSelection(newStart, newEnd);
		doc->editor.SetCursorPosition(newStart);
		doc->editor.SetCursorPosition(newEnd);
	}
	else
	{
		int newColumn = std::clamp(column, 0, VisualColumnCount(lines[startLine], tab));
		doc->editor.SetCursorPosition(TextEditor::Coordinates(startLine, newColumn));
	}
	focusEditor = true;
}

void App::DrawPreferencesModal()
{
	const char* popupId = "Preferences###Preferences";
	if (prefsRequested)
	{
		prefsRequested = false;
		ImGui::OpenPopup(popupId);
		prefsOpen = true;
	}
	if (!prefsOpen)
		return;
	CenterNextWindow();
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	float prefWidth = std::min(580.0f, viewport->WorkSize.x - 24.0f);
	float prefHeight = std::min(555.0f, viewport->WorkSize.y - 24.0f);
	ImGui::SetNextWindowSize(ImVec2(prefWidth, prefHeight), ImGuiCond_Appearing);
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		bool changed = false;
		ImGui::SeparatorText("Appearance");
		if (ImGui::RadioButton("Dark", themeMode == ThemeMode::Dark))
		{
			themeMode = ThemeMode::Dark;
			applyThemePending = true;
		}
		ImGui::SameLine();
		if (ImGui::RadioButton("Light", themeMode == ThemeMode::Light))
		{
			themeMode = ThemeMode::Light;
			applyThemePending = true;
		}
		ImGui::SameLine();
		if (ImGui::RadioButton("System (auto)", themeMode == ThemeMode::System))
		{
			themeMode = ThemeMode::System;
			applyThemePending = true;
		}
		ImGui::SeparatorText("Editor");
		changed |= ImGui::SliderInt("Font size", &editorFontSize, 10, 36);
		int tabOptions[3] = { 2, 4, 8 };
		std::string currentTab = std::to_string(tabSize);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Tab size");
		ImGui::SameLine(180.0f);
		ImGui::SetNextItemWidth(120.0f);
		if (ImGui::BeginCombo("##prefstabsize", currentTab.c_str()))
		{
			for (int option : tabOptions)
			{
				bool selected = tabSize == option;
				if (ImGui::Selectable(std::to_string(option).c_str(), selected))
				{
					tabSize = option;
					changed = true;
				}
				if (selected)
					ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}
		changed |= ImGui::Checkbox("Insert spaces instead of tabs", &useSpaces);
		changed |= ImGui::Checkbox("Word wrap", &wordWrap);
		changed |= ImGui::Checkbox("Show line numbers", &showLineNumbers);
		changed |= ImGui::Checkbox("Show whitespace", &showWhitespace);
		changed |= ImGui::Checkbox("Auto-close brackets and quotes", &autoCloseBrackets);
		changed |= ImGui::Checkbox("Highlight matching brackets", &bracketMatching);
		ImGui::SeparatorText("Auto-save");
		changed |= ImGui::Checkbox("Auto-save modified files", &autoSaveEnabled);
		ImGui::BeginDisabled(!autoSaveEnabled);
		changed |= ImGui::SliderInt("Interval (seconds)", &autoSaveInterval, 5, 300);
		ImGui::EndDisabled();
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 520.0f);
		ImGui::TextDisabled("Unsaved tabs and modified buffers are also backed up periodically for crash recovery.");
		ImGui::PopTextWrapPos();
		if (changed)
			ApplyEditorSettings();
		ImGui::Spacing();
		bool closePressed = ImGui::Button("Close", ImVec2(110.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			closePressed = true;
		if (closePressed)
		{
			prefsOpen = false;
			ImGui::CloseCurrentPopup();
			SaveConfig();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		prefsOpen = false;
	}
}

void App::DrawFindInFilesModal()
{
	const char* popupId = "Find in Files###FindInFiles";
	if (findInFiles.requested)
	{
		findInFiles.requested = false;
		ImGui::OpenPopup(popupId);
		findInFiles.open = true;
		findInFiles.focusFind = true;
	}
	if (!findInFiles.open)
		return;
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	float width = std::min(920.0f, viewport->WorkSize.x - 60.0f);
	float height = std::min(650.0f, viewport->WorkSize.y - 60.0f);
	ImVec2 center(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f, viewport->WorkPos.y + viewport->WorkSize.y * 0.5f);
	ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Appearing);
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_NoSavedSettings))
	{
		float labelWidth = 86.0f;
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Folder");
		ImGui::SameLine(labelWidth);
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint("##fiffolder", "Folder to search", findInFiles.folder, sizeof(findInFiles.folder));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Find");
		ImGui::SameLine(labelWidth);
		ImGui::SetNextItemWidth(360.0f);
		if (findInFiles.focusFind)
		{
			ImGui::SetKeyboardFocusHere();
			findInFiles.focusFind = false;
		}
		bool findEnter = ImGui::InputTextWithHint("##fiffind", "Search text or pattern", findInFiles.findBuf, sizeof(findInFiles.findBuf), ImGuiInputTextFlags_EnterReturnsTrue);
		ImGui::SameLine();
		ImGui::Checkbox("Aa", &findInFiles.matchCase);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Match case");
		ImGui::SameLine();
		ImGui::Checkbox("Regex", &findInFiles.useRegex);
		if (ImGui::IsItemHovered())
			ImGui::SetTooltip("Regular expression");
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Replace");
		ImGui::SameLine(labelWidth);
		ImGui::SetNextItemWidth(360.0f);
		ImGui::InputTextWithHint("##fifreplace", "Replacement", findInFiles.replaceBuf, sizeof(findInFiles.replaceBuf));
		ImGui::SameLine();
		ImGui::Checkbox("Whole word", &findInFiles.wholeWord);
		ImGui::SameLine();
		ImGui::Checkbox("Include subfolders", &findInFiles.includeSubdirs);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted("Filter");
		ImGui::SameLine(labelWidth);
		ImGui::SetNextItemWidth(260.0f);
		ImGui::InputTextWithHint("##fiffilter", "*.cpp;*.h;*.py", findInFiles.filterBuf, sizeof(findInFiles.filterBuf));
		ImGui::SameLine();
		ImGui::TextDisabled("Semicolon-separated wildcards, * for all files");
		ImGui::Spacing();
		if (ImGui::Button("Find All", ImVec2(110.0f, 0.0f)) || findEnter)
			RunFindInFiles(false);
		ImGui::SameLine();
		if (ImGui::Button("Replace All", ImVec2(120.0f, 0.0f)))
			RunFindInFiles(true);
		ImGui::SameLine();
		bool closePressed = ImGui::Button("Close", ImVec2(90.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			closePressed = true;
		if (!findInFiles.info.empty())
		{
			ImGui::SameLine(0.0f, 14.0f);
			ImGui::PushStyleColor(ImGuiCol_Text, ColorToVec4(findInFiles.infoError ? Theme::ErrorColor() : ImGui::GetColorU32(ImGuiCol_TextDisabled)));
			ImGui::TextUnformatted(findInFiles.info.c_str());
			ImGui::PopStyleColor();
		}
		ImGui::BeginChild("##fifresults", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
		int openResult = -1;
		for (int i = 0; i < static_cast<int>(findInFiles.results.size()); ++i)
		{
			const FindInFilesResult& result = findInFiles.results[i];
			std::string label = FileName(result.path) + ":" + std::to_string(result.line) + "   " + result.preview;
			label += "##fifrow" + std::to_string(i);
			if (ImGui::Selectable(label.c_str(), false))
				openResult = i;
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
				ImGui::SetTooltip("%s:%d", result.path.c_str(), result.line);
		}
		if (findInFiles.results.empty() && findInFiles.info.empty())
			ImGui::TextDisabled("Results appear here.");
		ImGui::EndChild();
		if (openResult >= 0)
		{
			FindInFilesResult result = findInFiles.results[openResult];
			Document* doc = OpenPath(result.path, true);
			if (doc != nullptr)
			{
				std::string raw = doc->editor.GetText();
				int tab = doc->editor.GetTabSize();
				size_t selectionStart = std::min(result.start, raw.size());
				size_t selectionEnd = std::min(result.start + result.length, raw.size());
				TextEditor::Coordinates start = OffsetToCoordinates(raw, selectionStart, tab);
				TextEditor::Coordinates end = OffsetToCoordinates(raw, selectionEnd, tab);
				doc->editor.SetSelection(start, end);
				doc->editor.SetCursorPosition(start);
				doc->editor.SetCursorPosition(end);
				focusEditor = true;
			}
			closePressed = true;
		}
		if (closePressed)
		{
			findInFiles.open = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		findInFiles.open = false;
	}
}

void App::UpdateWindowTitle()
{
	std::string title = kAppName;
	Document* doc = Active();
	if (doc != nullptr)
	{
		title = doc->title + (doc->dirty ? " *" : "") + " - " + kAppName;
	}
	if (title != lastWindowTitle)
	{
		lastWindowTitle = title;
		SetWindowTitle(title.c_str());
	}
}

void App::Render()
{
	double now = ImGui::GetTime();
	if (applyThemePending)
	{
		applyThemePending = false;
		darkTheme = ResolveDarkTheme();
		ApplyThemeAndPalettes();
		lastSystemThemeCheck = now;
	}
	else if (themeMode == ThemeMode::System && now - lastSystemThemeCheck >= 2.0)
	{
		lastSystemThemeCheck = now;
		bool detected = DetectSystemDarkTheme();
		if (detected != darkTheme)
		{
			darkTheme = detected;
			ApplyThemeAndPalettes();
		}
	}
	if (now - lastBackupTime >= 3.0)
	{
		lastBackupTime = now;
		SaveConfig();
	}
	if (now - lastAutoSaveTime >= static_cast<double>(autoSaveInterval))
	{
		lastAutoSaveTime = now;
		AutoSaveTick(now);
	}
	CheckExternalChanges(now);
	ProcessDeferredDialog();
	if (!ModalActive())
		HandleShortcuts();
	DrawMainWindow();
	DrawModals();
	UpdateWindowTitle();
}

void App::DrawMainWindow()
{
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_WindowBg, ColorToVec4(Theme::ChromeBackground()));
	ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
		ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
		ImGuiWindowFlags_NoSavedSettings;
	ImGui::Begin("##root", nullptr, flags);
	ImGui::PopStyleColor();

	DrawMenus();
	DrawToolbar();
	DrawTabs();
	if (Active() != nullptr && findState.open)
		DrawFindBar();
	float editorHeight = ImGui::GetContentRegionAvail().y - kStatusBarHeight;
	if (editorHeight < 0.0f)
		editorHeight = 0.0f;
	DrawEditorArea(editorHeight);
	DrawStatusBar(kStatusBarHeight);

	ImGui::End();
	ImGui::PopStyleVar(3);
}

void App::DrawMenus()
{
	if (!ImGui::BeginMenuBar())
		return;
	if (ImGui::BeginMenu("File"))
	{
		Document* doc = Active();
		if (ImGui::MenuItem("New", "Ctrl+N"))
			NewDocument();
		if (ImGui::MenuItem("Open...", "Ctrl+O"))
			RequestOpenDialog();
		if (ImGui::BeginMenu("Open Recent"))
		{
			std::vector<std::string> recents = recentFiles;
			if (recents.empty())
			{
				ImGui::MenuItem("No recent files", nullptr, false, false);
			}
			else
			{
				for (size_t i = 0; i < recents.size(); ++i)
				{
					std::string label = FileName(recents[i]);
					if (label.empty())
						label = recents[i];
					label += "##recent" + std::to_string(i);
					if (ImGui::MenuItem(label.c_str()))
						OpenRecent(recents[i]);
					if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
						ImGui::SetTooltip("%s", recents[i].c_str());
				}
				ImGui::Separator();
				if (ImGui::MenuItem("Clear Recent Files"))
					recentFiles.clear();
			}
			ImGui::EndMenu();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Save", "Ctrl+S", false, doc != nullptr))
			SaveDocument(doc, AfterSave::None);
		if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, doc != nullptr))
			RequestSaveAs(doc, AfterSave::None);
		if (ImGui::MenuItem("Reload from Disk", nullptr, false, doc != nullptr && !doc->path.empty()))
			RequestReloadDocument(doc);
		ImGui::Separator();
		if (ImGui::MenuItem("Export as HTML...", nullptr, false, doc != nullptr))
			RequestExportDialog(doc, DialogPurpose::ExportHtml);
		if (ImGui::MenuItem("Export as PDF...", nullptr, false, doc != nullptr))
			RequestExportDialog(doc, DialogPurpose::ExportPdf);
		if (ImGui::MenuItem("Print...", "Ctrl+P", false, doc != nullptr))
			PrintDocument(doc);
		ImGui::Separator();
		if (ImGui::MenuItem("Close", "Ctrl+W", false, doc != nullptr))
			RequestCloseDocument(doc);
		if (ImGui::MenuItem("Close All"))
			RequestCloseAll();
		ImGui::Separator();
		if (ImGui::MenuItem("Exit", "Alt+F4"))
			RequestExit();
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Edit"))
	{
		Document* doc = Active();
		bool hasDoc = doc != nullptr;
		bool hasSelection = doc != nullptr && doc->editor.HasSelection();
		if (ImGui::MenuItem("Undo", "Ctrl+Z", false, hasDoc && doc->editor.CanUndo()))
		{
			doc->editor.Undo();
			focusEditor = true;
		}
		if (ImGui::MenuItem("Redo", "Ctrl+Y", false, hasDoc && doc->editor.CanRedo()))
		{
			doc->editor.Redo();
			focusEditor = true;
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Cut", "Ctrl+X", false, hasSelection))
		{
			doc->editor.Cut();
			focusEditor = true;
		}
		if (ImGui::MenuItem("Copy", "Ctrl+C", false, hasSelection))
		{
			doc->editor.Copy();
			focusEditor = true;
		}
		if (ImGui::MenuItem("Paste", "Ctrl+V", false, hasDoc))
		{
			doc->editor.Paste();
			focusEditor = true;
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Select All", "Ctrl+A", false, hasDoc))
		{
			doc->editor.SelectAll();
			focusEditor = true;
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Find...", "Ctrl+F", false, hasDoc))
			OpenFind(false);
		if (ImGui::MenuItem("Replace...", "Ctrl+H", false, hasDoc))
			OpenFind(true);
		if (ImGui::MenuItem("Find in Files...", "Ctrl+Shift+F", false, hasDoc))
			OpenFindInFiles();
		if (ImGui::MenuItem("Go To...", "Ctrl+G", false, hasDoc))
			RequestGoTo();
		ImGui::Separator();
		if (ImGui::MenuItem("Toggle Comment", "Ctrl+/", false, hasDoc))
			ToggleComment(doc);
		if (ImGui::MenuItem("Duplicate Line / Selection", "Ctrl+D", false, hasDoc))
			DuplicateSelectionOrLine(doc);
		if (ImGui::MenuItem("Move Line Up", "Alt+Up", false, hasDoc))
			MoveSelectedLines(doc, -1);
		if (ImGui::MenuItem("Move Line Down", "Alt+Down", false, hasDoc))
			MoveSelectedLines(doc, 1);
		if (ImGui::MenuItem("Add Cursor Above", "Ctrl+Alt+Up", false, hasDoc))
		{
			doc->editor.AddCursorAbove();
			focusEditor = true;
		}
		if (ImGui::MenuItem("Add Cursor Below", "Ctrl+Alt+Down", false, hasDoc))
		{
			doc->editor.AddCursorBelow();
			focusEditor = true;
		}
		ImGui::Separator();
		if (ImGui::BeginMenu("End of Line", hasDoc))
		{
			if (ImGui::MenuItem("Unix (LF)", nullptr, hasDoc && !doc->crlf))
			{
				if (doc->crlf)
				{
					doc->crlf = false;
					doc->dirty = (doc->editor.GetText() != doc->savedText) || doc->crlf != doc->savedCrlf || doc->encoding != doc->savedEncoding;
					SetStatus("Line endings set to Unix (LF)", 0);
				}
			}
			if (ImGui::MenuItem("Windows (CRLF)", nullptr, hasDoc && doc->crlf))
			{
				if (!doc->crlf)
				{
					doc->crlf = true;
					doc->dirty = (doc->editor.GetText() != doc->savedText) || doc->crlf != doc->savedCrlf || doc->encoding != doc->savedEncoding;
					SetStatus("Line endings set to Windows (CRLF)", 0);
				}
			}
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Encoding", hasDoc))
		{
			const TextEncoding encodings[] = { TextEncoding::Utf8, TextEncoding::Utf8Bom, TextEncoding::Utf16LE, TextEncoding::Utf16BE, TextEncoding::Latin1 };
			for (TextEncoding encoding : encodings)
			{
				bool selected = hasDoc && doc->encoding == encoding;
				if (ImGui::MenuItem(EncodingName(encoding), nullptr, selected, hasDoc))
					SetDocumentEncoding(doc, encoding);
			}
			ImGui::EndMenu();
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("View"))
	{
		Document* doc = Active();
		bool hasDoc = doc != nullptr;
		if (ImGui::MenuItem("Zoom In", "Ctrl+=", false, hasDoc))
			ZoomBy(0.1f);
		if (ImGui::MenuItem("Zoom Out", "Ctrl+-", false, hasDoc))
			ZoomBy(-0.1f);
		if (ImGui::MenuItem("Reset Zoom", "Ctrl+0", false, hasDoc))
			SetZoom(1.0f);
		ImGui::Separator();
		if (ImGui::MenuItem("Show Whitespace", nullptr, showWhitespace))
		{
			showWhitespace = !showWhitespace;
			ApplyEditorSettings();
		}
		if (ImGui::MenuItem("Word Wrap", nullptr, wordWrap))
		{
			wordWrap = !wordWrap;
			ApplyEditorSettings();
		}
		if (ImGui::MenuItem("Show Line Numbers", nullptr, showLineNumbers))
		{
			showLineNumbers = !showLineNumbers;
			ApplyEditorSettings();
		}
		ImGui::Separator();
		if (ImGui::MenuItem("Split View", nullptr, splitEnabled))
		{
			if (!splitEnabled)
			{
				if (docs.size() < 2)
				{
					SetStatus("Open at least two files to use Split View", 2);
				}
				else
				{
					splitEnabled = true;
					focusPane = 0;
					focusEditor = true;
					EnsureSplitValid();
				}
			}
			else
			{
				splitEnabled = false;
				splitDoc = nullptr;
				focusPane = 0;
			}
		}
		ImGui::Separator();
		if (ImGui::BeginMenu("Theme"))
		{
			if (ImGui::MenuItem("Dark", nullptr, themeMode == ThemeMode::Dark))
			{
				themeMode = ThemeMode::Dark;
				applyThemePending = true;
			}
			if (ImGui::MenuItem("Light", nullptr, themeMode == ThemeMode::Light))
			{
				themeMode = ThemeMode::Light;
				applyThemePending = true;
			}
			ImGui::Separator();
			if (ImGui::MenuItem("System (auto)", nullptr, themeMode == ThemeMode::System))
			{
				themeMode = ThemeMode::System;
				applyThemePending = true;
			}
			ImGui::EndMenu();
		}
		bool isFullscreen = IsWindowFullscreen();
		if (ImGui::MenuItem("Toggle Fullscreen", "F11", isFullscreen))
			fullscreenRequested = true;
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Language"))
	{
		Document* doc = Active();
		const auto& languages = GetLanguages();
		for (int i = 0; i < static_cast<int>(languages.size()); ++i)
		{
			bool selected = doc != nullptr && doc->languageId == languages[i].id;
			if (ImGui::MenuItem(languages[i].name.c_str(), nullptr, selected, doc != nullptr))
				SetDocumentLanguage(doc, languages[i].id);
			if (i == 0)
				ImGui::Separator();
		}
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Settings"))
	{
		if (ImGui::MenuItem("Preferences...", "Ctrl+,"))
			prefsRequested = true;
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("Help"))
	{
		if (ImGui::MenuItem("Keyboard Shortcuts"))
			shortcutsRequested = true;
		if (ImGui::MenuItem("About Notepadd"))
			aboutRequested = true;
		ImGui::EndMenu();
	}
	ImGui::EndMenuBar();
}

void App::DrawToolbar()
{
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ColorToVec4(Theme::ChromeBackground()));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 6.0f));
	ImGui::BeginChild("##toolbar", ImVec2(0.0f, 40.0f), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	Document* doc = Active();
	bool hasDoc = doc != nullptr;
	bool hasSelection = hasDoc && doc->editor.HasSelection();

	auto toolButton = [](const char* id, const char* icon, const char* tooltip, bool enabled, bool active) -> bool {
		if (active)
			ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
		ImGui::BeginDisabled(!enabled);
		ImGui::PushID(id);
		bool clicked = ImGui::Button(icon, ImVec2(34.0f, 28.0f));
		ImGui::PopID();
		ImGui::EndDisabled();
		if (active)
			ImGui::PopStyleColor();
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s", tooltip);
		ImGui::SameLine(0.0f, 4.0f);
		return clicked;
	};
	auto toolbarSeparator = []() {
		ImGui::SameLine(0.0f, 8.0f);
		ImVec2 position = ImGui::GetCursorScreenPos();
		ImGui::GetWindowDrawList()->AddLine(ImVec2(position.x, position.y + 4.0f), ImVec2(position.x, position.y + 24.0f), Theme::BorderColor(), 1.0f);
		ImGui::Dummy(ImVec2(1.0f, 28.0f));
		ImGui::SameLine(0.0f, 12.0f);
	};

	if (toolButton("new", ICON_FA_FILE, "New (Ctrl+N)", true, false))
		NewDocument();
	if (toolButton("open", ICON_FA_FOLDER_OPEN, "Open (Ctrl+O)", true, false))
		RequestOpenDialog();
	if (toolButton("save", ICON_FA_FLOPPY_DISK, "Save (Ctrl+S)", hasDoc, false))
		SaveDocument(doc, AfterSave::None);
	toolbarSeparator();
	if (toolButton("undo", ICON_FA_ARROW_ROTATE_LEFT, "Undo (Ctrl+Z)", hasDoc && doc->editor.CanUndo(), false))
	{
		doc->editor.Undo();
		focusEditor = true;
	}
	if (toolButton("redo", ICON_FA_ARROW_ROTATE_RIGHT, "Redo (Ctrl+Y)", hasDoc && doc->editor.CanRedo(), false))
	{
		doc->editor.Redo();
		focusEditor = true;
	}
	toolbarSeparator();
	if (toolButton("cut", ICON_FA_SCISSORS, "Cut (Ctrl+X)", hasSelection, false))
	{
		doc->editor.Cut();
		focusEditor = true;
	}
	if (toolButton("copy", ICON_FA_COPY, "Copy (Ctrl+C)", hasSelection, false))
	{
		doc->editor.Copy();
		focusEditor = true;
	}
	if (toolButton("paste", ICON_FA_PASTE, "Paste (Ctrl+V)", hasDoc, false))
	{
		doc->editor.Paste();
		focusEditor = true;
	}
	toolbarSeparator();
	if (toolButton("find", ICON_FA_MAGNIFYING_GLASS, "Find (Ctrl+F)", hasDoc, findState.open && !findState.showReplace))
		OpenFind(false);
	if (toolButton("replace", ICON_FA_RIGHT_LEFT, "Replace (Ctrl+H)", hasDoc, findState.open && findState.showReplace))
		OpenFind(true);
	toolbarSeparator();
	if (toolButton("zoomout", ICON_FA_MAGNIFYING_GLASS_MINUS, "Zoom out (Ctrl+-)", hasDoc, false))
		ZoomBy(-0.1f);
	char zoomLabel[16];
	std::snprintf(zoomLabel, sizeof(zoomLabel), "%d%%", static_cast<int>(std::lround(zoom * 100.0f)));
	ImVec2 zoomSize = ImGui::CalcTextSize(zoomLabel);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (28.0f - zoomSize.y) * 0.5f);
	ImGui::TextUnformatted(zoomLabel);
	ImGui::SameLine(0.0f, 8.0f);
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() - (28.0f - zoomSize.y) * 0.5f);
	if (toolButton("zoomin", ICON_FA_MAGNIFYING_GLASS_PLUS, "Zoom in (Ctrl+=)", hasDoc, false))
		ZoomBy(0.1f);
	toolbarSeparator();
	if (toolButton("whitespace", ICON_FA_PARAGRAPH, "Toggle whitespace", true, showWhitespace))
	{
		showWhitespace = !showWhitespace;
		ApplyEditorSettings();
	}
	if (toolButton("theme", darkTheme ? ICON_FA_SUN : ICON_FA_MOON, darkTheme ? "Switch to light theme" : "Switch to dark theme", true, false))
	{
		darkTheme = !darkTheme;
		themeMode = darkTheme ? ThemeMode::Dark : ThemeMode::Light;
		applyThemePending = true;
	}
	bool isFullscreen = IsWindowFullscreen();
	if (toolButton("fullscreen", isFullscreen ? ICON_FA_COMPRESS : ICON_FA_EXPAND, "Toggle fullscreen (F11)", true, isFullscreen))
		fullscreenRequested = true;
	toolbarSeparator();
	if (toolButton("preferences", ICON_FA_GEAR, "Preferences (Ctrl+,)", true, false))
		prefsRequested = true;

	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void App::DrawTabs()
{
	ImGuiTabBarFlags tabFlags = ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_FittingPolicyScroll;
	if (!ImGui::BeginTabBar("##documenttabs", tabFlags))
	{
		pendingSelect = -1;
		return;
	}
	int selectedByUi = -1;
	Document* closedDoc = nullptr;
	bool newTabClicked = false;
	for (int i = 0; i < static_cast<int>(docs.size()); ++i)
	{
		Document* doc = docs[i].get();
		std::string label;
		if (doc->dirty)
			label = std::string(ICON_FA_CIRCLE) + "  " + doc->title;
		else
			label = doc->title;
		if (doc->externalChange)
			label += std::string("  ") + ICON_FA_ROTATE;
		label += "###doc" + std::to_string(doc->uid);
		ImGuiTabItemFlags itemFlags = 0;
		if (pendingSelect == i)
			itemFlags |= ImGuiTabItemFlags_SetSelected;
		bool open = true;
		if (ImGui::BeginTabItem(label.c_str(), &open, itemFlags))
		{
			selectedByUi = i;
			ImGui::EndTabItem();
		}
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
		{
			if (doc->path.empty())
				ImGui::SetTooltip("%s", doc->title.c_str());
			else if (doc->externalChange)
				ImGui::SetTooltip("%s (changed on disk)", doc->path.c_str());
			else
				ImGui::SetTooltip("%s", doc->path.c_str());
		}
		if (!open)
			closedDoc = doc;
	}
	pendingSelect = -1;
	if (ImGui::TabItemButton(ICON_FA_PLUS, ImGuiTabItemFlags_Trailing | ImGuiTabItemFlags_NoTooltip))
		newTabClicked = true;
	ImGui::EndTabBar();

	if (selectedByUi >= 0 && selectedByUi < static_cast<int>(docs.size()) && selectedByUi != active)
	{
		active = selectedByUi;
		focusEditor = true;
		focusPane = 0;
		findState.info.clear();
		findState.infoError = false;
		EnsureSplitValid();
	}
	if (closedDoc != nullptr)
		RequestCloseDocument(closedDoc);
	if (newTabClicked && pendingMode == PendingMode::None)
		NewDocument();
}

void App::DrawFindBar()
{
	float rowHeight = ImGui::GetFrameHeight();
	float paddingX = 10.0f;
	float paddingY = 6.0f;
	float height = findState.showReplace ? (paddingY * 2.0f + rowHeight * 2.0f + ImGui::GetStyle().ItemSpacing.y) : (paddingY * 2.0f + rowHeight);
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ColorToVec4(Theme::PanelBackground()));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(paddingX, paddingY));
	ImGui::BeginChild("##findbar", ImVec2(0.0f, height), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	ImVec2 windowPos = ImGui::GetWindowPos();
	ImVec2 windowSize = ImGui::GetWindowSize();
	drawList->AddLine(ImVec2(windowPos.x, windowPos.y + windowSize.y - 1.0f), ImVec2(windowPos.x + windowSize.x, windowPos.y + windowSize.y - 1.0f), Theme::BorderColor(), 1.0f);

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Find");
	ImGui::SameLine(0.0f, 10.0f);
	float inputX = ImGui::GetCursorPosX();
	ImGuiInputTextFlags findFlags = ImGuiInputTextFlags_EnterReturnsTrue;
	if (findState.focusFind)
	{
		ImGui::SetKeyboardFocusHere();
		if (findState.selectFind)
			findFlags |= ImGuiInputTextFlags_AutoSelectAll;
		findState.focusFind = false;
		findState.selectFind = false;
	}
	ImGui::SetNextItemWidth(260.0f);
	if (ImGui::InputTextWithHint("##findtext", "Search...", findState.findBuf, sizeof(findState.findBuf), findFlags))
	{
		SearchNext(!ImGui::GetIO().KeyShift);
		findState.focusFind = true;
	}
	ImGui::SameLine(0.0f, 10.0f);
	ImGui::Checkbox("Aa", &findState.matchCase);
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Match case");
	ImGui::SameLine();
	ImGui::Checkbox("Word", &findState.wholeWord);
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Whole word");
	ImGui::SameLine();
	ImGui::Checkbox("Wrap", &findState.wrap);
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Wrap around");
	ImGui::SameLine();
	ImGui::Checkbox(".*", &findState.useRegex);
	if (ImGui::IsItemHovered())
		ImGui::SetTooltip("Regular expression");
	ImGui::SameLine(0.0f, 10.0f);
	if (ImGui::Button("Prev", ImVec2(54.0f, 0.0f)))
	{
		SearchNext(false);
		findState.focusFind = true;
	}
	ImGui::SameLine();
	if (ImGui::Button("Next", ImVec2(54.0f, 0.0f)))
	{
		SearchNext(true);
		findState.focusFind = true;
	}
	ImGui::SameLine();
	bool replaceShown = findState.showReplace;
	if (replaceShown)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyleColorVec4(ImGuiCol_HeaderActive));
	}
	if (ImGui::Button("Replace##togglereplace", ImVec2(78.0f, 0.0f)))
	{
		findState.showReplace = !findState.showReplace;
		if (findState.showReplace)
			findState.focusReplace = true;
	}
	if (replaceShown)
		ImGui::PopStyleColor(2);
	ImGui::SameLine();
	bool closeClicked = ImGui::Button(ICON_FA_XMARK "##closefind", ImVec2(30.0f, 0.0f));
	if (!findState.showReplace && !findState.info.empty())
	{
		ImGui::SameLine(0.0f, 10.0f);
		ImGui::PushStyleColor(ImGuiCol_Text, ColorToVec4(findState.infoError ? Theme::ErrorColor() : ImGui::GetColorU32(ImGuiCol_TextDisabled)));
		ImGui::TextUnformatted(findState.info.c_str());
		ImGui::PopStyleColor();
	}
	if (closeClicked)
	{
		CloseFind();
	}
	else if (findState.showReplace)
	{
		ImGui::SetCursorPosX(inputX);
		ImGuiInputTextFlags replaceFlags = ImGuiInputTextFlags_EnterReturnsTrue;
		if (findState.focusReplace)
		{
			ImGui::SetKeyboardFocusHere();
			findState.focusReplace = false;
		}
		ImGui::SetNextItemWidth(260.0f);
		if (ImGui::InputTextWithHint("##replacetext", "Replace with...", findState.replaceBuf, sizeof(findState.replaceBuf), replaceFlags))
		{
			ReplaceCurrent();
			findState.focusReplace = true;
		}
		ImGui::SameLine(0.0f, 10.0f);
		if (ImGui::Button("Replace##applyreplace", ImVec2(82.0f, 0.0f)))
		{
			ReplaceCurrent();
			findState.focusReplace = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Replace All", ImVec2(98.0f, 0.0f)))
		{
			ReplaceAll();
			findState.focusReplace = true;
		}
		if (!findState.info.empty())
		{
			ImGui::SameLine(0.0f, 10.0f);
			ImGui::PushStyleColor(ImGuiCol_Text, ColorToVec4(findState.infoError ? Theme::ErrorColor() : ImGui::GetColorU32(ImGuiCol_TextDisabled)));
			ImGui::TextUnformatted(findState.info.c_str());
			ImGui::PopStyleColor();
		}
	}
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void App::DrawEditorArea(float height)
{
	EnsureSplitValid();
	Document* leftDoc = LeftDocument();
	if (leftDoc == nullptr)
	{
		ImGui::Dummy(ImVec2(0.0f, height));
		return;
	}
	ImFont* font = gMonoFont != nullptr ? gMonoFont : ImGui::GetFont();
	ImGuiIO& io = ImGui::GetIO();
	float wheel = io.MouseWheel;
	auto updateDirty = [](Document* doc) {
		if (doc->editor.IsTextChanged())
			doc->dirty = (doc->editor.GetText() != doc->savedText) || doc->crlf != doc->savedCrlf || doc->encoding != doc->savedEncoding;
	};

	if (!splitEnabled || splitDoc == nullptr)
	{
		ImVec2 regionPos = ImGui::GetCursorScreenPos();
		float regionWidth = ImGui::GetContentRegionAvail().x;
		bool zooming = io.KeyCtrl && wheel != 0.0f && ImGui::IsMouseHoveringRect(regionPos, ImVec2(regionPos.x + regionWidth, regionPos.y + height));
		if (zooming)
		{
			ZoomBy(wheel * 0.1f);
			io.MouseWheel = 0.0f;
		}
		ImGui::PushFont(font, static_cast<float>(editorFontSize) * zoom);
		if (focusEditor)
		{
			ImGui::SetNextWindowFocus();
			focusEditor = false;
		}
		leftDoc->editor.Render("##editor", ImVec2(0.0f, height), false);
		ImGui::PopFont();
		io.MouseWheel = wheel;
		updateDirty(leftDoc);
		return;
	}

	ImGui::PushStyleColor(ImGuiCol_ChildBg, ColorToVec4(Theme::PanelBackground()));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 3.0f));
	ImGui::BeginChild("##splitheader", ImVec2(0.0f, 26.0f), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::AlignTextToFramePadding();
	ImGui::TextDisabled("Split");
	ImGui::SameLine(0.0f, 10.0f);
	ImGui::SetNextItemWidth(240.0f);
	if (ImGui::BeginCombo("##splitleft", leftDoc->title.c_str()))
	{
		for (int i = 0; i < static_cast<int>(docs.size()); ++i)
		{
			bool selected = (i == active);
			std::string label = docs[i]->title + "##sl" + std::to_string(docs[i]->uid);
			if (ImGui::Selectable(label.c_str(), selected))
			{
				active = i;
				pendingSelect = i;
				focusPane = 0;
				focusEditor = true;
				EnsureSplitValid();
			}
			if (selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine(0.0f, 10.0f);
	ImGui::AlignTextToFramePadding();
	ImGui::TextDisabled("Right");
	ImGui::SameLine(0.0f, 8.0f);
	ImGui::SetNextItemWidth(240.0f);
	if (ImGui::BeginCombo("##splitright", splitDoc->title.c_str()))
	{
		for (auto& item : docs)
		{
			if (item.get() == leftDoc)
				continue;
			bool selected = item.get() == splitDoc;
			std::string label = item->title + "##sr" + std::to_string(item->uid);
			if (ImGui::Selectable(label.c_str(), selected))
			{
				splitDoc = item.get();
				focusEditor = true;
			}
			if (selected)
				ImGui::SetItemDefaultFocus();
		}
		ImGui::EndCombo();
	}
	ImGui::SameLine(0.0f, 12.0f);
	ImGui::TextDisabled(focusPane == 0 ? "Focus: left pane" : "Focus: right pane");
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();

	leftDoc = LeftDocument();
	if (leftDoc == nullptr || splitDoc == nullptr || splitDoc == leftDoc)
	{
		splitEnabled = false;
		splitDoc = nullptr;
		focusPane = 0;
		DrawEditorArea(height - 32.0f);
		return;
	}
	float rowHeight = height - 26.0f - ImGui::GetStyle().ItemSpacing.y;
	if (rowHeight < 40.0f)
		rowHeight = 40.0f;
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ColorToVec4(Theme::EditorBackground()));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::BeginChild("##splitrow", ImVec2(0.0f, rowHeight), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	float totalWidth = ImGui::GetContentRegionAvail().x;
	float gap = 4.0f;
	float leftWidth = std::max(80.0f, static_cast<float>(floor((totalWidth - gap) * 0.5)));
	float rightWidth = std::max(80.0f, totalWidth - gap - leftWidth);
	ImVec2 origin = ImGui::GetCursorScreenPos();
	ImVec2 leftMin(origin.x, origin.y);
	ImVec2 leftMax(origin.x + leftWidth, origin.y + rowHeight);
	ImVec2 rightMin(origin.x + leftWidth + gap, origin.y);
	ImVec2 rightMax(origin.x + totalWidth, origin.y + rowHeight);
	bool mouseClicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
	if (mouseClicked)
	{
		if (ImGui::IsMouseHoveringRect(leftMin, leftMax) && !ImGui::IsMouseHoveringRect(rightMin, rightMax))
			focusPane = 0;
		else if (ImGui::IsMouseHoveringRect(rightMin, rightMax))
			focusPane = 1;
	}
	bool zooming = io.KeyCtrl && wheel != 0.0f && ImGui::IsMouseHoveringRect(leftMin, rightMax);
	if (zooming)
	{
		ZoomBy(wheel * 0.1f);
		io.MouseWheel = 0.0f;
	}
	ImGui::PushFont(font, static_cast<float>(editorFontSize) * zoom);
	bool wantFocus = focusEditor;
	focusEditor = false;
	if (wantFocus && focusPane == 0)
		ImGui::SetNextWindowFocus();
	leftDoc->editor.Render("##editorleft", ImVec2(leftWidth, rowHeight), false);
	updateDirty(leftDoc);
	ImGui::SameLine(0.0f, gap);
	if (wantFocus && focusPane == 1)
		ImGui::SetNextWindowFocus();
	splitDoc->editor.Render("##editorright", ImVec2(rightWidth, rowHeight), false);
	updateDirty(splitDoc);
	ImGui::PopFont();
	io.MouseWheel = wheel;
	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void App::DrawStatusBar(float height)
{
	Document* doc = Active();
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ColorToVec4(Theme::ChromeBackground()));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 0.0f));
	ImGui::BeginChild("##statusbar", ImVec2(0.0f, height), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	ImVec2 windowPos = ImGui::GetWindowPos();
	ImVec2 windowSize = ImGui::GetWindowSize();
	drawList->AddLine(ImVec2(windowPos.x, windowPos.y), ImVec2(windowPos.x + windowSize.x, windowPos.y), Theme::BorderColor(), 1.0f);

	float lineHeight = ImGui::GetTextLineHeight();
	float textY = windowPos.y + (height - lineHeight) * 0.5f;
	float leftX = windowPos.x + 10.0f;
	float rightX = windowPos.x + windowSize.x - 10.0f;

	std::string rightText;
	if (doc != nullptr)
	{
		TextEditor::Coordinates cursor = doc->editor.GetCursorPosition();
		char buffer[64];
		std::snprintf(buffer, sizeof(buffer), "Ln %d, Col %d", cursor.mLine + 1, cursor.mColumn + 1);
		rightText += buffer;
		const auto& languages = GetLanguages();
		int languageIndex = FindLanguageIndex(doc->languageId);
		rightText += "  |  " + languages[languageIndex].name;
		rightText += "  |  ";
		rightText += EncodingName(doc->encoding);
		rightText += doc->crlf ? "  |  Windows (CRLF)" : "  |  Unix (LF)";
		if (doc->dirty)
			rightText += "  |  Modified";
		std::snprintf(buffer, sizeof(buffer), "  |  %d%%", static_cast<int>(std::lround(zoom * 100.0f)));
		rightText += buffer;
	}

	ImU32 muted = ImGui::GetColorU32(ImGuiCol_TextDisabled);
	ImU32 normal = ImGui::GetColorU32(ImGuiCol_Text);
	float rightStart = rightX;
	if (!rightText.empty())
	{
		ImVec2 rightSize = ImGui::CalcTextSize(rightText.c_str());
		rightStart = rightX - rightSize.x;
		drawList->AddText(ImVec2(rightStart, textY), muted, rightText.c_str());
	}

	std::string leftText;
	ImU32 leftColor = muted;
	double now = ImGui::GetTime();
	if (!statusMessage.empty() && now - statusTime < 4.0)
	{
		leftText = statusMessage;
		if (statusKind == 1)
			leftColor = Theme::SuccessColor();
		else if (statusKind == 2)
			leftColor = Theme::ErrorColor();
		else
			leftColor = normal;
	}
	else if (doc != nullptr)
	{
		leftText = doc->path.empty() ? doc->title : doc->path;
	}
	if (!leftText.empty())
	{
		float clipRight = rightText.empty() ? rightX : rightStart - 14.0f;
		drawList->PushClipRect(ImVec2(windowPos.x, windowPos.y), ImVec2(clipRight, windowPos.y + height), true);
		drawList->AddText(ImVec2(leftX, textY), leftColor, leftText.c_str());
		drawList->PopClipRect();
	}

	ImGui::EndChild();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
}

void App::HandleDialogResult(const std::string& chosenPath)
{
	Document* targetDoc = dialogDoc;
	AfterSave after = dialogAfter;
	DialogPurpose purpose = dialogPurpose;
	dialogPurpose = DialogPurpose::Open;
	dialogDoc = nullptr;
	dialogAfter = AfterSave::None;
	if (purpose == DialogPurpose::Open)
	{
		OpenPath(chosenPath, true);
		return;
	}
	if (targetDoc == nullptr || IndexOf(targetDoc) < 0)
		return;
	if (purpose == DialogPurpose::SaveDoc)
	{
		if (WriteDocument(targetDoc, chosenPath))
			FinishAfterSave(targetDoc, after);
	}
	else if (purpose == DialogPurpose::ExportHtml)
	{
		ExportHtmlFile(targetDoc, chosenPath);
	}
	else if (purpose == DialogPurpose::ExportPdf)
	{
		ExportPdfFile(targetDoc, chosenPath);
	}
}

void App::DrawModals()
{
	DrawConfirmModal();
	DrawGoToModal();
	DrawErrorModal();
	DrawAboutModal();
	DrawShortcutsModal();
	DrawPreferencesModal();
	DrawFindInFilesModal();

	if (fileDialog.IsActive())
	{
		std::string chosenPath;
		if (fileDialog.Draw(chosenPath))
		{
			HandleDialogResult(chosenPath);
		}
		else if (!fileDialog.IsActive())
		{
			dialogPurpose = DialogPurpose::Open;
			dialogDoc = nullptr;
			dialogAfter = AfterSave::None;
		}
	}
	else
	{
		dialogPurpose = DialogPurpose::Open;
		dialogDoc = nullptr;
		dialogAfter = AfterSave::None;
	}
}

void App::DrawConfirmModal()
{
	if (pendingMode == PendingMode::None)
		return;
	const char* popupId = pendingMode == PendingMode::ReloadDoc ? "Reload from Disk###ConfirmClose" : "Unsaved Changes###ConfirmClose";
	if (!confirmPopupOpen)
	{
		ImGui::OpenPopup(popupId);
		confirmPopupOpen = true;
	}
	CenterNextWindow();
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		Document* doc = pendingDoc;
		PendingMode mode = pendingMode;
		bool savePressed = false;
		bool discardPressed = false;
		bool cancelPressed = false;
		bool reloadPressed = false;
		if (mode == PendingMode::ReloadDoc)
		{
			if (doc != nullptr)
			{
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 460.0f);
				ImGui::Text("Reload \"%s\" from disk?", doc->title.c_str());
				ImGui::TextDisabled("Unsaved changes in this tab will be lost. %s", doc->path.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::Dummy(ImVec2(1.0f, 4.0f));
			float buttonWidth = 120.0f;
			if (ImGui::Button("Reload", ImVec2(buttonWidth, 0.0f)))
				reloadPressed = true;
			ImGui::SameLine();
			if (ImGui::Button("Cancel", ImVec2(buttonWidth, 0.0f)))
				cancelPressed = true;
		}
		else
		{
			if (doc != nullptr)
			{
				const char* suffix = mode == PendingMode::Exit ? "before exiting?" : (mode == PendingMode::CloseAll ? "before closing all documents?" : "before closing?");
				ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 460.0f);
				ImGui::Text("Save changes to \"%s\" %s", doc->title.c_str(), suffix);
				ImGui::TextDisabled("%s", doc->path.empty() ? "This document has not been saved yet." : doc->path.c_str());
				ImGui::PopTextWrapPos();
			}
			ImGui::Dummy(ImVec2(1.0f, 4.0f));
			float firstWidth = 104.0f;
			float secondWidth = 116.0f;
			float totalWidth = firstWidth + secondWidth + firstWidth + ImGui::GetStyle().ItemSpacing.x * 2.0f;
			float available = ImGui::GetContentRegionAvail().x;
			if (available > totalWidth)
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (available - totalWidth));
			if (ImGui::Button("Save", ImVec2(firstWidth, 0.0f)))
				savePressed = true;
			ImGui::SameLine();
			if (ImGui::Button("Don't Save", ImVec2(secondWidth, 0.0f)))
				discardPressed = true;
			ImGui::SameLine();
			if (ImGui::Button("Cancel", ImVec2(firstWidth, 0.0f)))
				cancelPressed = true;
		}
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			cancelPressed = true;
		if (savePressed || discardPressed || cancelPressed || reloadPressed)
		{
			pendingDoc = nullptr;
			pendingMode = PendingMode::None;
			confirmPopupOpen = false;
			ImGui::CloseCurrentPopup();
			if (reloadPressed && doc != nullptr)
				ReloadDocumentFromDisk(doc);
			else if (savePressed && doc != nullptr)
				SaveDocument(doc, ToAfterSave(mode));
			else if (discardPressed && doc != nullptr)
				HandleDiscard(doc, mode);
			else if (cancelPressed && doc != nullptr)
				pendingSelect = IndexOf(doc);
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		confirmPopupOpen = false;
	}
}

void App::DrawGoToModal()
{
	const char* popupId = "Go To Line###GoTo";
	if (goTo.requested)
	{
		ImGui::OpenPopup(popupId);
		goTo.requested = false;
		goTo.open = true;
		goTo.focus = true;
	}
	if (!goTo.open)
		return;
	CenterNextWindow();
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		Document* doc = Active();
		int total = doc != nullptr ? std::max(1, doc->editor.GetTotalLines()) : 1;
		char header[64];
		std::snprintf(header, sizeof(header), "Line number (1 - %d):", total);
		ImGui::TextUnformatted(header);
		if (goTo.focus)
		{
			ImGui::SetKeyboardFocusHere();
			goTo.focus = false;
		}
		ImGui::SetNextItemWidth(180.0f);
		bool enterPressed = ImGui::InputInt("##gotoline", &goTo.line, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
		ImGui::Spacing();
		bool goPressed = enterPressed;
		if (ImGui::Button("Go", ImVec2(86.0f, 0.0f)))
			goPressed = true;
		ImGui::SameLine();
		bool cancelPressed = ImGui::Button("Cancel", ImVec2(86.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			cancelPressed = true;
		if (goPressed && !cancelPressed)
		{
			if (doc != nullptr)
			{
				int line = std::clamp(goTo.line, 1, total);
				doc->editor.SetCursorPosition(TextEditor::Coordinates(line - 1, 0));
				focusEditor = true;
			}
			goTo.open = false;
			goTo.focus = false;
			ImGui::CloseCurrentPopup();
		}
		else if (cancelPressed)
		{
			goTo.open = false;
			goTo.focus = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		goTo.open = false;
	}
}

void App::DrawErrorModal()
{
	const char* popupId = "Error###Error";
	if (errorModal.requested)
	{
		errorModal.requested = false;
		if (!errorModal.open)
		{
			ImGui::OpenPopup(popupId);
			errorModal.open = true;
		}
	}
	if (!errorModal.open)
		return;
	CenterNextWindow();
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 420.0f);
		ImGui::TextUnformatted(errorModal.title.c_str());
		ImGui::Separator();
		ImGui::TextUnformatted(errorModal.body.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Dummy(ImVec2(1.0f, 4.0f));
		bool okPressed = ImGui::Button("OK", ImVec2(100.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
			okPressed = true;
		if (okPressed)
		{
			errorModal.open = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		errorModal.open = false;
	}
}

void App::DrawAboutModal()
{
	const char* popupId = "About###About";
	if (aboutRequested)
	{
		aboutRequested = false;
		ImGui::OpenPopup(popupId);
		aboutOpen = true;
	}
	if (!aboutOpen)
		return;
	CenterNextWindow();
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		ImFont* titleFont = gUIFont != nullptr ? gUIFont : ImGui::GetFont();
		ImGui::PushFont(titleFont, 26.0f);
		ImGui::TextUnformatted(kAppName);
		ImGui::PopFont();
		ImGui::TextDisabled("Version %s", kAppVersion);
		ImGui::Separator();
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 420.0f);
		ImGui::TextUnformatted("A lightweight tabbed text and code editor inspired by Notepad++.");
		ImGui::TextUnformatted("Built with C++17, raylib and Dear ImGui, with syntax highlighting powered by ImGuiColorTextEdit.");
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Text("Dear ImGui %s", ImGui::GetVersion());
		ImGui::TextUnformatted("Renderer: raylib + rlImGui");
		ImGui::Spacing();
		bool closePressed = ImGui::Button("Close", ImVec2(100.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter))
			closePressed = true;
		if (closePressed)
		{
			aboutOpen = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		aboutOpen = false;
	}
}

void App::DrawShortcutsModal()
{
	const char* popupId = "Keyboard Shortcuts###Shortcuts";
	if (shortcutsRequested)
	{
		shortcutsRequested = false;
		ImGui::OpenPopup(popupId);
		shortcutsOpen = true;
	}
	if (!shortcutsOpen)
		return;
	CenterNextWindow();
	if (ImGui::BeginPopupModal(popupId, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
	{
		struct ShortcutRow
		{
			const char* keys;
			const char* action;
		};
		static const ShortcutRow rows[] = {
			{ "Ctrl+N", "New file" },
			{ "Ctrl+O", "Open file" },
			{ "Ctrl+S", "Save" },
			{ "Ctrl+Shift+S", "Save as" },
			{ "Ctrl+W", "Close tab" },
			{ "Ctrl+Z / Ctrl+Y", "Undo / Redo" },
			{ "Ctrl+X / Ctrl+C / Ctrl+V", "Cut / Copy / Paste" },
			{ "Ctrl+A", "Select all" },
			{ "Ctrl+F", "Find" },
			{ "Ctrl+H", "Replace" },
			{ "Ctrl+Shift+F", "Find in Files" },
			{ "F3 / Shift+F3", "Find next / previous" },
			{ "Ctrl+G", "Go to line" },
			{ "Ctrl+/", "Toggle comment" },
			{ "Ctrl+D", "Duplicate line / selection" },
			{ "Alt+Up / Alt+Down", "Move line up / down" },
			{ "Ctrl+Alt+Up / Down", "Add cursor above / below" },
			{ "Ctrl+,", "Preferences" },
			{ "Ctrl+P", "Print" },
			{ "Ctrl+PageDown / Ctrl+Tab", "Next tab" },
			{ "Ctrl+PageUp / Ctrl+Shift+Tab", "Previous tab" },
			{ "Ctrl+= / Ctrl+- / Ctrl+0", "Zoom in / out / reset" },
			{ "Ctrl+Mouse wheel", "Zoom editor" },
			{ "F11", "Toggle fullscreen" },
			{ "Alt+F4", "Exit" },
		};
		float tableHeight = std::min(static_cast<float>(sizeof(rows) / sizeof(rows[0])) * (ImGui::GetTextLineHeightWithSpacing() + 4.0f) + 8.0f, 470.0f);
		if (ImGui::BeginTable("##shortcuts", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_ScrollY, ImVec2(540.0f, tableHeight)))
		{
			ImGui::TableSetupColumn("Shortcut", ImGuiTableColumnFlags_WidthFixed, 210.0f);
			ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableHeadersRow();
			for (const ShortcutRow& row : rows)
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(row.keys);
				ImGui::TableNextColumn();
				ImGui::TextUnformatted(row.action);
			}
			ImGui::EndTable();
		}
		ImGui::Spacing();
		bool closePressed = ImGui::Button("Close", ImVec2(100.0f, 0.0f));
		if (ImGui::IsKeyPressed(ImGuiKey_Escape))
			closePressed = true;
		if (closePressed)
		{
			shortcutsOpen = false;
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
	else if (!ImGui::IsPopupOpen(popupId))
	{
		shortcutsOpen = false;
	}
}
