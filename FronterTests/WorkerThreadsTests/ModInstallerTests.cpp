#include "Configuration/Configuration.h"
#include "TestHelpers.h"
#include "WorkerThreads/ModCopier/ModInstaller.h"
#include "gtest/gtest.h"
#include <sstream>

namespace
{
Configuration makeConfiguration(const std::string& definition)
{
	std::stringstream input(definition);
	return Configuration(input);
}

const std::string saveAndNameDefinition = R"(
requiredFile = { name = SaveGame outputtable = true }
option = { name = output_name textSelector = { value = "" } }
)";
} // namespace

TEST(ModInstallerTests, ModIsNamedAfterOutputNameOption)
{
	auto configuration = makeConfiguration(saveAndNameDefinition);
	configuration.getOptions()[0]->setTextSelectorValue("My World-1");

	EXPECT_EQ("My_World_1", determineTargetName(configuration));
}

TEST(ModInstallerTests, ModIsNamedAfterSaveGameWithoutOutputName)
{
	const ScratchFolder scratch("ModNameFromSave");
	auto configuration = makeConfiguration(saveAndNameDefinition);
	configuration.getRequiredFiles().at("SaveGame")->setValue(scratch.write("saves/Croatia 1444-11-11.eu5", ""));

	EXPECT_EQ("Croatia_1444_11_11", determineTargetName(configuration));
}

TEST(ModInstallerTests, NoNameWithoutOutputNameOrSave)
{
	const auto configuration = makeConfiguration(saveAndNameDefinition);

	EXPECT_FALSE(determineTargetName(configuration));
}

TEST(ModInstallerTests, NoNameWhenSaveGameIsGone)
{
	auto configuration = makeConfiguration(saveAndNameDefinition);
	configuration.getRequiredFiles().at("SaveGame")->setValue("TestScratch/deleted.eu5");

	EXPECT_FALSE(determineTargetName(configuration));
}

TEST(ModInstallerTests, OldStyleModIsCopiedWithItsModFile)
{
	const ScratchFolder scratch("ModInstallOldStyle");
	scratch.write("converter/output/MyWorld.mod", "name = \"MyWorld\"");
	scratch.write("converter/output/MyWorld/common/countries.txt", "countries");
	scratch.makeFolder("game/mod");

	const auto mod = installMod(scratch / "converter", scratch / "game/mod", "MyWorld");

	ASSERT_TRUE(mod);
	EXPECT_FALSE(mod->metadataApproach);
	EXPECT_EQ("MyWorld", mod->targetName);
	EXPECT_EQ(scratch / "game/mod/MyWorld", mod->modFolder);
	EXPECT_EQ("name = \"MyWorld\"", readFile(scratch / "game/mod/MyWorld.mod"));
	EXPECT_EQ("countries", readFile(scratch / "game/mod/MyWorld/common/countries.txt"));
}

TEST(ModInstallerTests, Vic3StyleModNeedsNoModFile)
{
	const ScratchFolder scratch("ModInstallMetadata");
	scratch.write("converter/output/MyWorld/.metadata/metadata.json", "{}");
	scratch.makeFolder("game/mod");

	const auto mod = installMod(scratch / "converter", scratch / "game/mod", "MyWorld");

	ASSERT_TRUE(mod);
	EXPECT_TRUE(mod->metadataApproach);
	EXPECT_TRUE(std::filesystem::exists(scratch / "game/mod/MyWorld/.metadata/metadata.json"));
	EXPECT_FALSE(std::filesystem::exists(scratch / "game/mod/MyWorld.mod"));
}

TEST(ModInstallerTests, PreviousConversionIsReplacedNotMerged)
{
	const ScratchFolder scratch("ModInstallReplace");
	scratch.write("converter/output/MyWorld/.metadata/metadata.json", "{}");
	scratch.write("converter/output/MyWorld/new.txt", "new");
	scratch.write("game/mod/MyWorld/stale.txt", "left over from last time");

	ASSERT_TRUE(installMod(scratch / "converter", scratch / "game/mod", "MyWorld"));

	EXPECT_TRUE(std::filesystem::exists(scratch / "game/mod/MyWorld/new.txt"));
	EXPECT_FALSE(std::filesystem::exists(scratch / "game/mod/MyWorld/stale.txt"));
}

TEST(ModInstallerTests, NothingIsCopiedWithoutConverterOutput)
{
	const ScratchFolder scratch("ModInstallNoOutput");
	scratch.makeFolder("converter");
	scratch.makeFolder("game/mod");

	EXPECT_FALSE(installMod(scratch / "converter", scratch / "game/mod", "MyWorld"));
	scratch.makeFolder("converter/output");
	EXPECT_FALSE(installMod(scratch / "converter", scratch / "game/mod", "MyWorld"));
}

TEST(ModInstallerTests, OldStyleModWithoutModFileIsRefused)
{
	const ScratchFolder scratch("ModInstallNoModFile");
	scratch.write("converter/output/MyWorld/common/countries.txt", "countries");
	scratch.makeFolder("game/mod");

	EXPECT_FALSE(installMod(scratch / "converter", scratch / "game/mod", "MyWorld"));
}

TEST(ModInstallerTests, MissingTargetModFolderIsRefused)
{
	const ScratchFolder scratch("ModInstallNoTarget");
	scratch.write("converter/output/MyWorld/.metadata/metadata.json", "{}");

	EXPECT_FALSE(installMod(scratch / "converter", scratch / "game/mod", "MyWorld"));
}

TEST(ModInstallerTests, WholeCopyStepRunsFromConfiguration)
{
	const ScratchFolder scratch("ModInstallPipeline");
	scratch.write("converter/output/MyWorld/.metadata/metadata.json", "{}");
	scratch.makeFolder("game/mod");
	auto configuration = makeConfiguration(
		 "converterFolder = \"" + (scratch / "converter").generic_string() + "\"\n" + "requiredFolder = { name = targetGameModPath }\n" + saveAndNameDefinition);
	configuration.getRequiredFolders().at("targetGameModPath")->setValue(scratch / "game/mod");
	configuration.getOptions()[0]->setTextSelectorValue("MyWorld");

	const auto mod = copyConvertedMod(configuration);

	ASSERT_TRUE(mod);
	EXPECT_TRUE(std::filesystem::exists(scratch / "game/mod/MyWorld/.metadata/metadata.json"));
}

TEST(ModInstallerTests, CopyStepNeedsTargetModFolderDefinition)
{
	auto configuration = makeConfiguration(saveAndNameDefinition);
	configuration.getOptions()[0]->setTextSelectorValue("MyWorld");

	EXPECT_FALSE(copyConvertedMod(configuration));
}
