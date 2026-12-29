#include "document.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace
{
	void AppendUtf8(unsigned int codepoint, std::string& out)
	{
		if (codepoint <= 0x7F)
		{
			out.push_back(static_cast<char>(codepoint));
		}
		else if (codepoint <= 0x7FF)
		{
			out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
			out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
		else if (codepoint <= 0xFFFF)
		{
			out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
			out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
		else
		{
			out.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
			out.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
		}
	}

	bool DecodeUtf8(const std::string& text, size_t& index, unsigned int& codepoint)
	{
		if (index >= text.size())
			return false;
		unsigned char b0 = static_cast<unsigned char>(text[index]);
		if (b0 < 0x80)
		{
			codepoint = b0;
			index += 1;
			return true;
		}
		int extra = 0;
		unsigned int value = 0;
		if ((b0 & 0xE0) == 0xC0)
		{
			extra = 1;
			value = b0 & 0x1F;
		}
		else if ((b0 & 0xF0) == 0xE0)
		{
			extra = 2;
			value = b0 & 0x0F;
		}
		else if ((b0 & 0xF8) == 0xF0)
		{
			extra = 3;
			value = b0 & 0x07;
		}
		else
		{
			index += 1;
			codepoint = 0xFFFD;
			return true;
		}
		if (index + extra >= text.size())
		{
			index = text.size();
			codepoint = 0xFFFD;
			return true;
		}
		for (int i = 1; i <= extra; ++i)
		{
			unsigned char b = static_cast<unsigned char>(text[index + i]);
			if ((b & 0xC0) != 0x80)
			{
				index += 1;
				codepoint = 0xFFFD;
				return true;
			}
			value = (value << 6) | (b & 0x3F);
		}
		index += extra + 1;
		codepoint = value;
		return true;
	}

	bool IsValidUtf8(const std::string& text)
	{
		size_t i = 0;
		while (i < text.size())
		{
			unsigned char b0 = static_cast<unsigned char>(text[i]);
			if (b0 < 0x80)
			{
				++i;
				continue;
			}
			int extra = 0;
			unsigned int value = 0;
			if ((b0 & 0xE0) == 0xC0)
			{
				extra = 1;
				value = b0 & 0x1F;
				if (value < 2)
					return false;
			}
			else if ((b0 & 0xF0) == 0xE0)
			{
				extra = 2;
				value = b0 & 0x0F;
			}
			else if ((b0 & 0xF8) == 0xF0)
			{
				extra = 3;
				value = b0 & 0x07;
				if (value > 4)
					return false;
			}
			else
			{
				return false;
			}
			if (i + extra >= text.size())
				return false;
			for (int k = 1; k <= extra; ++k)
			{
				unsigned char b = static_cast<unsigned char>(text[i + k]);
				if ((b & 0xC0) != 0x80)
					return false;
				value = (value << 6) | (b & 0x3F);
			}
			if ((extra == 2 && value < 0x800) || (extra == 3 && value < 0x10000) || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
				return false;
			i += extra + 1;
		}
		return true;
	}

	void DecodeUtf16(const std::string& raw, size_t offset, bool littleEndian, std::string& out)
	{
		std::vector<unsigned int> units;
		for (size_t i = offset; i + 1 < raw.size(); i += 2)
		{
			unsigned char a = static_cast<unsigned char>(raw[i]);
			unsigned char b = static_cast<unsigned char>(raw[i + 1]);
			unsigned int unit = littleEndian ? (a | (b << 8)) : ((a << 8) | b);
			units.push_back(unit);
		}
		for (size_t i = 0; i < units.size(); ++i)
		{
			unsigned int unit = units[i];
			if (unit >= 0xD800 && unit <= 0xDBFF && i + 1 < units.size() && units[i + 1] >= 0xDC00 && units[i + 1] <= 0xDFFF)
			{
				unsigned int low = units[++i];
				unsigned int codepoint = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
				AppendUtf8(codepoint, out);
			}
			else
			{
				AppendUtf8(unit, out);
			}
		}
	}

	void NormalizeLineEndings(std::string& text, bool& crlf)
	{
		crlf = false;
		bool sawNewline = false;
		std::string normalized;
		normalized.reserve(text.size());
		for (size_t i = 0; i < text.size(); ++i)
		{
			char c = text[i];
			if (c == '\r')
			{
				bool paired = (i + 1 < text.size() && text[i + 1] == '\n');
				if (!sawNewline)
				{
					crlf = paired;
					sawNewline = true;
				}
				normalized.push_back('\n');
				if (paired)
					++i;
			}
			else if (c == '\n')
			{
				if (!sawNewline)
				{
					crlf = false;
					sawNewline = true;
				}
				normalized.push_back('\n');
			}
			else
			{
				normalized.push_back(c);
			}
		}
		text = std::move(normalized);
	}
}

const char* EncodingName(TextEncoding encoding)
{
	switch (encoding)
	{
	case TextEncoding::Utf8:
		return "UTF-8";
	case TextEncoding::Utf8Bom:
		return "UTF-8-BOM";
	case TextEncoding::Utf16LE:
		return "UTF-16 LE";
	case TextEncoding::Utf16BE:
		return "UTF-16 BE";
	case TextEncoding::Latin1:
		return "ISO-8859-1";
	}
	return "UTF-8";
}

Document::Document()
{
	editor.SetShowWhitespaces(false);
	editor.SetTabSize(4);
	editor.SetColorizerEnable(true);
}

bool ReadTextFile(const std::string& path, std::string& out, bool& crlf, TextEncoding& encoding, std::string& error)
{
	std::error_code ec;
	fs::path p(path);
	if (!fs::exists(p, ec))
	{
		error = "File does not exist:\n" + path;
		return false;
	}
	if (!fs::is_regular_file(p, ec))
	{
		error = "Not a regular file:\n" + path;
		return false;
	}
	std::ifstream in(path, std::ios::binary);
	if (!in)
	{
		error = "Cannot open file for reading:\n" + path;
		return false;
	}
	std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	if (in.bad())
	{
		error = "Failed while reading file:\n" + path;
		return false;
	}
	encoding = TextEncoding::Utf8;
	std::string text;
	if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE)
	{
		encoding = TextEncoding::Utf16LE;
		DecodeUtf16(raw, 2, true, text);
	}
	else if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFE && static_cast<unsigned char>(raw[1]) == 0xFF)
	{
		encoding = TextEncoding::Utf16BE;
		DecodeUtf16(raw, 2, false, text);
	}
	else
	{
		if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF && static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF)
		{
			encoding = TextEncoding::Utf8Bom;
			text.assign(raw.begin() + 3, raw.end());
		}
		else
		{
			size_t scan = std::min<size_t>(raw.size(), 8192);
			for (size_t i = 0; i < scan; ++i)
			{
				if (raw[i] == '\0')
				{
					error = "This looks like a binary file and cannot be opened as text:\n" + path;
					return false;
				}
			}
			if (IsValidUtf8(raw))
			{
				encoding = TextEncoding::Utf8;
				text = raw;
			}
			else
			{
				encoding = TextEncoding::Latin1;
				text.reserve(raw.size() * 2);
				for (char c : raw)
					AppendUtf8(static_cast<unsigned char>(c), text);
			}
		}
	}
	NormalizeLineEndings(text, crlf);
	out = std::move(text);
	return true;
}

