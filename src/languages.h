#pragma once

#include <string>
#include <vector>

#include "TextEditor.h"

struct LanguageEntry
{
	std::string id;
	std::string name;
	std::vector<std::string> extensions;
	TextEditor::LanguageDefinition definition;
};

const std::vector<LanguageEntry>& GetLanguages();
int FindLanguageIndex(const std::string& id);
std::string DetectLanguageByPath(const std::string& path);
