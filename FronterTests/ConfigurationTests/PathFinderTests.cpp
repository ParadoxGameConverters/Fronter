#include "Configuration/PathFinder.h"
#include "TestHelpers.h"
#include "gtest/gtest.h"
#include <sstream>

namespace
{
RequiredFolder makeFolder(const std::string& definition)
{
	std::stringstream input(definition);
	return RequiredFolder(input);
}

RequiredFile makeFile(const std::string& definition)
{
	std::stringstream input(definition);
	return RequiredFile(input);
}

const PathFinder::SteamLookup noSteam = [](const std::string&) {
	return std::optional<std::filesystem::path>();
};
} // namespace

TEST(PathFinderTests, PreviouslyChosenFolderWins)
{
	const ScratchFolder scratch("PathFinderPrevious");
	scratch.makeFolder("chosen");
	scratch.makeFolder("documents/Paradox Interactive/Victoria 3/mod");
	auto folder = makeFolder("name = mods searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Victoria 3/mod\"");
	folder.setValue(scratch / "chosen");

	EXPECT_EQ(scratch / "chosen", PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam));
}

TEST(PathFinderTests, StalePreviousFolderFallsBackToSearch)
{
	const ScratchFolder scratch("PathFinderStale");
	scratch.makeFolder("documents/Paradox Interactive/Victoria 3/mod");
	auto folder = makeFolder("name = mods searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Victoria 3/mod\"");
	folder.setValue(scratch / "deleted since");

	EXPECT_EQ(scratch / "documents/Paradox Interactive/Victoria 3/mod", PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam));
}

TEST(PathFinderTests, UsersFolderIsSearchedInDocuments)
{
	const ScratchFolder scratch("PathFinderDocuments");
	scratch.makeFolder("documents/Paradox Interactive/Victoria 3/mod");
	const auto folder = makeFolder("name = mods searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive\\Victoria 3\\mod\"");

	EXPECT_EQ(std::filesystem::weakly_canonical(scratch / "documents/Paradox Interactive/Victoria 3/mod"),
		 std::filesystem::weakly_canonical(PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam)));
}

TEST(PathFinderTests, FolderThatDoesNotExistResolvesToNothing)
{
	const ScratchFolder scratch("PathFinderNothing");
	const auto folder = makeFolder("name = mods searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Victoria 3/mod\"");

	EXPECT_TRUE(PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam).empty());
}

TEST(PathFinderTests, SteamFolderAsksSteamAndAppendsSearchPath)
{
	const ScratchFolder scratch("PathFinderSteam");
	scratch.makeFolder("steamapps/common/Victoria 3/game");
	const auto folder = makeFolder("name = vic3 searchPathType = steamFolder searchPathID = 529340 searchPath = game");
	std::string askedFor;
	const PathFinder::SteamLookup steam = [&](const std::string& steamID) {
		askedFor = steamID;
		return std::optional(scratch / "steamapps/common/Victoria 3");
	};

	EXPECT_EQ(scratch / "steamapps/common/Victoria 3/game", PathFinder::resolveFolderPath(folder, {}, steam));
	EXPECT_EQ("529340", askedFor);
}

TEST(PathFinderTests, SteamFolderOfUninstalledGameResolvesToNothing)
{
	const auto folder = makeFolder("name = vic3 searchPathType = steamFolder searchPathID = 529340");

	EXPECT_TRUE(PathFinder::resolveFolderPath(folder, {}, noSteam).empty());
}

TEST(PathFinderTests, DirectFolderIsTakenAsIs)
{
	const ScratchFolder scratch("PathFinderDirect");
	scratch.makeFolder("somewhere");
	const auto folder = makeFolder("name = x searchPathType = direct searchPath = \"" + (scratch / "somewhere").generic_string() + "\"");

	EXPECT_EQ(std::filesystem::path((scratch / "somewhere").generic_string()), PathFinder::resolveFolderPath(folder, {}, noSteam));
}

TEST(PathFinderTests, UnknownSearchTypeResolvesToNothing)
{
	const auto folder = makeFolder("name = x searchPathType = registry searchPath = \"HKLM\\Software\"");

	EXPECT_TRUE(PathFinder::resolveFolderPath(folder, {}, noSteam).empty());
}

TEST(PathFinderTests, SaveGameBrowserOpensInSaveFolderEvenWithoutAFileToPreselect)
{
	// Used to clear the starting folder too, so the browser opened who knows where.
	const ScratchFolder scratch("PathFinderSaves");
	scratch.makeFolder("documents/Paradox Interactive/Europa Universalis V/save games");
	const auto file = makeFile("name = SaveGame searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Europa Universalis V/save games\"");

	const auto resolved = PathFinder::resolveFilePath(file, scratch / "documents", {});

	EXPECT_TRUE(resolved.file.empty());
	EXPECT_EQ(scratch / "documents/Paradox Interactive/Europa Universalis V/save games", resolved.initialDirectory);
}

