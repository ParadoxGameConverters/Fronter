#ifndef PLAYSET_MANAGER_H
#define PLAYSET_MANAGER_H
#include "ModInstaller.h"
#include <cstdint>
#include <filesystem>
#include <string>

// Registers a freshly copied mod with Paradox launcher by writing into launcher's sqlite database,
// so the player finds a ready-made playset "<converter>: <mod>" when they open the launcher.
namespace PlaysetManager
{
// launcher-v2.sqlite or launcher-v2_openbeta.sqlite, whichever was used last. Empty if the game has no launcher database.
[[nodiscard]] std::filesystem::path getLastUpdatedLauncherDbPath(const std::filesystem::path& gameDocsDirectory);

// Creates (or with overwritePlayset, reactivates) the playset holding our mod and makes it the active one.
// Returns false (with the reason logged) if the database could not be updated; the mod itself is fine either way.
bool registerPlayset(const std::filesystem::path& dbPath, const std::string& playsetName, const InstalledMod& mod, bool overwritePlayset);

// EU5 has no launcher. The game keeps its playsets in Documents/.../Europa Universalis V/playsets.json and finds mods by folder.
// Recognized by converter name (*ToEU5) or target game (EU5GAME).
[[nodiscard]] bool targetsEU5(const std::string& converterName, const std::string& targetGame);

// Adds a playset holding only our mod to EU5's playsets.json and makes it the active one. A playset of the same name is replaced
// with overwritePlayset, left alone without it. DLC choices are copied from the playset that was active. A missing file is created;
// an unreadable one is left untouched. Returns false (with the reason logged) if the playset could not be registered.
bool registerEU5Playset(const std::filesystem::path& playsetsPath, const std::string& playsetName, const InstalledMod& mod, bool overwritePlayset);

// Random version-4 uuid, the format launcher uses for its ids.
[[nodiscard]] std::string generateUUID();

// Launcher stores timestamps as milliseconds since epoch.
[[nodiscard]] int64_t currentTimeInMilliseconds(); // int64_t, not long long: SQLite::bind has no long long overload on Linux
} // namespace PlaysetManager

#endif // PLAYSET_MANAGER_H
