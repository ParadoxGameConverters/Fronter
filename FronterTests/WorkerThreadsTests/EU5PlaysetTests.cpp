#include "TestHelpers.h"
#include "WorkerThreads/ModCopier/PlaysetManager.h"
#include "gtest/gtest.h"
#include <nlohmann/json.hpp>

using json = nlohmann::ordered_json;

namespace
{
// EU5 1.4.9's playsets.json as the game writes it (from a real install, December 2026), trimmed to two playsets.
// The player's playset is active and holds a workshop mod; the older one still has a display-name DLC entry the game left behind.
const std::string playersPlaysets = R"({
	"file_version":	"1.0.0",
	"playsets":	[{
			"name":	"Initial playset",
			"isAutomaticallySorted":	true,
			"orderedListMods":	[],
			"DLC":	[{
					"paradoxAppId":	"Sacred Sites",
					"isEnabled":	true
				}]
		}, {
			"name":	"My usual mods",
			"isActive":	true,
			"isAutomaticallySorted":	false,
			"orderedListMods":	[{
					"path":	"C:/Program Files (x86)/Steam/steamapps/workshop/content/3450310/3605677866/",
					"isEnabled":	true
				}],
			"DLC":	[{
					"paradoxAppId":	"d000_shared",
					"isEnabled":	true
				}, {
					"paradoxAppId":	"d009_across_the_pillars",
					"isEnabled":	false
				}]
		}]
})";

InstalledMod eu5Mod(const ScratchFolder& scratch, const std::string& name = "MyWorld")
{
	return {.targetName = name, .modFolder = scratch / "mod" / name, .metadataApproach = true};
}

json readPlaysets(const std::filesystem::path& file)
{
	return json::parse(readFile(file));
}

const json* findPlayset(const json& file, const std::string& name)
{
	for (const auto& playset: file["playsets"])
		if (playset["name"] == name)
			return &playset;
	return nullptr;
}

int countPlaysets(const json& file, const std::string& name)
{
	auto count = 0;
	for (const auto& playset: file["playsets"])
		if (playset["name"] == name)
			++count;
	return count;
}

int countActive(const json& file)
{
	auto count = 0;
	for (const auto& playset: file["playsets"])
		if (playset.value("isActive", false))
			++count;
	return count;
}

std::string expectedModPath(const ScratchFolder& scratch, const std::string& name = "MyWorld")
{
	const auto u8Path = (scratch / "mod" / name).generic_u8string();
	return std::string(u8Path.begin(), u8Path.end()) + "/";
}
} // namespace

TEST(EU5PlaysetTests, EU5IsRecognizedByConverterNameOrTargetGame)
{
	EXPECT_TRUE(PlaysetManager::targetsEU5("CK3ToEU5", "EU5GAME"));
	EXPECT_TRUE(PlaysetManager::targetsEU5("CK3toEU5", ""));
	EXPECT_TRUE(PlaysetManager::targetsEU5("SomeOtherConverter", "EU5GAME"));

	EXPECT_FALSE(PlaysetManager::targetsEU5("EU5ToVic3", "VIC3GAME"));
	EXPECT_FALSE(PlaysetManager::targetsEU5("CK3ToEU4", "EU4GAME"));
}

TEST(EU5PlaysetTests, NewPlaysetHoldsOnlyOurModAndBecomesTheActiveOne)
{
	const ScratchFolder scratch("EU5PlaysetNew");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	const auto file = readPlaysets(playsetsPath);
	const auto* ours = findPlayset(file, "CK3ToEU5: MyWorld");
	ASSERT_NE(nullptr, ours);
	EXPECT_TRUE((*ours)["isActive"].get<bool>());
	EXPECT_TRUE((*ours)["isAutomaticallySorted"].get<bool>());
	ASSERT_EQ(1u, (*ours)["orderedListMods"].size());
	EXPECT_EQ(expectedModPath(scratch), (*ours)["orderedListMods"][0]["path"].get<std::string>());
	EXPECT_TRUE((*ours)["orderedListMods"][0]["isEnabled"].get<bool>());
	EXPECT_EQ(1, countActive(file));
}

TEST(EU5PlaysetTests, ModPathIsWrittenTheWayTheGameWritesIt)
{
	// Forward slashes and a trailing slash, as in "C:/Users/.../Europa Universalis V/mod/test/".
	const ScratchFolder scratch("EU5PlaysetPath");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	const std::string path = (*findPlayset(readPlaysets(playsetsPath), "CK3ToEU5: MyWorld"))["orderedListMods"][0]["path"];
	EXPECT_EQ(std::string::npos, path.find('\\')) << path;
	EXPECT_TRUE(path.ends_with("/mod/MyWorld/")) << path;
}

TEST(EU5PlaysetTests, DLCChoicesAreTakenFromThePlayersActivePlayset)
{
	const ScratchFolder scratch("EU5PlaysetDLC");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	const auto file = readPlaysets(playsetsPath);
	EXPECT_EQ((*findPlayset(file, "My usual mods"))["DLC"], (*findPlayset(file, "CK3ToEU5: MyWorld"))["DLC"]);
}

TEST(EU5PlaysetTests, PlayersOwnPlaysetsAreSwitchedOffButOtherwiseKept)
{
	const ScratchFolder scratch("EU5PlaysetKeep");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	// Taking away isActive from the player's playset is the only change to it.
	auto expected = json::parse(playersPlaysets);
	expected["playsets"][1].erase("isActive");
	const auto file = readPlaysets(playsetsPath);
	ASSERT_EQ(3u, file["playsets"].size());
	EXPECT_EQ(expected["playsets"][0], file["playsets"][0]);
	EXPECT_EQ(expected["playsets"][1], file["playsets"][1]);
	EXPECT_EQ("1.0.0", file["file_version"].get<std::string>());
}

