#include "UpdateChecker.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <curl/curl.h>
#include <fstream>
#include <mutex>
#include <sstream>



namespace
{
size_t writer(const char* data, const size_t size, const size_t nmemb, std::string* writerData)
{
	if (!writerData)
		return 0;
	writerData->append(data, size * nmemb);
	return size * nmemb;
}

void initializeCurl()
{
	static std::once_flag curlInitialized;
	std::call_once(curlInitialized, [] {
		curl_global_init(CURL_GLOBAL_DEFAULT);
	});
}
} // namespace

std::optional<std::string> fetchURL(const std::string& url, const bool keepErrorPages)
{
	if (url.empty())
		return std::nullopt;
	initializeCurl();

	auto* conn = curl_easy_init();
	if (!conn)
	{
		Log(LogLevel::Warning) << "Failed to create CURL connection.";
		return std::nullopt;
	}

	std::string buffer;
	char errorBuffer[CURL_ERROR_SIZE]{};
	curl_easy_setopt(conn, CURLOPT_ERRORBUFFER, errorBuffer);
	curl_easy_setopt(conn, CURLOPT_URL, url.c_str());
	curl_easy_setopt(conn, CURLOPT_USERAGENT, "ParadoxGameConverters");
	curl_easy_setopt(conn, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(conn, CURLOPT_FAILONERROR, keepErrorPages ? 0L : 1L); // a 404 page is not a commit id.
	curl_easy_setopt(conn, CURLOPT_CONNECTTIMEOUT, 5L);
	curl_easy_setopt(conn, CURLOPT_TIMEOUT, 15L);
	curl_easy_setopt(conn, CURLOPT_WRITEFUNCTION, writer);
	curl_easy_setopt(conn, CURLOPT_WRITEDATA, &buffer);
	// Certificates are verified against windows' own certificate store (or system's bundle elsewhere).
	curl_easy_setopt(conn, CURLOPT_SSL_VERIFYPEER, 1L);
#ifdef _WIN32
	curl_easy_setopt(conn, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
#endif

	const auto code = curl_easy_perform(conn);
	curl_easy_cleanup(conn);

	if (code != CURLE_OK)
	{
		Log(LogLevel::Debug) << "Could not fetch " << url << ": " << (errorBuffer[0] ? errorBuffer : curl_easy_strerror(code));
		return std::nullopt;
	}
	return buffer;
}

bool isUpdateAvailable(const std::filesystem::path& commitIdFilePath, const std::string& commitIdURL, const std::string& converterName)
{
	if (!commonItems::DoesFileExist(commitIdFilePath))
		return false;

	std::ifstream commitIdFile(commitIdFilePath);
	std::string localCommitId;
	commitIdFile >> localCommitId;
	commitIdFile.close();
	if (localCommitId.empty())
		return false;

	const auto latestReleaseCommitId = fetchURL(commitIdURL);
	if (!latestReleaseCommitId)
		return false;

	if (!isNewerCommit(localCommitId, *latestReleaseCommitId))
		return false;

	// Commits differ, but ours may be the newer one.
	std::string releaseCommitId;
	std::istringstream(*latestReleaseCommitId) >> releaseCommitId;
	// The second page skips the list of changed files, which can be huge.
	const auto compareURL = "https://api.github.com/repos/ParadoxGameConverters/" + converterName + "/compare/" + releaseCommitId + "..." + localCommitId;
	const auto comparison = fetchURL(compareURL + "?per_page=1&page=2", true);
	return !comparison || isBehindRelease(*comparison);
}

UpdateInfo getLatestReleaseInfo(const std::string& converterName)
{
	const auto jsonResponse = fetchURL("https://api.github.com/repos/ParadoxGameConverters/" + converterName + "/releases/latest");
	if (!jsonResponse)
		return {};
	return parseReleaseInfo(*jsonResponse);
}
