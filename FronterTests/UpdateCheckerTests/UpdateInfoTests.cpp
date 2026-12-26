#include "UpdateChecker/UpdateInfo.h"
#include "gtest/gtest.h"

namespace
{
const std::string releaseJson = R"({
	"name": "1.2.0 \"Gradis\"",
	"tag_name": "1.2.0",
	"body": "Fixed things.",
	"assets": [
		{ "name": "EU5ToVic3-1.2.0-linux-x64.zip", "browser_download_url": "https://example.com/linux.zip" },
		{ "name": "EU5ToVic3-1.2.0-WIN-x64.exe", "browser_download_url": "https://example.com/win.exe" },
		{ "name": "EU5ToVic3-1.2.0-osx-x64.zip", "browser_download_url": "https://example.com/osx.zip" }
	]
})";
}

TEST(UpdateInfoTests, ReleaseNameAndNotesAreRead)
{
	const auto info = parseReleaseInfo(releaseJson, AssetPlatform::Windows);

	EXPECT_EQ("1.2.0 \"Gradis\"", info.version);
	EXPECT_EQ("Fixed things.", info.description);
}

TEST(UpdateInfoTests, DownloadMatchesThePlatform)
{
	EXPECT_EQ("https://example.com/win.exe", parseReleaseInfo(releaseJson, AssetPlatform::Windows).zipURL); // case doesn't matter
	EXPECT_EQ("https://example.com/linux.zip", parseReleaseInfo(releaseJson, AssetPlatform::Linux).zipURL);
	EXPECT_EQ("https://example.com/osx.zip", parseReleaseInfo(releaseJson, AssetPlatform::OSX).zipURL);
}

TEST(UpdateInfoTests, ReleaseWithoutOurAssetHasNoDownload)
{
	const auto info = parseReleaseInfo(R"({"name": "1.0", "assets": [{"name": "source.zip", "browser_download_url": "x"}]})", AssetPlatform::Windows);

	EXPECT_EQ("1.0", info.version);
	EXPECT_FALSE(info.zipURL);
}

TEST(UpdateInfoTests, UnnamedReleaseFallsBackToItsTag)
{
	EXPECT_EQ("1.2.0", parseReleaseInfo(R"({"name": null, "tag_name": "1.2.0"})", AssetPlatform::Windows).version);
}

TEST(UpdateInfoTests, OddFieldsDoNotBreakParsing)
{
	// GitHub sends null bodies for releases without notes; used to throw and lose the whole release.
	const auto info = parseReleaseInfo(R"({"name": "1.0", "body": null, "assets": "nope"})", AssetPlatform::Windows);

	EXPECT_EQ("1.0", info.version);
	EXPECT_TRUE(info.description.empty());
	EXPECT_FALSE(info.zipURL);
}

TEST(UpdateInfoTests, BrokenJsonGivesEmptyInfo)
{
	EXPECT_TRUE(parseReleaseInfo("<html>rate limited</html>", AssetPlatform::Windows).version.empty());
	EXPECT_TRUE(parseReleaseInfo("[1, 2, 3]", AssetPlatform::Windows).version.empty());
	EXPECT_TRUE(parseReleaseInfo("", AssetPlatform::Windows).version.empty());
}

TEST(UpdateInfoTests, DifferentCommitMeansUpdate)
{
	EXPECT_TRUE(isNewerCommit("0f1e2d3c", "a1b2c3d4"));
}

TEST(UpdateInfoTests, SameCommitMeansNoUpdate)
{
	EXPECT_FALSE(isNewerCommit("a1b2c3d4", "a1b2c3d4\n"));
	EXPECT_FALSE(isNewerCommit(" a1b2c3d4\r\n", "a1b2c3d4"));
}

TEST(UpdateInfoTests, UselessAnswersMeanNoUpdate)
{
	EXPECT_FALSE(isNewerCommit("a1b2c3d4", ""));
	EXPECT_FALSE(isNewerCommit("a1b2c3d4", " \n"));
	EXPECT_FALSE(isNewerCommit("a1b2c3d4", "<!DOCTYPE html><title>404</title>"));
}

TEST(UpdateInfoTests, OlderCommitIsBehindRelease)
{
	EXPECT_TRUE(isBehindRelease(R"({"status": "behind", "ahead_by": 0, "behind_by": 5})"));
}

TEST(UpdateInfoTests, NewerOrBranchedCommitIsNotBehindRelease)
{
	EXPECT_FALSE(isBehindRelease(R"({"status": "ahead", "ahead_by": 5, "behind_by": 0})"));
	EXPECT_FALSE(isBehindRelease(R"({"status": "diverged", "ahead_by": 2, "behind_by": 1})"));
	EXPECT_FALSE(isBehindRelease(R"({"status": "identical", "ahead_by": 0, "behind_by": 0})"));
}

TEST(UpdateInfoTests, CommitUnknownToGitHubIsNotBehindRelease)
{
	EXPECT_FALSE(isBehindRelease(R"({"message": "Not Found", "status": "404"})"));
}

TEST(UpdateInfoTests, UnusableComparisonMeansBehindRelease)
{
	EXPECT_TRUE(isBehindRelease(R"({"message": "API rate limit exceeded"})"));
	EXPECT_TRUE(isBehindRelease("<html>bad gateway</html>"));
	EXPECT_TRUE(isBehindRelease(""));
}

TEST(UpdateInfoTests, MessageBodyShowsVersionAndNotes)
{
	UpdateInfo info;
	info.version = "1.2.0";
	info.description = "Fixed \xC5\xBEupanije.";

	EXPECT_EQ(L"New version!\n\nVersion: 1.2.0\n\nFixed županije.", getUpdateMessageBody(L"New version!", info));
}
