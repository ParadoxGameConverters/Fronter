#ifndef UPDATE_CHECKER_H
#define UPDATE_CHECKER_H



#include "UpdateInfo.h"
#include <filesystem>
#include <optional>
#include <string>



// Downloads a small text resource. Fails fast (short timeouts) so a dead network never freezes the frontend.
// Error pages (404 and such) count as failures unless we ask to keep them.
[[nodiscard]] std::optional<std::string> fetchURL(const std::string& url, bool keepErrorPages = false);

// Compares commit_id.txt shipped with the converter against the one published at commitIdURL.
// If they differ, GitHub tells us whether ours is actually older.
// No local commit id (dev build) or no network means no update.
bool isUpdateAvailable(const std::filesystem::path& commitIdFilePath, const std::string& commitIdURL, const std::string& converterName);

// Latest GitHub release of ParadoxGameConverters/<converterName>. Empty info if it can't be fetched.
UpdateInfo getLatestReleaseInfo(const std::string& converterName);

#endif // UPDATE_CHECKER_H
