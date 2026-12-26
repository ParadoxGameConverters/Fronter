#include "UpdateInfo.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace
{
std::string stripWhitespace(std::string text)
{
	std::erase_if(text, [](const unsigned char character) {
		return std::isspace(character);
	});
	return text;
}

std::string getStringField(const json& object, const std::string& field)
{
	if (!object.is_object())
		return {};
	const auto itr = object.find(field);
	if (itr == object.end() || !itr->is_string())
		return {};
	return itr->get<std::string>();
}

std::string assetSuffix(const AssetPlatform platform)
{
	switch (platform)
	{
		case AssetPlatform::Windows:
			return "-win-x64.exe";
		case AssetPlatform::OSX:
			return "-osx-x64.zip";
		case AssetPlatform::Linux:
		default:
			return "-linux-x64.zip";
	}
}
} // namespace

UpdateInfo parseReleaseInfo(const std::string& jsonResponse, const AssetPlatform platform)
{
	UpdateInfo info;
	const auto releaseJson = json::parse(jsonResponse, nullptr, false);
	if (releaseJson.is_discarded() || !releaseJson.is_object())
	{
		Log(LogLevel::Warning) << "Could not read release information from GitHub.";
		return info;
	}

	info.description = getStringField(releaseJson, "body");
	info.version = getStringField(releaseJson, "name");
	if (info.version.empty())
		info.version = getStringField(releaseJson, "tag_name");

	const auto suffix = assetSuffix(platform);
	if (const auto assets = releaseJson.find("assets"); assets != releaseJson.end() && assets->is_array())
	{
		for (const auto& asset: *assets)
		{
			auto assetName = getStringField(asset, "name");
			std::ranges::transform(assetName, assetName.begin(), [](const unsigned char c) {
				return static_cast<char>(std::tolower(c));
			});
			const auto downloadURL = getStringField(asset, "browser_download_url");
			if (assetName.ends_with(suffix) && !downloadURL.empty())
			{
				info.zipURL = downloadURL;
				break;
			}
		}
	}

	if (!info.zipURL)
		Log(LogLevel::Warning) << "Release " << info.version << " doesn't have a " << suffix << " asset.";
	return info;
}

bool isNewerCommit(const std::string& localCommitId, const std::string& remoteCommitId)
{
	const auto remote = stripWhitespace(remoteCommitId);
	if (remote.empty())
		return false;
	// A commit id is a hex hash. Anything else (an error page, a captive portal...) tells us nothing.
	if (!std::ranges::all_of(remote, [](const unsigned char character) {
			 return std::isxdigit(character);
		 }))
	{
		Log(LogLevel::Debug) << "Published commit id is not a commit id, ignoring it.";
		return false;
	}
	return stripWhitespace(localCommitId) != remote;
}

bool isBehindRelease(const std::string& jsonResponse)
{
	const auto status = getStringField(json::parse(jsonResponse, nullptr, false), "status");
	return status != "ahead" && status != "identical" && status != "diverged" && status != "404";
}

std::wstring getUpdateMessageBody(const std::wstring& baseBody, const UpdateInfo& updateInfo)
{
	auto body = baseBody;
	body.append(L"\n\n");
	body.append(commonItems::convertUTF8ToUTF16("Version: " + updateInfo.version));
	body.append(L"\n\n");
	body.append(commonItems::convertUTF8ToUTF16(updateInfo.description));
	return body;
}
