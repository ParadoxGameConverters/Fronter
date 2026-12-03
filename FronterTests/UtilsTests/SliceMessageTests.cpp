#include "Utils/SliceMessage.h"
#include "gtest/gtest.h"

TEST(SliceMessageTests, StandardLineIsSlicedIntoTimestampLevelAndMessage)
{
	const auto logMessage = sliceMessage("2026-12-03 11:00:00 [WARNING] Province 12 has no owner.");

	EXPECT_EQ("2026-12-03 11:00:00", logMessage.timestamp);
	EXPECT_EQ(LogLevel::Warning, logMessage.logLevel);
	EXPECT_EQ("Province 12 has no owner.", logMessage.message);
}

TEST(SliceMessageTests, EveryLogLevelIsRecognized)
{
	EXPECT_EQ(LogLevel::Info, sliceMessage("2026-12-03 11:00:00 [INFO] x").logLevel);
	EXPECT_EQ(LogLevel::Warning, sliceMessage("2026-12-03 11:00:00 [WARNING] x").logLevel);
	EXPECT_EQ(LogLevel::Warning, sliceMessage("2026-12-03 11:00:00 [WARN] x").logLevel);
	EXPECT_EQ(LogLevel::Error, sliceMessage("2026-12-03 11:00:00 [ERROR] x").logLevel);
	EXPECT_EQ(LogLevel::Progress, sliceMessage("2026-12-03 11:00:00 [PROGRESS] 45").logLevel);
	EXPECT_EQ(LogLevel::Notice, sliceMessage("2026-12-03 11:00:00 [NOTICE] x").logLevel);
	EXPECT_EQ(LogLevel::Debug, sliceMessage("2026-12-03 11:00:00 [DEBUG] x").logLevel);
}

TEST(SliceMessageTests, UnknownLevelIsTreatedAsDebug)
{
	EXPECT_EQ(LogLevel::Debug, sliceMessage("2026-12-03 11:00:00 [CHATTER] x").logLevel);
}

TEST(SliceMessageTests, PaddedLevelIsTolerated)
{
	// commonItems right-aligns the level: "    [ERROR]", "   [NOTICE]", "     [INFO]".
	const auto logMessage = sliceMessage("2026-12-03 11:00:00    [ERROR] Boom.");

	EXPECT_EQ(LogLevel::Error, logMessage.logLevel);
	EXPECT_EQ("Boom.", logMessage.message);
}

TEST(SliceMessageTests, VersionDumpIsKeptVerbatimAsInfo)
{
	const auto logMessage = sliceMessage("************ Converter v1.0 [built 2026-12-03] ************");

	EXPECT_EQ(LogLevel::Info, logMessage.logLevel);
	EXPECT_TRUE(logMessage.timestamp.empty());
	EXPECT_EQ("************ Converter v1.0 [built 2026-12-03] ************", logMessage.message);
}

TEST(SliceMessageTests, ForeignLineIsKeptVerbatimAsInfo)
{
	const auto logMessage = sliceMessage("Exception in thread main [java.lang.NullPointerException]");

	EXPECT_EQ(LogLevel::Info, logMessage.logLevel);
	EXPECT_EQ("Exception in thread main [java.lang.NullPointerException]", logMessage.message);
}

TEST(SliceMessageTests, UnclosedBracketIsKeptVerbatim)
{
	const auto logMessage = sliceMessage("2026-12-03 11:00:00 [ERROR something broke");

	EXPECT_EQ(LogLevel::Info, logMessage.logLevel);
	EXPECT_EQ("2026-12-03 11:00:00 [ERROR something broke", logMessage.message);
}

TEST(SliceMessageTests, LevelWithoutMessageDoesNotCrash)
{
	// Used to throw std::out_of_range in the log thread, taking the whole frontend down.
	const auto logMessage = sliceMessage("2026-12-03 11:00:00 [INFO]");

	EXPECT_EQ(LogLevel::Info, logMessage.logLevel);
	EXPECT_TRUE(logMessage.message.empty());
}

TEST(SliceMessageTests, LevelWithoutSpaceBeforeMessageKeepsWholeMessage)
{
	EXPECT_EQ("Done.", sliceMessage("2026-12-03 11:00:00 [NOTICE]Done.").message);
}

TEST(SliceMessageTests, CarriageReturnIsStripped)
{
	EXPECT_EQ("Windows line.", sliceMessage("2026-12-03 11:00:00 [INFO] Windows line.\r").message);
	EXPECT_EQ("not standard", sliceMessage("not standard\r").message);
}

TEST(SliceMessageTests, EmptyLineIsEmptyInfo)
{
	const auto logMessage = sliceMessage("");

	EXPECT_EQ(LogLevel::Info, logMessage.logLevel);
	EXPECT_TRUE(logMessage.message.empty());
}
