#include "PathFinder.h"
#include "OSCompatibilityLayer.h"
#include <algorithm>
#include <cstdlib>
#ifdef _WIN32
#include <ShlObj.h>
#include <Windows.h>
#endif

std::filesystem::path PathFinder::getUserDocumentsFolder()
{
#ifdef _WIN32
	PWSTR documentsPath = nullptr;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documentsPath)) && documentsPath)
	{
		std::filesystem::path documents(documentsPath);
		CoTaskMemFree(documentsPath);
		if (!documents.empty())
			return documents;
	}
	if (const auto* userProfile = std::getenv("USERPROFILE"))
		return std::filesystem::path(userProfile) / "Documents";
#endif
	if (const auto* home = std::getenv("HOME"))
		return std::filesystem::path(home) / "Documents";
	return {};
}

std::filesystem::path PathFinder::portableSearchPath(const std::filesystem::path& searchPath)
{
#ifdef _WIN32
	return searchPath;
#else
	auto pathString = searchPath.string();
	std::ranges::replace(pathString, '\\', '/');
	return pathString;
#endif
}

std::filesystem::path PathFinder::resolveFolderPath(const RequiredFolder& folder, const std::filesystem::path& documentsFolder, const SteamLookup& steamLookup)
{
	std::filesystem::path folderPath;
	if (!folder.getValue().empty() && commonItems::DoesFolderExist(folder.getValue()))
	{
		folderPath = folder.getValue();
	}
	else if (folder.getSearchPathType() == "windowsUsersFolder")
	{
		if (!documentsFolder.empty())
			folderPath = documentsFolder / portableSearchPath(folder.getSearchPath());

		// Some games (EU5) don't make their mod folder until a mod is installed. If the game's documents folder is there, we make it.
		if (folder.getName() == "targetGameModPath" && !folderPath.empty() && !commonItems::DoesFolderExist(folderPath) &&
			 commonItems::DoesFolderExist(folderPath.parent_path()))
		{
			std::error_code errorCode;
			std::filesystem::create_directory(folderPath, errorCode);
		}
	}
	else if (folder.getSearchPathType() == "steamFolder")
	{
		if (steamLookup && !folder.getSearchPathID().empty())
			if (const auto& possiblePath = steamLookup(folder.getSearchPathID()); possiblePath)
			{
				folderPath = *possiblePath;
				if (!folder.getSearchPath().empty())
					folderPath /= portableSearchPath(folder.getSearchPath());
			}
	}
	else if (folder.getSearchPathType() == "direct")
	{
		folderPath = portableSearchPath(folder.getSearchPath());
	}

	if (!commonItems::DoesFolderExist(folderPath))
		folderPath.clear();
	return folderPath;
}

PathFinder::ResolvedFile PathFinder::resolveFilePath(const RequiredFile& file,
	 const std::filesystem::path& documentsFolder,
	 const std::filesystem::path& frontendFolder)
{
	ResolvedFile resolved;
	if (!file.getValue().empty() && commonItems::DoesFileExist(file.getValue()))
	{
		resolved.file = file.getValue();
		resolved.initialDirectory = resolved.file.parent_path();
		return resolved;
	}

	if (file.getSearchPathType() == "windowsUsersFolder")
	{
		if (!documentsFolder.empty())
			resolved.initialDirectory = documentsFolder / portableSearchPath(file.getSearchPath());
	}
	else if (file.getSearchPathType() == "converterFolder")
	{
		resolved.initialDirectory = frontendFolder / portableSearchPath(file.getSearchPath());
	}
	else if (file.getSearchPathType() == "direct")
	{
		resolved.initialDirectory = portableSearchPath(file.getSearchPath());
	}

	// A browser that opens in the right folder is useful even when there's no file to preselect (save games, typically).
	if (!commonItems::DoesFolderExist(resolved.initialDirectory))
	{
		resolved.initialDirectory.clear();
		return resolved;
	}
	if (!file.getFilename().empty() && commonItems::DoesFileExist(resolved.initialDirectory / file.getFilename()))
		resolved.file = resolved.initialDirectory / file.getFilename();

	return resolved;
}
