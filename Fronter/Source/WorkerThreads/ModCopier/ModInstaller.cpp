#include "ModInstaller.h"
#include "../../Configuration/Configuration.h"
#include "../../Utils/PathString.h"
#include "CommonFunctions.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"

std::optional<std::string> determineTargetName(const Configuration& configuration)
{
	std::string targetName;
	for (const auto& option: configuration.getOptions())
		if (option->getName() == "output_name" && !option->getValue().empty())
			targetName = option->getValue();

	if (targetName.empty())
	{
		const auto& requiredFiles = configuration.getRequiredFiles();
		const auto& fileItr = requiredFiles.find("SaveGame");
		if (fileItr == requiredFiles.end())
		{
			Log(LogLevel::Error) << "Copy failed - SaveGame is not defined in fronter configuration!";
			return std::nullopt;
		}
		auto saveGamePath = fileItr->second->getValue();
		if (saveGamePath.empty())
		{
			Log(LogLevel::Error) << "Copy Failed - save game path is empty, did we even convert anything?";
			return std::nullopt;
		}
		if (!commonItems::DoesFileExist(saveGamePath))
		{
			Log(LogLevel::Error) << "Copy Failed - save game does not exist, did we even convert anything?";
			return std::nullopt;
		}
		try
		{
			saveGamePath = saveGamePath.filename();
			saveGamePath = normalizeStringPath(saveGamePath.string());
			targetName = saveGamePath.stem().string();
		}
		catch (std::exception&)
		{
			Log(LogLevel::Error) << "Copy Failed - save game name " << pathToUTF8(saveGamePath) << " can't be read by the converter.";
			return std::nullopt;
		}
	}
	targetName = replaceCharacter(targetName, '-');
	targetName = replaceCharacter(targetName, ' ');
	targetName = commonItems::normalizeUTF8Path(targetName);

	if (targetName.empty())
	{
		Log(LogLevel::Error) << "Copy Failed - could not determine the name of converted mod.";
		return std::nullopt;
	}
	return targetName;
}

std::optional<InstalledMod> installMod(const std::filesystem::path& converterFolder,
	 const std::filesystem::path& destinationFolder,
	 const std::string& targetName)
{
	const auto outputFolder = converterFolder / "output";
	if (!commonItems::DoesFolderExist(converterFolder))
	{
		Log(LogLevel::Error) << "Copy failed - where is the converter?";
		return std::nullopt;
	}
	if (!commonItems::DoesFolderExist(outputFolder))
	{
		Log(LogLevel::Error) << "Copy failed - where is the converter's output folder?";
		return std::nullopt;
	}
	if (!commonItems::DoesFolderExist(destinationFolder))
	{
		Log(LogLevel::Error) << "Copy failed - Target Folder does not exist!";
		return std::nullopt;
	}

	const std::filesystem::path targetPath(targetName);
	auto targetModPath = targetPath;
	targetModPath += ".mod";

	if (!commonItems::DoesFolderExist(outputFolder / targetPath))
	{
		Log(LogLevel::Error) << "Copy Failed - Could not find mod folder: " << pathToUTF8(outputFolder / targetPath);
		return std::nullopt;
	}

	// For vic3 and onwards there is no .mod file, the mod is described by its .metadata folder.
	InstalledMod mod;
	mod.targetName = targetName;
	mod.modFolder = destinationFolder / targetPath;
	mod.metadataApproach = commonItems::DoesFolderExist(outputFolder / targetPath / ".metadata");
	if (!mod.metadataApproach && !commonItems::DoesFileExist(outputFolder / targetModPath))
	{
		Log(LogLevel::Error) << "Copy Failed - Could not find mod: " << pathToUTF8(outputFolder / targetModPath);
		return std::nullopt;
	}

	// Anything below can fail on locked files (game or launcher still running), so nothing may throw out of here.
	try
	{
		if (!mod.metadataApproach && commonItems::DoesFileExist(destinationFolder / targetModPath))
		{
			Log(LogLevel::Info) << "Previous mod file found, deleting.";
			std::filesystem::remove(destinationFolder / targetModPath);
		}
		if (commonItems::DoesFolderExist(mod.modFolder))
		{
			Log(LogLevel::Info) << "Previous mod directory found, deleting.";
			std::filesystem::remove_all(mod.modFolder);
		}

		Log(LogLevel::Info) << "Copying mod to target location...";
		if (!mod.metadataApproach)
			std::filesystem::copy_file(outputFolder / targetModPath, destinationFolder / targetModPath, std::filesystem::copy_options::overwrite_existing);
		std::filesystem::copy(outputFolder / targetPath, mod.modFolder, std::filesystem::copy_options::recursive);
	}
	catch (std::exception& theError)
	{
		Log(LogLevel::Error) << "Copy Failed - " << theError.what();
		Log(LogLevel::Error) << "Is the game or its launcher still running? Close it and convert again.";
		return std::nullopt;
	}

	Log(LogLevel::Notice) << "Mod successfully copied to: " << pathToUTF8(mod.modFolder);
	return mod;
}

std::optional<InstalledMod> copyConvertedMod(const Configuration& configuration)
{
	const auto& requiredFolders = configuration.getRequiredFolders();
	const auto& folderItr = requiredFolders.find("targetGameModPath");
	if (folderItr == requiredFolders.end())
	{
		Log(LogLevel::Error) << "Copy failed - Target Folder isn't loaded!";
		return std::nullopt;
	}

	const auto targetName = determineTargetName(configuration);
	if (!targetName)
		return std::nullopt;

	return installMod(configuration.getConverterFolder(), folderItr->second->getValue(), *targetName);
}
