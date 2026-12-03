#include "SQLiteCpp/SQLiteCpp.h"
#include "TestHelpers.h"
#include "WorkerThreads/ModCopier/PlaysetManager.h"
#include "gtest/gtest.h"
#include <regex>

namespace
{
// The parts of Paradox launcher's launcher-v2.sqlite schema we touch (taken from a Victoria 3 install, December 2026).
std::filesystem::path createLauncherDb(const ScratchFolder& scratch, const std::string& name = "launcher-v2.sqlite")
{
	const auto dbPath = scratch / name;
	SQLite::Database db(dbPath, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
	db.exec(R"(CREATE TABLE playsets (id char(36) not null, name varchar(255) not null, isActive boolean, loadOrder varchar(255),
		createdOn datetime not null, updatedOn datetime, isRemoved boolean not null default false,
		hasNotApprovedChanges boolean not null default '0', primary key (id)))");
	db.exec(R"(CREATE TABLE mods (id char(36) not null, gameRegistryId text, name varchar(255), displayName varchar(255), version varchar(255),
		dirPath text, status text not null, source text not null,
		metadataStatus text check (metadataStatus in ('not_applied', 'missing', 'parsing_error', 'applied', 'validation_error')) not null default 'not_applied',
		primary key (id)))");
	db.exec(R"(CREATE TABLE playsets_mods (playsetId char(36) not null, modId char(36) not null, enabled boolean default '1', position integer,
		foreign key(playsetId) references playsets(id) on delete CASCADE, foreign key(modId) references mods(id) on delete CASCADE))");
	db.exec("INSERT INTO playsets(id, name, isActive, createdOn) VALUES('player-own-playset', 'My usual mods', true, 1796295499035)");
	return dbPath;
}

InstalledMod vic3Mod(const ScratchFolder& scratch)
{
	return {.targetName = "MyWorld", .modFolder = scratch / "mod/MyWorld", .metadataApproach = true};
}

int countRows(const std::filesystem::path& dbPath, const std::string& query)
{
	SQLite::Database db(dbPath);
	return db.execAndGet(query).getInt();
}
} // namespace

TEST(PlaysetManagerTests, NewPlaysetIsCreatedActiveWithTheMod)
{
	const ScratchFolder scratch("PlaysetNew");
	const auto dbPath = createLauncherDb(scratch);

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));

	SQLite::Database db(dbPath);
	SQLite::Statement playset(db, "SELECT id, isActive, isRemoved, createdOn FROM playsets WHERE name = 'EU5ToVic3: MyWorld'");
	ASSERT_TRUE(playset.executeStep());
	EXPECT_EQ(1, playset.getColumn(1).getInt());
	EXPECT_EQ(0, playset.getColumn(2).getInt());
	const auto playsetID = playset.getColumn(0).getString();

	SQLite::Statement mod(db,
		 "SELECT mods.name, mods.displayName, mods.dirPath, mods.status, mods.metadataStatus, playsets_mods.position FROM mods "
		 "JOIN playsets_mods ON playsets_mods.modId = mods.id WHERE playsets_mods.playsetId = ?");
	mod.bind(1, playsetID);
	ASSERT_TRUE(mod.executeStep());
	EXPECT_EQ("MyWorld", mod.getColumn(0).getString());
	EXPECT_EQ("MyWorld", mod.getColumn(1).getString());
	EXPECT_EQ((scratch / "mod/MyWorld").string(), mod.getColumn(2).getString());
	EXPECT_EQ("ready_to_play", mod.getColumn(3).getString());
	EXPECT_EQ("not_applied", mod.getColumn(4).getString());
	EXPECT_EQ(0, mod.getColumn(5).getInt());
}

TEST(PlaysetManagerTests, CreationTimeIsInMillisecondsLikeLauncherWrites)
{
	// Used to be in system clock ticks, 10.000 times too large on windows.
	const ScratchFolder scratch("PlaysetTime");
	const auto dbPath = createLauncherDb(scratch);
	const auto before = PlaysetManager::currentTimeInMilliseconds();

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));

	SQLite::Database db(dbPath);
	const auto createdOn = db.execAndGet("SELECT createdOn FROM playsets WHERE name = 'EU5ToVic3: MyWorld'").getInt64();
	EXPECT_GE(createdOn, before);
	EXPECT_LE(createdOn, PlaysetManager::currentTimeInMilliseconds());
}

