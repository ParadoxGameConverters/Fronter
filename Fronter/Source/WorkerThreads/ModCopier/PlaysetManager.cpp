#include "PlaysetManager.h"
#include "../../Utils/PathString.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include "SQLiteCpp/SQLiteCpp.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>

using ordered_json = nlohmann::ordered_json; // keeps EU5's own key order in playsets.json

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

// EU5 refers to mods by absolute path with forward slashes and a trailing slash, in UTF-8.
std::string eu5ModPath(const std::filesystem::path& modFolder)
{
	const auto u8Path = modFolder.generic_u8string();
	std::string path(u8Path.begin(), u8Path.end());
	if (!path.ends_with('/'))
		path += '/';
	return path;
}

bool isPlaysetNamed(const ordered_json& playset, const std::string& playsetName)
{
	return playset.is_object() && playset.contains("name") && playset["name"].is_string() && playset["name"].get<std::string>() == playsetName;
}

// The game writes isActive only on the playset it loads.
bool isActivePlayset(const ordered_json& playset)
{
	return playset.is_object() && playset.contains("isActive") && playset["isActive"].is_boolean() && playset["isActive"].get<bool>();
}

// Whatever DLC the player had switched on stays on in our playset.
std::optional<ordered_json> activePlaysetDLC(const ordered_json& playsets)
{
	for (const auto& playset: playsets)
		if (isActivePlayset(playset) && playset.contains("DLC"))
			return playset["DLC"];
	return std::nullopt;
}

// Missing file: a fresh EU5 install that never opened its mod menu. Starts the file the way the game does.
// Returns nullopt for a file we can't read or don't understand, so the player's playsets are never overwritten by our guess.
std::optional<ordered_json> readPlaysets(const std::filesystem::path& playsetsPath)
{
	if (!commonItems::DoesFileExist(playsetsPath))
		return ordered_json{{"file_version", "1.0.0"}, {"playsets", ordered_json::array()}};

	std::ifstream stream(playsetsPath, std::ios::binary);
	auto playsets = ordered_json::parse(stream, nullptr, false);
	if (playsets.is_discarded() || !playsets.is_object() || !playsets.contains("playsets") || !playsets["playsets"].is_array())
	{
		Log(LogLevel::Error) << pathToUTF8(playsetsPath) << " is not a playset list we understand, leaving it alone.";
		return std::nullopt;
	}
	return playsets;
}

// Through a temporary file, so a failed write never leaves the game with half a playsets.json.
void writePlaysets(const std::filesystem::path& playsetsPath, const ordered_json& playsets)
{
	auto temporaryPath = playsetsPath;
	temporaryPath += ".tmp";
	{
		std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
		stream << playsets.dump(1, '\t') << '\n'; // tabs, like the game, and no BOM.
		if (!stream)
			throw std::runtime_error("Could not write " + pathToUTF8(temporaryPath));
	}
	std::filesystem::rename(temporaryPath, playsetsPath);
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

bool PlaysetManager::targetsEU5(const std::string& converterName, const std::string& targetGame)
{
	auto name = converterName;
	std::ranges::transform(name, name.begin(), [](const unsigned char character) {
		return static_cast<char>(std::tolower(character));
	});
	return name.ends_with("toeu5") || targetGame == "EU5GAME";
}

bool PlaysetManager::registerEU5Playset(const std::filesystem::path& playsetsPath,
	 const std::string& playsetName,
	 const InstalledMod& mod,
	 const bool overwritePlayset)
{
	try
	{
		auto file = readPlaysets(playsetsPath);
		if (!file)
		{
			Log(LogLevel::Notice) << "Adding mod/playset to the game failed. You need to do it yourself in the game's Mods & DLCs menu.";
			return false;
		}
		auto& playsets = (*file)["playsets"];

		if (std::ranges::any_of(playsets, [&playsetName](const ordered_json& playset) {
				 return isPlaysetNamed(playset, playsetName);
			 }))
		{
			if (!overwritePlayset)
			{
				Log(LogLevel::Notice) << "Playset " << playsetName
											 << " already exists, select it in the game's Mods & DLCs menu and play. Have fun!  -- Paradox Game Converters Team";
				return true;
			}
			Log(LogLevel::Info) << "Replacing previous playset " << playsetName << ".";
		}

		auto newPlayset = ordered_json::object();
		newPlayset["name"] = playsetName;
		newPlayset["isActive"] = true;
		newPlayset["isAutomaticallySorted"] = true;
		newPlayset["orderedListMods"] = ordered_json::array({{{"path", eu5ModPath(mod.modFolder)}, {"isEnabled", true}}});
		if (const auto dlc = activePlaysetDLC(playsets); dlc)
			newPlayset["DLC"] = *dlc;
		else
			Log(LogLevel::Debug) << "No active playset to take DLC choices from, the game will use its defaults.";

		// Old playsets of the same name go, earlier duplicates included. Every other playset is kept, only switched off.
		ordered_json keptPlaysets = ordered_json::array();
		for (auto& playset: playsets)
		{
			if (isPlaysetNamed(playset, playsetName))
				continue;
			if (playset.is_object())
				playset.erase("isActive");
			keptPlaysets.push_back(std::move(playset));
		}
		keptPlaysets.push_back(std::move(newPlayset));
		playsets = std::move(keptPlaysets);

		writePlaysets(playsetsPath, *file);
		Log(LogLevel::Notice) << "Playset " << playsetName << " created and made active. Start the game and play. Have fun! -- Paradox Game Converters Team";
		return true;
	}
	catch (std::exception& e)
	{
		Log(LogLevel::Error) << e.what();
		Log(LogLevel::Notice) << "Adding mod/playset to the game failed. Is the game still running? You need to do it yourself in the game's Mods & DLCs menu.";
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

int64_t PlaysetManager::currentTimeInMilliseconds()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
