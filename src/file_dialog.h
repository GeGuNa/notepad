#pragma once

#include <cstdint>
#include <string>
#include <vector>

class FileDialog
{
public:
	enum class Mode
	{
		Open,
		Save
	};

	void ShowOpen(const std::string& startDir);
	void ShowSave(const std::string& startDir, const std::string& defaultName);
	bool IsActive() const { return active; }
	bool Draw(std::string& outPath);

private:
	struct Entry
	{
		std::string name;
		bool isDir = false;
		std::uintmax_t size = 0;
		std::string modified;
	};

	bool Navigate(const std::string& rawPath);
	bool TryAccept();

	Mode mode = Mode::Open;
	bool active = false;
	bool popupOpened = false;
	bool autoFocusName = false;
	bool overwriteArmed = false;
	std::string dir;
	std::string error;
	std::string confirmPath;
	std::vector<Entry> entries;
	int selected = -1;
	char pathBuf[1024] = {};
	char nameBuf[512] = {};
};
