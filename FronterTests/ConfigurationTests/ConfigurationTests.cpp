#include "Configuration/Configuration.h"
#include "TestHelpers.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"
#include <sstream>

using testing::ElementsAre;
using testing::IsEmpty;
using testing::UnorderedElementsAre;

namespace
{
// A trimmed-down fronter-configuration.txt + fronter-options.txt, like the ones the converters ship.
std::string converterDefinition()
{
	return R"(
name = EU5ToVic3
converterFolder = EU5ToVic3
backendExePath = EU5ToVic3Converter
displayName = EU5DISPLAYNAME
sourceGame = EU5GAME
targetGame = VIC3GAME
enableUpdateChecker = true
checkForUpdatesOnStartup = yes
overwritePlayset = false
latestGitHubConverterReleaseUrl = "https://github.com/ParadoxGameConverters/EU5ToVic3/releases/"
converterReleaseForumThread = "https://forum.paradoxplaza.com/"
pagesCommitIdUrl = "https://paradoxgameconverters.com/commit_ids/EU5ToVic3.txt"

requiredFolder = {
	name = EU5directory
	displayName = EU5FOLDER
	tooltip = EU5FOLDERTIP
	mandatory = true
	searchPathType = steamFolder
	searchPathID = 3450310
}
requiredFolder = {
	name = targetGameModPath
	displayName = VIC3MOD
	mandatory = true
	searchPathType = windowsUsersFolder
	searchPath = "Paradox Interactive\Victoria 3\mod"
}
requiredFile = {
	name = SaveGame
	displayName = EU5SAVE
	mandatory = true
	outputtable = true
	searchPathType = windowsUsersFolder
	searchPath = "Paradox Interactive\Europa Universalis V\save games"
	allowedExtension = "*.eu5"
}
option = {
	name = population
	displayName = POPULATION
	radioSelector = {
		radioOption = { name = 1 displayName = POPULATION1 default = true }
		radioOption = { name = 2 displayName = POPULATION2 default = false }
	}
}
option = {
	name = output_name
	displayName = MODNAME
	textSelector = { value = "" editable = true }
}
option = {
	name = dlc
	displayName = DLC
	checkBoxSelector = {
		checkBoxOption = { name = dlc1 displayName = DLC1 default = true }
		checkBoxOption = { name = dlc2 displayName = DLC2 }
	}
}
)";
}

Configuration loadConfiguration(const std::string& definition = converterDefinition())
{
	std::stringstream input(definition);
	return Configuration(input);
}

std::string exportToString(const Configuration& configuration)
{
	std::stringstream output;
	EXPECT_TRUE(configuration.exportConfiguration(output));
	return output.str();
}
} // namespace

TEST(ConfigurationTests, ConverterDescriptionIsRead)
{
	const auto configuration = loadConfiguration();

	EXPECT_EQ("EU5ToVic3", configuration.getName());
	EXPECT_EQ(std::filesystem::path("EU5ToVic3"), configuration.getConverterFolder());
	EXPECT_EQ(std::filesystem::path("EU5ToVic3Converter"), configuration.getBackendExePath());
	EXPECT_EQ("EU5DISPLAYNAME", configuration.getDisplayName());
	EXPECT_EQ("EU5GAME", configuration.getSourceGame());
	EXPECT_EQ("VIC3GAME", configuration.getTargetGame());
	EXPECT_EQ("https://paradoxgameconverters.com/commit_ids/EU5ToVic3.txt", configuration.getPagesCommitIdUrl());
	EXPECT_EQ("https://github.com/ParadoxGameConverters/EU5ToVic3/releases/", configuration.getLatestGitHubConverterReleaseUrl());
	EXPECT_EQ("https://forum.paradoxplaza.com/", configuration.getConverterReleaseForumThread());
}

TEST(ConfigurationTests, SwitchesAcceptTrueAndYes)
{
	const auto configuration = loadConfiguration();

	EXPECT_TRUE(configuration.getEnableUpdateChecker());		 // true
	EXPECT_TRUE(configuration.getCheckForUpdatesOnStartup()); // yes
	EXPECT_FALSE(configuration.getOverwritePlayset());			 // false
}

