#include "PlaysetManager.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include "SQLiteCpp/SQLiteCpp.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>

namespace
{
void deactivateCurrentPlayset(SQLite::Database& db)
{
	Log(LogLevel::Debug) << "Deactivating currently active playset.";
	SQLite::Statement query(db, "UPDATE playsets SET isActive=false");
	query.exec();
}

std::string addModToDb(SQLite::Database& db, const InstalledMod& mod)
{
	auto modID = PlaysetManager::generateUUID();
	const auto dirPath = mod.modFolder.string();
	if (!mod.metadataApproach)
	{
		std::filesystem::path targetModPath(mod.targetName);
		targetModPath += ".mod";
		auto gameRegistryId = ("mod" / targetModPath).string();
		std::ranges::replace(gameRegistryId, '\\', '/');

		SQLite::Statement query(db,
			 "INSERT INTO mods(id, status, source, version, gameRegistryId, name, dirPath) "
			 "VALUES(?, 'ready_to_play', 'local', 1, ?, ?, ?)");
		query.bind(1, modID);
		query.bind(2, gameRegistryId);
		query.bind(3, mod.targetName);
		query.bind(4, dirPath);
		query.exec();
	}
	else
	{
		// newer vic3+ mods.
		SQLite::Statement query(db,
			 "INSERT INTO mods(id, status, source, displayName, name, dirPath, metadataStatus) "
			 "VALUES(?, 'ready_to_play', 'local', ?, ?, ?, 'not_applied')");
		query.bind(1, modID);
		query.bind(2, mod.targetName);
		query.bind(3, mod.targetName);
		query.bind(4, dirPath);
		query.exec();
	}
	return modID;
}

void addModToPlayset(SQLite::Database& db, const std::string& modID, const std::string& playsetID)
{
	SQLite::Statement query(db, "INSERT INTO playsets_mods(playsetId, modId, enabled, position) VALUES(?, ?, true, 0)");
	query.bind(1, playsetID);
	query.bind(2, modID);
	query.exec();
}
} // namespace

std::filesystem::path PlaysetManager::getLastUpdatedLauncherDbPath(const std::filesystem::path& gameDocsDirectory)
{
	std::filesystem::path latestDb;
	std::filesystem::file_time_type lastWrite{};
	for (const auto* name: {"launcher-v2.sqlite", "launcher-v2_openbeta.sqlite"})
	{
		const auto dbPath = gameDocsDirectory / name;
		if (!commonItems::DoesFileExist(dbPath))
			continue;
		std::error_code errorCode;
		const auto writeTime = std::filesystem::last_write_time(dbPath, errorCode);
		if (errorCode)
			continue;
		if (latestDb.empty() || lastWrite < writeTime)
		{
			lastWrite = writeTime;
			latestDb = dbPath;
		}
	}
	return latestDb;
}

bool PlaysetManager::registerPlayset(const std::filesystem::path& dbPath, const std::string& playsetName, const InstalledMod& mod, const bool overwritePlayset)
{
	try
	{
		SQLite::Database db(dbPath, SQLite::OPEN_READWRITE);
		db.setBusyTimeout(5000); // launcher may be holding the database for a moment.
		const auto now = currentTimeInMilliseconds();

		// Either everything goes in, or nothing does. A half-made playset confuses the launcher.
		SQLite::Transaction transaction(db);

		SQLite::Statement existing(db, "SELECT id FROM playsets WHERE name = ? ORDER BY createdOn DESC LIMIT 1");
		existing.bind(1, playsetName);
		if (existing.executeStep())
		{
			if (!overwritePlayset)
			{
				Log(LogLevel::Notice) << "Playset " << playsetName << " already exists, select it and play. Have fun!  -- Paradox Game Converters Team";
				return true;
			}

			const std::string playsetID = existing.getColumn(0).getString();
			existing.reset();
			deactivateCurrentPlayset(db);
			Log(LogLevel::Notice) << "Reactivating existing playset " << playsetName << ".";
			SQLite::Statement reactivate(db, "UPDATE playsets SET isActive=true, isRemoved=false, updatedOn = ? WHERE id = ?");
			reactivate.bind(1, now);
			reactivate.bind(2, playsetID);
			reactivate.exec();
			transaction.commit();
			Log(LogLevel::Notice) << "Have fun! -- Paradox Game Converters Team";
			return true;
		}
		existing.reset();

		deactivateCurrentPlayset(db);
		const auto playsetID = generateUUID();
		SQLite::Statement insert(db,
			 "INSERT INTO playsets(id, name, isActive, isRemoved, hasNotApprovedChanges, createdOn) "
			 "VALUES(?, ?, true, false, false, ?)");
		insert.bind(1, playsetID);
		insert.bind(2, playsetName);
		insert.bind(3, now);
		insert.exec();

		const auto modID = addModToDb(db, mod);
		addModToPlayset(db, modID, playsetID);
		transaction.commit();
		Log(LogLevel::Notice) << "Playset " << playsetName << " created, select it and play. Have fun! -- Paradox Game Converters Team";
		return true;
	}
	catch (std::exception& e)
	{
		Log(LogLevel::Error) << e.what();
		Log(LogLevel::Notice) << "Adding mod/playset to the launcher failed. You need to do it yourself.";
		return false;
	}
}

std::string PlaysetManager::generateUUID()
{
	static std::mt19937 generator{std::random_device{}()};
	std::uniform_int_distribution<int> distribution(0, 255);

	std::ostringstream uuid;
	uuid << std::hex << std::setfill('0');
	for (auto byte = 0; byte < 16; ++byte)
	{
		auto value = distribution(generator);
		if (byte == 6)
			value = (value & 0x0F) | 0x40; // version 4
		if (byte == 8)
			value = (value & 0x3F) | 0x80; // variant 1
		uuid << std::setw(2) << value;
		if (byte == 3 || byte == 5 || byte == 7 || byte == 9)
			uuid << '-';
	}
	return uuid.str();
}

long long PlaysetManager::currentTimeInMilliseconds()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
