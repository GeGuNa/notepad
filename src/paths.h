#pragma once

#include <cstdint>
#include <string>

std::string HomeDir();
std::string ConfigDir();
std::string NormalizePath(const std::string& path);
std::string FileName(const std::string& path);
std::string ParentDir(const std::string& path);
std::string LowerAscii(std::string text);
std::string TrimAscii(const std::string& text);
std::string FormatFileSize(std::uintmax_t bytes);
