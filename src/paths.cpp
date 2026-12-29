#include "paths.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

std::string HomeDir()
{
	const char* home = std::getenv("HOME");
	if (home != nullptr && home[0] != '\0')
		return std::string(home);
	std::error_code ec;
	fs::path p = fs::current_path(ec);
	if (!ec)
		return p.string();
	return ".";
}

std::string ConfigDir()
{
	const char* xdg = std::getenv("XDG_CONFIG_HOME");
	if (xdg != nullptr && xdg[0] != '\0')
		return (fs::path(xdg) / "notepadd").string();
	return (fs::path(HomeDir()) / ".config" / "notepadd").string();
}

std::string NormalizePath(const std::string& path)
{
	std::error_code ec;
	fs::path p(path);
	if (p.is_relative())
	{
		fs::path base = fs::current_path(ec);
		if (!ec)
			p = base / p;
	}
	fs::path normalized = p.lexically_normal();
	std::string result = normalized.string();
	while (result.size() > 1 && result.back() == '/')
		result.pop_back();
	return result;
}

std::string FileName(const std::string& path)
{
	return fs::path(path).filename().string();
}

std::string ParentDir(const std::string& path)
{
	fs::path p = fs::path(path).parent_path();
	if (p.empty())
		return ".";
	return p.string();
}

std::string LowerAscii(std::string text)
{
	for (char& c : text)
	{
		unsigned char u = static_cast<unsigned char>(c);
		if (u >= 'A' && u <= 'Z')
			c = static_cast<char>(u - 'A' + 'a');
	}
	return text;
}

std::string TrimAscii(const std::string& text)
{
	size_t start = 0;
	size_t end = text.size();
	while (start < end && std::isspace(static_cast<unsigned char>(text[start])))
		++start;
	while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])))
		--end;
	return text.substr(start, end - start);
}

std::string FormatFileSize(std::uintmax_t bytes)
{
	static const char* units[] = { "B", "KB", "MB", "GB", "TB" };
	double value = static_cast<double>(bytes);
	int unit = 0;
	while (value >= 1024.0 && unit < 4)
	{
		value /= 1024.0;
		++unit;
	}
	char buffer[48];
	if (unit == 0)
		snprintf(buffer, sizeof(buffer), "%llu B", static_cast<unsigned long long>(bytes));
	else
		snprintf(buffer, sizeof(buffer), "%.1f %s", value, units[unit]);
	return buffer;
}