TEST(ConfigurationTests, SwitchesDefaultToOff)
{
	const auto configuration = loadConfiguration("name = Bare");

	EXPECT_FALSE(configuration.getEnableUpdateChecker());
	EXPECT_FALSE(configuration.getCheckForUpdatesOnStartup());
	EXPECT_FALSE(configuration.getOverwritePlayset());
}

TEST(ConfigurationTests, RequiredFoldersAndFilesAreRead)
{
	const auto configuration = loadConfiguration();

	ASSERT_EQ(2, configuration.getRequiredFolders().size());
	const auto& eu5Folder = configuration.getRequiredFolders().at("EU5directory");
	EXPECT_EQ("EU5FOLDER", eu5Folder->getDisplayName());
	EXPECT_EQ("EU5FOLDERTIP", eu5Folder->getTooltip());
	EXPECT_EQ("steamFolder", eu5Folder->getSearchPathType());
	EXPECT_EQ("3450310", eu5Folder->getSearchPathID());
	EXPECT_TRUE(eu5Folder->isMandatory());
	EXPECT_TRUE(eu5Folder->isOutputtable()); // folders are outputtable unless told otherwise

	ASSERT_EQ(1, configuration.getRequiredFiles().size());
	const auto& saveGame = configuration.getRequiredFiles().at("SaveGame");
	EXPECT_EQ("*.eu5", saveGame->getAllowedExtension());
	EXPECT_TRUE(saveGame->isOutputtable());
}

TEST(ConfigurationTests, NamelessAndDuplicatePathsAreSkipped)
{
	const auto configuration = loadConfiguration(R"(
requiredFolder = { displayName = NONAME }
requiredFolder = { name = gameFolder displayName = FIRST }
requiredFolder = { name = gameFolder displayName = SECOND }
requiredFile = { displayName = NONAME }
)");

	ASSERT_EQ(1, configuration.getRequiredFolders().size());
	EXPECT_EQ("FIRST", configuration.getRequiredFolders().at("gameFolder")->getDisplayName());
	EXPECT_THAT(configuration.getRequiredFiles(), IsEmpty());
}

TEST(ConfigurationTests, OptionsAreReadInOrder)
{
	const auto configuration = loadConfiguration();

	ASSERT_EQ(3, configuration.getOptions().size());
	EXPECT_EQ("population", configuration.getOptions()[0]->getName());
	EXPECT_EQ("output_name", configuration.getOptions()[1]->getName());
	EXPECT_EQ("dlc", configuration.getOptions()[2]->getName());
}

TEST(ConfigurationTests, BrokenOptionsAreSkipped)
{
	const auto configuration = loadConfiguration(R"(
option = { displayName = NAMELESS radioSelector = { radioOption = { name = 1 default = true } } }
option = { name = selectorless displayName = NOTHING_TO_PICK }
option = { name = twice textSelector = { value = first } }
option = { name = twice textSelector = { value = second } }
)");

	ASSERT_EQ(1, configuration.getOptions().size());
	EXPECT_EQ("twice", configuration.getOptions()[0]->getName());
	EXPECT_EQ("first", configuration.getOptions()[0]->getValue());
}

TEST(ConfigurationTests, RadioWithoutDefaultSelectsItsFirstOption)
{
	const auto configuration = loadConfiguration(R"(
option = { name = mode radioSelector = { radioOption = { name = a } radioOption = { name = b } } }
)");

	EXPECT_EQ("a", configuration.getOptions()[0]->getValue());
}

TEST(ConfigurationTests, RadioWithSeveralDefaultsKeepsTheFirst)
{
	const auto configuration = loadConfiguration(R"(
option = { name = mode radioSelector = { radioOption = { name = a } radioOption = { name = b default = true } radioOption = { name = c default = true } } }
)");

	EXPECT_EQ("b", configuration.getOptions()[0]->getValue());
	EXPECT_EQ(2, configuration.getOptions()[0]->getRadioSelector().second->getSelectedID());
}

