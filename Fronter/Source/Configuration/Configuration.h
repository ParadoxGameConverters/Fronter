#ifndef CONFIGURATION
#define CONFIGURATION



#include <Parser.h>
#include <filesystem>

#include "FronterMod.h"
#include "Options/Option.h"
#include "RequiredFile.h"
#include "RequiredFolder.h"



// Frontend's model of a converter:
// - fronter-configuration.txt and fronter-options.txt (shipped by the converter) describe the converter, its paths and options,
// - configuration.txt in the converter's folder holds the user's previous selections, which we preload,
// - on conversion we export the user's selections back into configuration.txt, which the converter reads.
class Configuration: commonItems::parser
{
  public:
	Configuration(): Configuration(std::filesystem::path("Configuration")) {}
	explicit Configuration(const std::filesystem::path& configurationFolder); // Loads fronter files and preloads previous selections.
	explicit Configuration(std::istream& theStream);								  // Loads fronter definitions only.

	[[nodiscard]] const auto& getSourceGame() const { return sourceGame; }
	[[nodiscard]] const auto& getTargetGame() const { return targetGame; }
	[[nodiscard]] const auto& getName() const { return name; }
	[[nodiscard]] const auto& getDisplayName() const { return displayName; }
	[[nodiscard]] const auto& getAutoGenerateModsFrom() const { return autoGenerateModsFrom; }
	[[nodiscard]] const auto& getAutoLocatedMods() const { return autolocatedMods; }
	[[nodiscard]] auto getEnableUpdateChecker() const { return enableUpdateChecker; }
	[[nodiscard]] auto getOverwritePlayset() const { return overwritePlayset; }
	[[nodiscard]] auto getCheckForUpdatesOnStartup() const { return checkForUpdatesOnStartup; }
	[[nodiscard]] const auto& getConverterReleaseForumThread() const { return converterReleaseForumThread; }
	[[nodiscard]] const auto& getLatestGitHubConverterReleaseUrl() const { return latestGitHubConverterReleaseUrl; }
	[[nodiscard]] const auto& getPagesCommitIdUrl() const { return pagesCommitIdUrl; }
	[[nodiscard]] const auto& getPreloadedModFileNames() const { return preloadedModFileNames; }
	[[nodiscard]] const auto& getRequiredFiles() const { return requiredFiles; }
	[[nodiscard]] const auto& getRequiredFolders() const { return requiredFolders; }
	[[nodiscard]] const auto& getConverterFolder() const { return converterFolder; }
	[[nodiscard]] const auto& getBackendExePath() const { return backendExePath; }
	[[nodiscard]] const auto& getOptions() const { return options; }

	[[nodiscard]] std::filesystem::path getSecondTailSource() const;
	[[nodiscard]] bool exportConfiguration() const;
	[[nodiscard]] bool exportConfiguration(std::ostream& output) const;
	void preloadSelections(std::istream& theStream); // Reads a previous configuration.txt.
	void clearSecondLog() const;
	void autoLocateMods();

	void setEnabledMods(const std::set<int>& selection);

  private:
	void registerKeys();
	void registerPreloadKeys();
	void addOption(const std::shared_ptr<Option>& newOption);

	std::string name;
	std::filesystem::path converterFolder;
	std::filesystem::path backendExePath; // relative to converterFolder
	std::string displayName;
	std::string sourceGame;
	std::string targetGame;
	std::string autoGenerateModsFrom;
	bool enableUpdateChecker = false;
	bool checkForUpdatesOnStartup = false;
	bool overwritePlayset = false;
	std::string converterReleaseForumThread;
	std::string latestGitHubConverterReleaseUrl;
	std::string pagesCommitIdUrl;
	std::map<std::string, std::shared_ptr<RequiredFile>> requiredFiles;
	std::map<std::string, std::shared_ptr<RequiredFolder>> requiredFolders;
	std::vector<std::shared_ptr<Option>> options;
	std::vector<FronterMod> autolocatedMods;
	std::set<std::filesystem::path> preloadedModFileNames;
	int optionCounter = 0;
};

#endif // CONFIGURATION
