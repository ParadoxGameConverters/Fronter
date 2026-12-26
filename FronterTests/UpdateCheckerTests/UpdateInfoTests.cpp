#include "UpdateChecker/UpdateInfo.h"
#include "gtest/gtest.h"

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
