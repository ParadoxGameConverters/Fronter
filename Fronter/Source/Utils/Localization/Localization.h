#ifndef LOCALIZATION
#define LOCALIZATION
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

// Frontend's interface texts. Reads from the configuration folder:
// - converter_languages.yml: the list of languages ("l_english: "English""), in menu order,
// - converter_l_<language>.yml (and any converter-supplied *.yml): "l_<language>:" header followed by "KEY: "text"" lines,
// - fronter-language.txt: user's pick, "language=<language>".
// Broken lines are skipped with a warning, missing translations fall back to english and then to the key itself.
class Localization
{
  public:
	Localization(): Localization("Configuration") {}
	explicit Localization(std::filesystem::path theConfigurationFolder);

	[[nodiscard]] std::wstring translate(const std::string& key);
	[[nodiscard]] std::wstring translateOptional(const std::string& key); // tooltips and such: nothing rather than a raw key
	[[nodiscard]] std::wstring translateLanguage(const std::string& language);
	[[nodiscard]] const auto& getLoadedLanguages() const { return loadedLanguages; }
	[[nodiscard]] const auto& getSetLanguage() const { return setLanguage; }

	void saveLanguage(int ID);

  private:
	void loadLanguageList();
	void loadTranslations();
	void loadUserLanguage();

	std::filesystem::path configurationFolder;
	std::vector<std::string> loadedLanguages;
	std::map<std::string, std::string> languages;
	std::map<std::string, std::map<std::string, std::string>> translations; // key, map<language, text>
	std::set<std::string> reportedMissingKeys;
	std::string setLanguage = "english";
};

#endif // LOCALIZATION
