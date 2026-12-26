#ifndef UPDATE_INFO_H
#define UPDATE_INFO_H



#include <optional>
#include <string>



struct UpdateInfo
{
	std::string version;
	std::string description;
	std::optional<std::string> zipURL;
};

enum class AssetPlatform
{
	Windows,
	Linux,
	OSX
};

#ifdef _WIN32
constexpr auto nativeAssetPlatform = AssetPlatform::Windows;
#elif __APPLE__
constexpr auto nativeAssetPlatform = AssetPlatform::OSX;
#else
constexpr auto nativeAssetPlatform = AssetPlatform::Linux;
#endif

// Reads GitHub's "latest release" json. Missing or broken fields are tolerated; broken json yields empty UpdateInfo.
// zipURL is the download for our platform: *-win-x64.exe on windows, *-linux-x64.zip and *-osx-x64.zip elsewhere.
[[nodiscard]] UpdateInfo parseReleaseInfo(const std::string& jsonResponse, AssetPlatform platform = nativeAssetPlatform);

// Compares the commit id we were built from against the one published online. Whitespace and newlines are ignored.
// An empty remote id means we couldn't learn anything, which is not a reason to bother the user.
[[nodiscard]] bool isNewerCommit(const std::string& localCommitId, const std::string& remoteCommitId);

// Reads GitHub's comparison of the released commit with ours. Builds that are ahead of the release, off on their own branch,
// or unknown to GitHub (404) are not outdated. If GitHub doesn't give a usable answer (rate limit...), we assume we're behind.
[[nodiscard]] bool isBehindRelease(const std::string& jsonResponse);

// Message box body: localized intro, version and release notes.
[[nodiscard]] std::wstring getUpdateMessageBody(const std::wstring& baseBody, const UpdateInfo& updateInfo);

#endif // UPDATE_INFO_H