TEST(PathFinderTests, NamedFileIsPreselectedWhenItExists)
{
	const ScratchFolder scratch("PathFinderNamedFile");
	scratch.write("frontend/data/blank.txt", "");
	const auto file = makeFile("name = Blank searchPathType = converterFolder searchPath = data fileName = blank.txt");

	const auto resolved = PathFinder::resolveFilePath(file, {}, scratch / "frontend");

	EXPECT_EQ(scratch / "frontend/data/blank.txt", resolved.file);
	EXPECT_EQ(scratch / "frontend/data", resolved.initialDirectory);
}

TEST(PathFinderTests, PreviouslyChosenFileWinsAndOpensItsFolder)
{
	const ScratchFolder scratch("PathFinderPreviousFile");
	scratch.write("saves/autosave.eu5", "");
	auto file = makeFile("name = SaveGame searchPathType = windowsUsersFolder searchPath = elsewhere");
	file.setValue(scratch / "saves/autosave.eu5");

	const auto resolved = PathFinder::resolveFilePath(file, scratch / "documents", {});

	EXPECT_EQ(scratch / "saves/autosave.eu5", resolved.file);
	EXPECT_EQ(scratch / "saves", resolved.initialDirectory);
}

TEST(PathFinderTests, StalePreviousFileFallsBackToSearchFolder)
{
	const ScratchFolder scratch("PathFinderStaleFile");
	scratch.makeFolder("documents/saves");
	auto file = makeFile("name = SaveGame searchPathType = windowsUsersFolder searchPath = saves");
	file.setValue(scratch / "deleted.eu5");

	const auto resolved = PathFinder::resolveFilePath(file, scratch / "documents", {});

	EXPECT_TRUE(resolved.file.empty());
	EXPECT_EQ(scratch / "documents/saves", resolved.initialDirectory);
}

TEST(PathFinderTests, MissingSearchFolderGivesEmptyBrowser)
{
	const auto file = makeFile("name = SaveGame searchPathType = windowsUsersFolder searchPath = saves");

	const auto resolved = PathFinder::resolveFilePath(file, "TestScratch/no/documents", {});

	EXPECT_TRUE(resolved.file.empty());
	EXPECT_TRUE(resolved.initialDirectory.empty());
}

TEST(PathFinderTests, DocumentsFolderIsFound)
{
	EXPECT_FALSE(PathFinder::getUserDocumentsFolder().empty());
}

TEST(PathFinderTests, MissingModFolderIsMadeWhenTheGameDocumentsFolderExists)
{
	// EU5 doesn't make Documents/Paradox Interactive/Europa Universalis V/mod until a mod is installed.
	const ScratchFolder scratch("PathFinderMakeModFolder");
	scratch.makeFolder("documents/Paradox Interactive/Europa Universalis V");
	const auto folder =
		 makeFolder("name = targetGameModPath searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive\\Europa Universalis V\\mod\"");

	const auto resolved = PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam);

	EXPECT_TRUE(std::filesystem::is_directory(scratch / "documents/Paradox Interactive/Europa Universalis V/mod"));
	EXPECT_EQ(std::filesystem::weakly_canonical(scratch / "documents/Paradox Interactive/Europa Universalis V/mod"),
		 std::filesystem::weakly_canonical(resolved));
}

TEST(PathFinderTests, ModFolderIsNotMadeForAGameThatWasNeverStarted)
{
	const ScratchFolder scratch("PathFinderNoGameFolder");
	scratch.makeFolder("documents");
	const auto folder = makeFolder("name = targetGameModPath searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Europa Universalis V/mod\"");

	EXPECT_TRUE(PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam).empty());
	EXPECT_FALSE(std::filesystem::exists(scratch / "documents/Paradox Interactive"));
}

TEST(PathFinderTests, OnlyTheTargetModFolderIsEverMade)
{
	const ScratchFolder scratch("PathFinderOnlyModFolder");
	scratch.makeFolder("documents/Paradox Interactive/Crusader Kings III");
	const auto folder = makeFolder("name = CK3ModsDirectory searchPathType = windowsUsersFolder searchPath = \"Paradox Interactive/Crusader Kings III/mod\"");

	EXPECT_TRUE(PathFinder::resolveFolderPath(folder, scratch / "documents", noSteam).empty());
	EXPECT_FALSE(std::filesystem::exists(scratch / "documents/Paradox Interactive/Crusader Kings III/mod"));
}
