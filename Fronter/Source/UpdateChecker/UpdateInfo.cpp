#include "UpdateInfo.h"
#include "Log.h"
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
} // namespace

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
