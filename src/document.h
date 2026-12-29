#pragma once

#include <filesystem>
#include <string>

#include "TextEditor.h"

enum class TextEncoding
{
	Utf8 = 0,
	Utf8Bom = 1,
	Utf16LE = 2,
	Utf16BE = 3,
	Latin1 = 4
};

const char* EncodingName(TextEncoding encoding);

struct Document
{
	int uid = 0;
	TextEditor editor;
	std::string path;
	std::string title;
	std::string languageId = "text";
	bool dirty = false;
	bool crlf = false;
	TextEncoding encoding = TextEncoding::Utf8;
	std::string savedText;
	bool savedCrlf = false;
	TextEncoding savedEncoding = TextEncoding::Utf8;
	std::filesystem::file_time_type diskTimestamp{};
	bool hasDiskTimestamp = false;
	bool externalChange = false;

	Document();
};

bool ReadTextFile(const std::string& path, std::string& out, bool& crlf, TextEncoding& encoding, std::string& error);
bool WriteTextFile(const std::string& path, const std::string& text, bool crlf, TextEncoding encoding, std::string& error);