bool WriteTextFile(const std::string& path, const std::string& text, bool crlf, TextEncoding encoding, std::string& error)
{
	std::string lined;
	lined.reserve(text.size() + text.size() / 16 + 4);
	if (crlf)
	{
		for (char c : text)
		{
			if (c == '\n')
				lined.push_back('\r');
			lined.push_back(c);
		}
	}
	else
	{
		lined = text;
	}
	std::string data;
	data.reserve(lined.size() + 4);
	if (encoding == TextEncoding::Utf8Bom)
	{
		data.append("\xEF\xBB\xBF", 3);
		data += lined;
	}
	else if (encoding == TextEncoding::Utf16LE || encoding == TextEncoding::Utf16BE)
	{
		bool little = encoding == TextEncoding::Utf16LE;
		data.push_back(little ? static_cast<char>(0xFF) : static_cast<char>(0xFE));
		data.push_back(little ? static_cast<char>(0xFE) : static_cast<char>(0xFF));
		size_t index = 0;
		while (index < lined.size())
		{
			unsigned int cp = 0;
			if (!DecodeUtf8(lined, index, cp))
				break;
			if (cp <= 0xFFFF)
			{
				if (little)
				{
					data.push_back(static_cast<char>(cp & 0xFF));
					data.push_back(static_cast<char>((cp >> 8) & 0xFF));
				}
				else
				{
					data.push_back(static_cast<char>((cp >> 8) & 0xFF));
					data.push_back(static_cast<char>(cp & 0xFF));
				}
			}
			else
			{
				unsigned int value = cp - 0x10000;
				unsigned int high = 0xD800 + (value >> 10);
				unsigned int low = 0xDC00 + (value & 0x3FF);
				unsigned int units[2] = { high, low };
				for (unsigned int unit : units)
				{
					if (little)
					{
						data.push_back(static_cast<char>(unit & 0xFF));
						data.push_back(static_cast<char>((unit >> 8) & 0xFF));
					}
					else
					{
						data.push_back(static_cast<char>((unit >> 8) & 0xFF));
						data.push_back(static_cast<char>(unit & 0xFF));
					}
				}
			}
		}
	}
	else if (encoding == TextEncoding::Latin1)
	{
		size_t index = 0;
		while (index < lined.size())
		{
			unsigned int cp = 0;
			if (!DecodeUtf8(lined, index, cp))
				break;
			data.push_back(cp <= 0xFF ? static_cast<char>(cp) : '?');
		}
	}
	else
	{
		data = lined;
	}
	std::ofstream out(path, std::ios::binary | std::ios::trunc);
	if (!out)
	{
		error = "Cannot open file for writing:\n" + path;
		return false;
	}
	out.write(data.data(), static_cast<std::streamsize>(data.size()));
	out.flush();
	if (!out.good())
	{
		error = "Failed to write file:\n" + path;
		return false;
	}
	return true;
}
