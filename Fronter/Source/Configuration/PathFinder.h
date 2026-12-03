#ifndef PATH_FINDER_H
#define PATH_FINDER_H
#include "RequiredFile.h"
#include "RequiredFolder.h"
#include <filesystem>
#include <functional>
#include <optional>

// Works out where required folders and files most likely are before the user picks anything:
// - a previously chosen value wins (if it still exists),
// - "windowsUsersFolder" is relative to user's Documents,
// - "steamFolder" asks steam where game with searchPathID is installed,
// - "direct" is taken as is,
// - "converterFolder" (files only) is relative to the frontend's own folder.
// Anything that doesn't exist on disk is dropped, so the picker starts empty rather than pointing at nonsense.
namespace PathFinder
{
using SteamLookup = std::function<std::optional<std::filesystem::path>(const std::string& steamID)>;

// Documents folder, wherever windows keeps it (it may be redirected to OneDrive), or ~/Documents elsewhere.
[[nodiscard]] std::filesystem::path getUserDocumentsFolder();

[[nodiscard]] std::filesystem::path resolveFolderPath(const RequiredFolder& folder,
	 const std::filesystem::path& documentsFolder,
	 const SteamLookup& steamLookup);

struct ResolvedFile
{
	std::filesystem::path file;				 // Preselected file, if any.
	std::filesystem::path initialDirectory; // Where the file browser should open.
};
[[nodiscard]] ResolvedFile resolveFilePath(const RequiredFile& file, const std::filesystem::path& documentsFolder, const std::filesystem::path& frontendFolder);

// Configs are written on windows with backslashes. Elsewhere those would be part of a file name.
[[nodiscard]] std::filesystem::path portableSearchPath(const std::filesystem::path& searchPath);
} // namespace PathFinder

#endif // PATH_FINDER_H
