#include "Localization.h"
#include "../PathString.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <fstream>



namespace
{
void stripBOM(std::string& line)
{
	if (line.starts_with("\xEF\xBB\xBF"))
		line.erase(0, 3);
}

std::string trim(const std::string& text)
{
	const auto start = text.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return {};
	const auto end = text.find_last_not_of(" \t\r\n");
	return text.substr(start, end - start + 1);
}

// Splits "KEY: "text"" (also Paradox-style "KEY:0 "text"") into key and text. False if the line isn't an entry.
bool parseEntry(const std::string& line, std::string& key, std::string& text)
{
	const auto colon = line.find(':');
	if (colon == std::string::npos)
		return false;
	key = trim(line.substr(0, colon));
	const auto openQuote = line.find('\"', colon);
	const auto closeQuote = line.find_last_of('\"');
	if (key.empty() || openQuote == std::string::npos || closeQuote == openQuote)
		return false;
	text = line.substr(openQuote + 1, closeQuote - openQuote - 1);
	return true;
}

std::string replaceNewlines(std::string text)
{
	for (auto pos = text.find("\\n"); pos != std::string::npos; pos = text.find("\\n", pos + 1))
		text.replace(pos, 2, "\n");
	return text;
}
} // namespace



Localization::Localization(std::filesystem::path theConfigurationFolder): configurationFolder(std::move(theConfigurationFolder))
{
	loadLanguageList();
	loadTranslations();
	loadUserLanguage();
}

void Localization::loadLanguageList()
{
	const auto languagesFile = configurationFolder / "converter_languages.yml";
	std::ifstream langfile(languagesFile);
	if (!langfile.is_open())
	{
		Log(LogLevel::Error) << "No localization found!";
		return;
	}

	std::string line;
	while (std::getline(langfile, line))
	{
		stripBOM(line);
		std::string language;
		std::string languageName;
		if (!parseEntry(line, language, languageName))
			continue;
		if (!language.starts_with("l_") || language.size() < 3)
		{
			Log(LogLevel::Warning) << pathToUTF8(languagesFile) << ": skipping invalid language line: " << line;
			continue;
		}
		language = language.substr(2);
		if (languages.contains(language))
			continue;
		languages.emplace(language, languageName);
		loadedLanguages.emplace_back(language);
	}
}

void Localization::loadTranslations()
{
	for (const auto& fileName: commonItems::GetAllFilesInFolder(configurationFolder))
	{
		if (fileName.extension() != ".yml" || fileName.filename() == "converter_languages.yml")
			continue;

		std::ifstream langfile(configurationFolder / fileName);
		std::string line;
		std::getline(langfile, line);
		stripBOM(line);
		line = trim(line);
		if (!line.starts_with("l_") || !line.ends_with(":") || line.size() < 4)
		{
			Log(LogLevel::Warning) << pathToUTF8(configurationFolder / fileName) << " is not a localization file!";
			continue;
		}
		const auto language = line.substr(2, line.size() - 3);

		while (std::getline(langfile, line))
		{
			if (trim(line).empty() || trim(line).starts_with('#'))
				continue;
			std::string key;
			std::string text;
			if (!parseEntry(line, key, text))
			{
				Log(LogLevel::Warning) << "Invalid localization line in " << pathToUTF8(fileName) << ": " << line;
				continue;
			}
			translations[key][language] = text;
		}
	}
}

void Localization::loadUserLanguage()
{
	std::ifstream userFile(configurationFolder / "fronter-language.txt");
	if (!userFile.is_open())
		return;

	std::string line;
	std::getline(userFile, line);
	stripBOM(line);
	line = trim(line);
	if (!line.starts_with("language="))
		return;

	const auto language = trim(line.substr(9));
	if (!languages.contains(language))
	{
		Log(LogLevel::Warning) << "Saved language " << language << " is not available, using english.";
		return;
	}
	setLanguage = language;
}

std::wstring Localization::translate(const std::string& key)
{
	if (key.empty())
		return {};

	const auto& keyItr = translations.find(key);
	if (keyItr != translations.end())
	{
		if (const auto& textItr = keyItr->second.find(setLanguage); textItr != keyItr->second.end())
			return commonItems::convertUTF8ToUTF16(replaceNewlines(textItr->second));
		if (const auto& textItr = keyItr->second.find("english"); textItr != keyItr->second.end())
			return commonItems::convertUTF8ToUTF16(replaceNewlines(textItr->second));
	}

	// Better to show the key than an empty label; that way a missing translation can at least be spotted and reported.
	if (!reportedMissingKeys.contains(key))
	{
		reportedMissingKeys.insert(key);
		Log(LogLevel::Debug) << "Missing localization for " << key;
	}
	return commonItems::convertUTF8ToUTF16(key);
}

std::wstring Localization::translateOptional(const std::string& key)
{
	const auto& keyItr = translations.find(key);
	if (keyItr == translations.end() || (!keyItr->second.contains(setLanguage) && !keyItr->second.contains("english")))
		return {};
	return translate(key);
}

std::wstring Localization::translateLanguage(const std::string& language)
{
	const auto& languageItr = languages.find(language);
	if (languageItr == languages.end())
		return commonItems::convertUTF8ToUTF16(language);
	return commonItems::convertUTF8ToUTF16(languageItr->second);
}

void Localization::saveLanguage(const int ID)
{
	if (ID < 0 || ID >= static_cast<int>(loadedLanguages.size()))
	{
		Log(LogLevel::Warning) << "Attempted to select a language that does not exist!";
		return;
	}
	setLanguage = loadedLanguages[ID];
	std::ofstream langfile(configurationFolder / "fronter-language.txt");
	if (!langfile.is_open())
	{
		Log(LogLevel::Warning) << "Could not save language selection to " << pathToUTF8(configurationFolder / "fronter-language.txt");
		return;
	}
	langfile << "language=" << setLanguage;
}