TEST(ConfigurationTests, PreviousSelectionsArePreloaded)
{
	auto configuration = loadConfiguration();
	std::stringstream previous(R"(
EU5directory = "C:\Games\Europa Universalis V"
targetGameModPath = "C:\Users\ivo\Documents\Paradox Interactive\Victoria 3\mod"
SaveGame = "C:\Users\ivo\Documents\autosave.eu5"
population = "2"
output_name = "my_world"
dlc = { "dlc2" }
selectedMods = { "ui.mod" "map.mod" }
)");
	configuration.preloadSelections(previous);

	EXPECT_EQ(std::filesystem::path("C:\\Games\\Europa Universalis V"), configuration.getRequiredFolders().at("EU5directory")->getValue());
	EXPECT_EQ(std::filesystem::path("C:\\Users\\ivo\\Documents\\autosave.eu5"), configuration.getRequiredFiles().at("SaveGame")->getValue());
	EXPECT_EQ("2", configuration.getOptions()[0]->getValue());
	EXPECT_EQ("my_world", configuration.getOptions()[1]->getValue());
	EXPECT_THAT(configuration.getOptions()[2]->getValues(), ElementsAre("dlc2"));
	EXPECT_TRUE(configuration.getOptions()[2]->isCheckBoxSelectorPreloaded());
	EXPECT_THAT(configuration.getPreloadedModFileNames(), UnorderedElementsAre("ui.mod", "map.mod"));
}

TEST(ConfigurationTests, PreloadedRadioValueThatNoLongerExistsKeepsTheDefault)
{
	// Converter dropped option 3 in a new release; the user's old configuration.txt still says 3.
	auto configuration = loadConfiguration();
	std::stringstream previous("population = \"3\"\n");
	configuration.preloadSelections(previous);

	EXPECT_EQ("1", configuration.getOptions()[0]->getValue());
}

TEST(ConfigurationTests, PreloadIgnoresUnknownKeysAndOldFormat)
{
	auto configuration = loadConfiguration();
	std::stringstream previous(R"(
configuration = { SaveGame = "x.eu5" }
someRemovedSetting = "whatever"
)");
	configuration.preloadSelections(previous);

	EXPECT_TRUE(configuration.getRequiredFiles().at("SaveGame")->getValue().empty());
	EXPECT_EQ("1", configuration.getOptions()[0]->getValue());
}

TEST(ConfigurationTests, ExportWritesWhatTheConverterReads)
{
	auto configuration = loadConfiguration();
	configuration.getRequiredFolders().at("EU5directory")->setValue("C:/Games/EU5");
	configuration.getRequiredFolders().at("targetGameModPath")->setValue("C:/Mods");
	configuration.getRequiredFiles().at("SaveGame")->setValue("C:/Saves/autosave.eu5");
	configuration.getOptions()[0]->setRadioSelectorValue("2");
	configuration.getOptions()[1]->setTextSelectorValue("my_world");
	configuration.getOptions()[2]->setCheckBoxSelectorValues({"dlc1", "dlc2"});

	EXPECT_EQ(
		 "EU5directory = \"C:/Games/EU5\"\n"
		 "targetGameModPath = \"C:/Mods\"\n"
		 "SaveGame = \"C:/Saves/autosave.eu5\"\n"
		 "population = \"2\"\n"
		 "output_name = \"my_world\"\n"
		 "dlc = { \"dlc1\" \"dlc2\" }\n",
		 exportToString(configuration));
}

TEST(ConfigurationTests, ExportLeavesOutNonOutputtablePaths)
{
	const auto configuration = loadConfiguration(R"(
requiredFolder = { name = shown }
requiredFolder = { name = hidden outputtable = false }
requiredFile = { name = fileShown outputtable = true }
requiredFile = { name = fileHidden }
)");

	EXPECT_EQ("shown = \"\"\nfileShown = \"\"\n", exportToString(configuration));
}

TEST(ConfigurationTests, ExportStripsQuotesThatWouldBreakConfiguration)
{
	auto configuration = loadConfiguration();
	configuration.getOptions()[1]->setTextSelectorValue("my \"best\" world");

	EXPECT_THAT(exportToString(configuration), testing::HasSubstr("output_name = \"my best world\"\n"));
}

TEST(ConfigurationTests, ExportToConverterFolderFailsGracefullyWithoutFolder)
{
	const auto configuration = loadConfiguration("converterFolder = \"TestScratch/does/not/exist\"");

	EXPECT_FALSE(configuration.exportConfiguration());
}