TEST(EU5PlaysetTests, PreviousConversionsPlaysetIsReplacedWithOverwrite)
{
	const ScratchFolder scratch("EU5PlaysetReplace");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);
	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));
	// The player meanwhile went back to their own mods.
	auto file = readPlaysets(playsetsPath);
	file["playsets"][1]["isActive"] = true;
	file["playsets"][2].erase("isActive");
	scratch.write("playsets.json", file.dump(1, '\t'));

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	file = readPlaysets(playsetsPath);
	EXPECT_EQ(1, countPlaysets(file, "CK3ToEU5: MyWorld"));
	EXPECT_EQ(3u, file["playsets"].size());
	EXPECT_TRUE((*findPlayset(file, "CK3ToEU5: MyWorld"))["isActive"].get<bool>());
	EXPECT_EQ(1, countActive(file));
}

TEST(EU5PlaysetTests, DuplicatePlaysetsOfOurNameAreAllCleanedUp)
{
	// Two playsets named alike (made by hand in the game, say). Both go, one fresh playset remains.
	const ScratchFolder scratch("EU5PlaysetDuplicates");
	auto file = json::parse(playersPlaysets);
	file["playsets"].push_back({{"name", "CK3ToEU5: MyWorld"}, {"orderedListMods", json::array()}});
	file["playsets"].push_back({{"name", "CK3ToEU5: MyWorld"}, {"orderedListMods", json::array()}});
	const auto playsetsPath = scratch.write("playsets.json", file.dump(1, '\t'));

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	file = readPlaysets(playsetsPath);
	EXPECT_EQ(1, countPlaysets(file, "CK3ToEU5: MyWorld"));
	EXPECT_EQ(1u, (*findPlayset(file, "CK3ToEU5: MyWorld"))["orderedListMods"].size());
}

TEST(EU5PlaysetTests, ExistingPlaysetIsLeftAloneWithoutOverwrite)
{
	const ScratchFolder scratch("EU5PlaysetNoOverwrite");
	auto file = json::parse(playersPlaysets);
	file["playsets"].push_back({{"name", "CK3ToEU5: MyWorld"}, {"orderedListMods", json::array()}});
	const auto playsetsPath = scratch.write("playsets.json", file.dump(1, '\t'));
	const auto before = readFile(playsetsPath);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), false));

	EXPECT_EQ(before, readFile(playsetsPath));
}

TEST(EU5PlaysetTests, OtherConversionsKeepTheirPlaysets)
{
	const ScratchFolder scratch("EU5PlaysetOtherConversion");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);
	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: England", eu5Mod(scratch, "England"), true));

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: Byzantium", eu5Mod(scratch, "Byzantium"), true));

	const auto file = readPlaysets(playsetsPath);
	const auto* england = findPlayset(file, "CK3ToEU5: England");
	ASSERT_NE(nullptr, england);
	EXPECT_EQ(expectedModPath(scratch, "England"), (*england)["orderedListMods"][0]["path"].get<std::string>());
	EXPECT_FALSE(england->contains("isActive"));
	EXPECT_TRUE((*findPlayset(file, "CK3ToEU5: Byzantium"))["isActive"].get<bool>());
}

TEST(EU5PlaysetTests, MissingPlaysetsFileIsCreated)
{
	// A fresh install that never opened Mods & DLCs. With no playset to copy DLC choices from, the game decides.
	const ScratchFolder scratch("EU5PlaysetNoFile");

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(scratch / "playsets.json", "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	const auto file = readPlaysets(scratch / "playsets.json");
	EXPECT_EQ("1.0.0", file["file_version"].get<std::string>());
	ASSERT_EQ(1u, file["playsets"].size());
	EXPECT_TRUE(file["playsets"][0]["isActive"].get<bool>());
	EXPECT_FALSE(file["playsets"][0].contains("DLC"));
}

TEST(EU5PlaysetTests, FileIsWrittenWithTabsAndWithoutBOMLikeTheGameDoes)
{
	const ScratchFolder scratch("EU5PlaysetFormat");
	const auto playsetsPath = scratch.write("playsets.json", playersPlaysets);

	ASSERT_TRUE(PlaysetManager::registerEU5Playset(playsetsPath, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	const auto content = readFile(playsetsPath);
	EXPECT_TRUE(content.starts_with("{\n\t\"file_version\"")) << content.substr(0, 40);
	EXPECT_FALSE(std::filesystem::exists(scratch / "playsets.json.tmp"));
}

TEST(EU5PlaysetTests, UnreadableFileIsReportedAndLeftUntouched)
{
	// Better no playset than the player's playsets thrown away.
	const ScratchFolder scratch("EU5PlaysetBroken");
	const std::string halfAFile = R"({ "playsets": [ half a file)";
	const std::string notAList = R"({ "playsets": "not a list" })";
	const auto broken = scratch.write("playsets.json", halfAFile);
	const auto unexpected = scratch.write("other/playsets.json", notAList);

	EXPECT_FALSE(PlaysetManager::registerEU5Playset(broken, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));
	EXPECT_FALSE(PlaysetManager::registerEU5Playset(unexpected, "CK3ToEU5: MyWorld", eu5Mod(scratch), true));

	EXPECT_EQ(halfAFile, readFile(broken));
	EXPECT_EQ(notAList, readFile(unexpected));
}
