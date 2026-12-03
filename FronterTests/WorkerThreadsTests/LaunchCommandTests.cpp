#include "TestHelpers.h"
#include "WorkerThreads/ConverterLauncher/LaunchCommand.h"
#include "gtest/gtest.h"

TEST(LaunchCommandTests, MissingBackendPathIsRefused)
{
	const ScratchFolder scratch("LaunchNoBackend");

	EXPECT_FALSE(buildLaunchCommand(scratch.path(), "", LaunchStyle::Windows));
	EXPECT_FALSE(buildLaunchCommand(scratch.path(), "", LaunchStyle::Linux));
}

TEST(LaunchCommandTests, MissingExecutableIsRefused)
{
	const ScratchFolder scratch("LaunchNoExe");

	EXPECT_FALSE(buildLaunchCommand(scratch.path(), "Converter", LaunchStyle::Windows));
	EXPECT_FALSE(buildLaunchCommand(scratch.path(), "Converter", LaunchStyle::Linux));
}

TEST(LaunchCommandTests, WindowsExecutableGetsExeExtensionAndIsQuoted)
{
	const ScratchFolder scratch("LaunchWindows");
	scratch.write("My Converter/EU5ToVic3Converter.exe", "");

	const auto command = buildLaunchCommand(scratch / "My Converter", "EU5ToVic3Converter", LaunchStyle::Windows);

	ASSERT_TRUE(command);
	const auto expectedExe = std::filesystem::absolute(scratch / "My Converter/EU5ToVic3Converter.exe");
	EXPECT_EQ(expectedExe, command->executable);
	EXPECT_EQ(expectedExe.parent_path(), command->workingDirectory);
	EXPECT_EQ("\"" + expectedExe.string() + "\"", command->commandLine.string());
}

TEST(LaunchCommandTests, WindowsJarRunsThroughJavaInsideItsFolder)
{
	const ScratchFolder scratch("LaunchJar");
	scratch.write("Converter/Vic2ToHoI4.jar", "");

	const auto command = buildLaunchCommand(scratch / "Converter", "Vic2ToHoI4.jar", LaunchStyle::Windows);

	ASSERT_TRUE(command);
	EXPECT_EQ(std::filesystem::absolute(scratch / "Converter"), command->workingDirectory);
	EXPECT_EQ("java.exe -jar \"Vic2ToHoI4.jar\"", command->commandLine.string());
}

TEST(LaunchCommandTests, LinuxCommandChangesIntoConverterFolderAndExecsQuotedConverter)
{
	const ScratchFolder scratch("LaunchLinux");
	scratch.write("My Converter/EU5ToVic3Converter", "");

	const auto command = buildLaunchCommand(scratch / "My Converter", "EU5ToVic3Converter", LaunchStyle::Linux);

	ASSERT_TRUE(command);
	const auto expectedFolder = std::filesystem::absolute(scratch / "My Converter");
	EXPECT_EQ("cd '" + expectedFolder.string() + "' && exec ./'EU5ToVic3Converter'", command->commandLine.string());
}

TEST(LaunchCommandTests, LinuxQuotesSurviveApostrophesInFolderNames)
{
	const ScratchFolder scratch("LaunchApostrophe");
	scratch.write("Ivo's converters/Converter", "");

	const auto command = buildLaunchCommand(scratch / "Ivo's converters", "Converter", LaunchStyle::Linux);

	ASSERT_TRUE(command);
	const auto folder = std::filesystem::absolute(scratch.path()).string();
	EXPECT_EQ("cd '" + folder + std::string(1, std::filesystem::path::preferred_separator) + "Ivo'\\''s converters' && exec ./'Converter'",
		 command->commandLine.string());
}

TEST(LaunchCommandTests, LinuxJarRunsThroughJava)
{
	const ScratchFolder scratch("LaunchLinuxJar");
	scratch.write("Converter/Vic2ToHoI4.jar", "");

	const auto command = buildLaunchCommand(scratch / "Converter", "Vic2ToHoI4.jar", LaunchStyle::Linux);

	ASSERT_TRUE(command);
	EXPECT_TRUE(command->commandLine.string().ends_with(" && exec java -jar 'Vic2ToHoI4.jar'"));
}