TEST(ConfigurationTests, ModsAreLocatedAndSelectedModsExported)
{
	const ScratchFolder scratch("ConfigurationMods");
	scratch.write("documents/mod/ui.mod", "name = \"Better UI\"\n");
	scratch.write("documents/mod/map.mod", "name = \"Bigger Map\"\n");
	scratch.write("documents/mod/broken.mod", "version = 1\n"); // no name, skipped
	scratch.write("documents/mod/readme.txt", "not a mod");

	auto configuration = loadConfiguration(R"(
autoGenerateModsFrom = gameDocuments
requiredFolder = { name = gameDocuments outputtable = false }
)");
	configuration.getRequiredFolders().at("gameDocuments")->setValue(scratch / "documents");
	std::stringstream previous("selectedMods = { \"map.mod\" \"deleted.mod\" }\n");
	configuration.preloadSelections(previous);

	configuration.autoLocateMods();

	ASSERT_EQ(2, configuration.getAutoLocatedMods().size());
	EXPECT_THAT(configuration.getPreloadedModFileNames(), ElementsAre("map.mod")); // deleted.mod is gone
	EXPECT_EQ("selectedMods = {\n\t\"map.mod\"\n}\n", exportToString(configuration));
}

TEST(ConfigurationTests, EnabledModsFollowTheCheckboxes)
{
	const ScratchFolder scratch("ConfigurationEnabledMods");
	scratch.write("mod/a.mod", "name = \"A\"\n");
	scratch.write("mod/b.mod", "name = \"B\"\n");

	auto configuration = loadConfiguration("autoGenerateModsFrom = docs\nrequiredFolder = { name = docs }\n");
	configuration.getRequiredFolders().at("docs")->setValue(scratch.path());
	configuration.autoLocateMods();
	ASSERT_EQ(2, configuration.getAutoLocatedMods().size());

	configuration.setEnabledMods({1});

	EXPECT_THAT(configuration.getPreloadedModFileNames(), ElementsAre(configuration.getAutoLocatedMods()[1].getFileName()));
}

TEST(ConfigurationTests, MissingModFolderLocatesNothing)
{
	auto configuration = loadConfiguration("autoGenerateModsFrom = docs\nrequiredFolder = { name = docs }\n");
	configuration.getRequiredFolders().at("docs")->setValue("TestScratch/nowhere");

	configuration.autoLocateMods();

	EXPECT_THAT(configuration.getAutoLocatedMods(), IsEmpty());
}

TEST(ConfigurationTests, ConfigurationFolderAndPreviousSelectionsAreLoadedFromDisk)
{
	const ScratchFolder scratch("ConfigurationFromDisk");
	const auto converterFolder = (scratch / "converter").generic_string();
	scratch.write("Configuration/fronter-configuration.txt",
		 "name = Disk\nconverterFolder = \"" + converterFolder + "\"\nrequiredFolder = { name = gameFolder }\n");
	scratch.write("Configuration/fronter-options.txt", "option = { name = mode radioSelector = { radioOption = { name = a } radioOption = { name = b } } }\n");
	scratch.write("converter/configuration.txt", "gameFolder = \"C:/Game\"\nmode = \"b\"\n");

	const Configuration configuration(scratch / "Configuration");

	EXPECT_EQ("Disk", configuration.getName());
	EXPECT_EQ(std::filesystem::path("C:/Game"), configuration.getRequiredFolders().at("gameFolder")->getValue());
	EXPECT_EQ("b", configuration.getOptions()[0]->getValue());
}

TEST(ConfigurationTests, MissingConfigurationFolderGivesEmptyConfiguration)
{
	const Configuration configuration(std::filesystem::path("TestScratch/no/configuration/here"));

	EXPECT_TRUE(configuration.getName().empty());
	EXPECT_THAT(configuration.getOptions(), IsEmpty());
}

TEST(ConfigurationTests, ExportToConverterFolderWritesConfigurationTxt)
{
	const ScratchFolder scratch("ConfigurationExport");
	const auto configuration = loadConfiguration("converterFolder = \"" + scratch.path().generic_string() + "\"\nrequiredFolder = { name = gameFolder }\n");
	configuration.getRequiredFolders().at("gameFolder")->setValue("C:/Game");

	ASSERT_TRUE(configuration.exportConfiguration());

	auto written = readFile(scratch / "configuration.txt");
	std::erase(written, '\r'); // text mode file, windows line endings
	EXPECT_EQ("gameFolder = \"C:/Game\"\n", written);
}
