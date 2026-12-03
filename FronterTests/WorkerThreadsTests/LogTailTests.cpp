#include "TestHelpers.h"
#include "WorkerThreads/LogWatcher/LogTail.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

using testing::ElementsAre;
using testing::IsEmpty;

TEST(LogTailTests, MissingLogYieldsNothingUntilItAppears)
{
	const ScratchFolder scratch("LogTailMissing");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), IsEmpty());

	scratch.write("log.txt", "first\n");
	EXPECT_THAT(tail.readNewLines(), ElementsAre("first"));
}

TEST(LogTailTests, EachLineIsReturnedOnlyOnce)
{
	const ScratchFolder scratch("LogTailOnce");
	scratch.write("log.txt", "one\ntwo\n");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), ElementsAre("one", "two"));
	EXPECT_THAT(tail.readNewLines(), IsEmpty());

	scratch.append("log.txt", "three\n");
	EXPECT_THAT(tail.readNewLines(), ElementsAre("three"));
}

TEST(LogTailTests, HalfWrittenLineWaitsForItsNewline)
{
	const ScratchFolder scratch("LogTailHalf");
	scratch.write("log.txt", "2026-12-03 11:00:00 [INFO] Loading prov");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), IsEmpty());

	scratch.append("log.txt", "inces.\n");
	EXPECT_THAT(tail.readNewLines(), ElementsAre("2026-12-03 11:00:00 [INFO] Loading provinces."));
}

TEST(LogTailTests, FinalReadFlushesUnterminatedLine)
{
	const ScratchFolder scratch("LogTailFlush");
	scratch.write("log.txt", "complete\nlast words");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), ElementsAre("complete"));
	EXPECT_THAT(tail.readNewLines(true), ElementsAre("last words"));
	EXPECT_THAT(tail.readNewLines(true), IsEmpty());
}

TEST(LogTailTests, ClearedLogIsReadFromTheTop)
{
	const ScratchFolder scratch("LogTailCleared");
	scratch.write("log.txt", "old conversion, line one\nold conversion, line two\n");
	LogTail tail(scratch / "log.txt");
	EXPECT_THAT(tail.readNewLines(), ElementsAre("old conversion, line one", "old conversion, line two"));

	scratch.write("log.txt", "new conversion\n");
	EXPECT_THAT(tail.readNewLines(), ElementsAre("new conversion"));
}

TEST(LogTailTests, WindowsLineEndingsAreStripped)
{
	const ScratchFolder scratch("LogTailCRLF");
	scratch.write("log.txt", "one\r\ntwo\r\n");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), ElementsAre("one", "two"));
}

TEST(LogTailTests, EmptyLinesArePreserved)
{
	const ScratchFolder scratch("LogTailEmpty");
	scratch.write("log.txt", "one\n\nthree\n");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), ElementsAre("one", "", "three"));
}

TEST(LogTailTests, UTF8IsPassedThroughUntouched)
{
	const ScratchFolder scratch("LogTailUTF8");
	scratch.write("log.txt", "Hrvatska \xC5\xBEupanija\n");
	LogTail tail(scratch / "log.txt");

	EXPECT_THAT(tail.readNewLines(), ElementsAre("Hrvatska \xC5\xBEupanija"));
}