TEST(PlaysetManagerTests, PlayersOwnPlaysetIsDeactivatedNotTouchedOtherwise)
{
	const ScratchFolder scratch("PlaysetDeactivate");
	const auto dbPath = createLauncherDb(scratch);

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));

	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE isActive = true"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'My usual mods' AND isActive = false AND isRemoved = false"));
}

TEST(PlaysetManagerTests, OldStyleModIsRegisteredWithItsGameRegistryId)
{
	const ScratchFolder scratch("PlaysetOldStyle");
	const auto dbPath = createLauncherDb(scratch);
	const InstalledMod mod{.targetName = "MyWorld", .modFolder = scratch / "mod/MyWorld", .metadataApproach = false};

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "CK3ToEU4: MyWorld", mod, false));

	SQLite::Database db(dbPath);
	EXPECT_EQ("mod/MyWorld.mod", db.execAndGet("SELECT gameRegistryId FROM mods WHERE name = 'MyWorld'").getString());
}

TEST(PlaysetManagerTests, ExistingPlaysetIsLeftAloneWithoutOverwrite)
{
	const ScratchFolder scratch("PlaysetExisting");
	const auto dbPath = createLauncherDb(scratch);
	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));
	{
		SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
		db.exec("UPDATE playsets SET isActive = (name = 'My usual mods')");
	}

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));

	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'EU5ToVic3: MyWorld'"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'My usual mods' AND isActive = true"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM mods"));
}

TEST(PlaysetManagerTests, ExistingPlaysetIsReactivatedWithOverwrite)
{
	const ScratchFolder scratch("PlaysetReactivate");
	const auto dbPath = createLauncherDb(scratch);
	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));
	{
		SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
		db.exec("UPDATE playsets SET isActive = (name = 'My usual mods'), isRemoved = (name = 'EU5ToVic3: MyWorld')");
	}

	ASSERT_TRUE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), true));

	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE isActive = true"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'EU5ToVic3: MyWorld' AND isActive = true AND isRemoved = false"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM mods"));
}

TEST(PlaysetManagerTests, UnusableDatabaseIsReportedNotThrown)
{
	const ScratchFolder scratch("PlaysetBroken");
	const auto notADb = scratch.write("launcher-v2.sqlite", "this is not a database");

	EXPECT_FALSE(PlaysetManager::registerPlayset(notADb, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));
	EXPECT_FALSE(PlaysetManager::registerPlayset(scratch / "missing.sqlite", "EU5ToVic3: MyWorld", vic3Mod(scratch), false));
}

TEST(PlaysetManagerTests, HalfFinishedRegistrationIsRolledBack)
{
	// A launcher without the playsets_mods table: the playset insert succeeds, linking the mod fails. Nothing may stay behind.
	const ScratchFolder scratch("PlaysetRollback");
	const auto dbPath = createLauncherDb(scratch);
	{
		SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
		db.exec("DROP TABLE playsets_mods");
	}

	EXPECT_FALSE(PlaysetManager::registerPlayset(dbPath, "EU5ToVic3: MyWorld", vic3Mod(scratch), false));

	EXPECT_EQ(0, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'EU5ToVic3: MyWorld'"));
	EXPECT_EQ(0, countRows(dbPath, "SELECT COUNT(*) FROM mods"));
	EXPECT_EQ(1, countRows(dbPath, "SELECT COUNT(*) FROM playsets WHERE name = 'My usual mods' AND isActive = true"));
}

TEST(PlaysetManagerTests, MostRecentlyUsedLauncherDatabaseIsPicked)
{
	const ScratchFolder scratch("PlaysetPickDb");
	EXPECT_TRUE(PlaysetManager::getLastUpdatedLauncherDbPath(scratch.path()).empty());

	const auto stable = scratch.write("launcher-v2.sqlite", "");
	EXPECT_EQ(stable, PlaysetManager::getLastUpdatedLauncherDbPath(scratch.path()));

	const auto beta = scratch.write("launcher-v2_openbeta.sqlite", "");
	std::filesystem::last_write_time(stable, std::filesystem::last_write_time(beta) - std::chrono::hours(1));
	EXPECT_EQ(beta, PlaysetManager::getLastUpdatedLauncherDbPath(scratch.path()));
}

TEST(PlaysetManagerTests, IdsAreUUIDs)
{
	const std::regex uuidFormat("[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}");
	const auto first = PlaysetManager::generateUUID();
	const auto second = PlaysetManager::generateUUID();

	EXPECT_TRUE(std::regex_match(first, uuidFormat)) << first;
	EXPECT_NE(first, second);
}
