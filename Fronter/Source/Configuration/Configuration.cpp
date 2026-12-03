#include "Configuration.h"
#include "../Utils/PathString.h"
#include "CommonRegexes.h"
#include "FronterMod.h"
#include "FronterParseHelpers.h"
#include "OSCompatibilityLayer.h"
#include "ParserHelpers.h"
#include <filesystem>
#include <fstream>
#include <ranges>



using std::filesystem::exists;
using std::filesystem::path;



namespace
{
// Converters read configuration.txt with plain narrow strings, so paths go out in system's narrow encoding.
// That conversion throws for characters the system codepage can't hold; we report it instead of crashing.
std::optional<std::string> narrowPath(const path& thePath)
{
	try
	{
		return thePath.string();
	}
	catch (std::exception&)
	{
		return std::nullopt;
	}
}

// A quote inside a value would end the value early and garble the rest of configuration.txt.
std::string stripQuotes(std::string value)
{
	std::erase(value, '\"');
	return value;
}
} // namespace



Configuration::Configuration(const path& configurationFolder)
{
	registerKeys();
	if (exists(configurationFolder / "fronter-configuration.txt"))
	{
		parseFile(configurationFolder / "fronter-configuration.txt");
		Log(LogLevel::Info) << "Frontend configuration loaded.";
	}
	else
	{
		Log(LogLevel::Warning) << pathToUTF8(configurationFolder / "fronter-configuration.txt") << " not found!";
	}
	if (exists(configurationFolder / "fronter-options.txt"))
	{
		parseFile(configurationFolder / "fronter-options.txt");
		Log(LogLevel::Info) << "Frontend options loaded.";
	}
	else
	{
		Log(LogLevel::Warning) << pathToUTF8(configurationFolder / "fronter-options.txt") << " not found!";
	}
	clearRegisteredKeywords();

	if (!converterFolder.empty() && exists(converterFolder / "configuration.txt"))
	{
		Log(LogLevel::Info) << "Previous configuration located, preloading selections.";
		std::ifstream previousConfiguration(converterFolder / "configuration.txt");
		preloadSelections(previousConfiguration);
	}
}

Configuration::Configuration(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void Configuration::preloadSelections(std::istream& theStream)
{
	registerPreloadKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void Configuration::registerPreloadKeys()
{
	registerRegex(commonItems::catchallRegex, [this](const std::string& incomingKey, std::istream& theStream) {
		const commonItems::stringOfItem valueStr(theStream);
		std::stringstream ss;
		ss.str(valueStr.getString());
		const commonItems::singleString theString(ss);

		if (incomingKey == "configuration")
		{
			Log(LogLevel::Warning) << "You have an old configuration file. Preload will not be possible.";
			return;
		}
		if (const auto& folderItr = requiredFolders.find(incomingKey); folderItr != requiredFolders.end())
			folderItr->second->setValue(theString.getString());
		if (const auto& fileItr = requiredFiles.find(incomingKey); fileItr != requiredFiles.end())
			fileItr->second->setValue(theString.getString());
		for (const auto& option: options)
		{
			if (option->getName() != incomingKey)
				continue;
			if (!option->getCheckBoxSelector().first)
			{
				option->setValue(theString.getString());
			}
			else
			{
				std::stringstream listStream;
				listStream.str(valueStr.getString());
				const commonItems::stringList theList(listStream);
				const auto selections = theList.getStrings();
				option->setValue(std::set(selections.begin(), selections.end()));
				option->setCheckBoxSelectorPreloaded();
			}
		}
		if (incomingKey == "selectedMods")
		{
			std::stringstream listStream;
			listStream.str(valueStr.getString());
			const commonItems::stringList theList(listStream);
			const auto selections = theList.getStrings();
			preloadedModFileNames.insert(selections.begin(), selections.end());
		}
	});
}

void Configuration::registerKeys()
{
	registerKeyword("name", [this](std::istream& theStream) {
		const commonItems::singleString nameStr(theStream);
		name = nameStr.getString();
	});
	registerKeyword("converterFolder", [this](std::istream& theStream) {
		converterFolder = commonItems::getString(theStream);
	});
	registerKeyword("backendExePath", [this](std::istream& theStream) {
		backendExePath = commonItems::getString(theStream);
	});
	registerKeyword("requiredFolder", [this](std::istream& theStream) {
		auto newFolder = std::make_shared<RequiredFolder>(theStream);
		if (newFolder->getName().empty())
			Log(LogLevel::Error) << "Required Folder has no mandatory field: name!";
		else if (requiredFolders.contains(newFolder->getName()))
			Log(LogLevel::Warning) << "Required Folder " << newFolder->getName() << " is defined twice, ignoring the second definition.";
		else
			requiredFolders.emplace(newFolder->getName(), newFolder);
	});
	registerKeyword("requiredFile", [this](std::istream& theStream) {
		auto newFile = std::make_shared<RequiredFile>(theStream);
		if (newFile->getName().empty())
			Log(LogLevel::Error) << "Required File has no mandatory field: name!";
		else if (requiredFiles.contains(newFile->getName()))
			Log(LogLevel::Warning) << "Required File " << newFile->getName() << " is defined twice, ignoring the second definition.";
		else
			requiredFiles.emplace(newFile->getName(), newFile);
	});
	registerKeyword("option", [this](std::istream& theStream) {
		optionCounter++;
		addOption(std::make_shared<Option>(theStream, optionCounter));
	});
	registerKeyword("displayName", [this](std::istream& theStream) {
		const commonItems::singleString nameStr(theStream);
		displayName = nameStr.getString();
	});
	registerKeyword("sourceGame", [this](std::istream& theStream) {
		const commonItems::singleString gameStr(theStream);
		sourceGame = gameStr.getString();
	});
	registerKeyword("targetGame", [this](std::istream& theStream) {
		const commonItems::singleString gameStr(theStream);
		targetGame = gameStr.getString();
	});
	registerKeyword("autoGenerateModsFrom", [this](std::istream& theStream) {
		const commonItems::singleString modsStr(theStream);
		autoGenerateModsFrom = modsStr.getString();
	});
	registerKeyword("enableUpdateChecker", [this](std::istream& theStream) {
		enableUpdateChecker = isTrue(commonItems::getString(theStream));
	});
	registerKeyword("overwritePlayset", [this](std::istream& theStream) {
		overwritePlayset = isTrue(commonItems::getString(theStream));
	});
	registerKeyword("checkForUpdatesOnStartup", [this](std::istream& theStream) {
		checkForUpdatesOnStartup = isTrue(commonItems::getString(theStream));
	});
	registerKeyword("converterReleaseForumThread", [this](std::istream& theStream) {
		converterReleaseForumThread = commonItems::getString(theStream);
	});
	registerKeyword("latestGitHubConverterReleaseUrl", [this](std::istream& theStream) {
		latestGitHubConverterReleaseUrl = commonItems::getString(theStream);
	});
	registerKeyword("pagesCommitIdUrl", [this](std::istream& theStream) {
		pagesCommitIdUrl = commonItems::getString(theStream);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

void Configuration::addOption(const std::shared_ptr<Option>& newOption)
{
	if (newOption->getName().empty())
	{
		Log(LogLevel::Warning) << "Option " << newOption->getDisplayName() << " has no name, the converter could never read it. Skipping.";
		return;
	}
	if (!newOption->hasSelector())
	{
		Log(LogLevel::Warning) << "Option " << newOption->getName() << " has no radio, text or checkbox selector. Skipping.";
		return;
	}
	if (std::ranges::any_of(options, [&newOption](const auto& option) {
			 return option->getName() == newOption->getName();
		 }))
	{
		Log(LogLevel::Warning) << "Option " << newOption->getName() << " is defined twice, ignoring the second definition.";
		return;
	}
	options.emplace_back(newOption);
}

bool Configuration::exportConfiguration() const
{
	if (converterFolder.empty())
	{
		Log(LogLevel::Error) << "Converter folder is not set!";
		return false;
	}
	if (!exists(converterFolder))
	{
		Log(LogLevel::Error) << "Could not find converter folder!";
		return false;
	}
	std::ofstream confFile(converterFolder / "configuration.txt");
	if (!confFile.is_open())
	{
		Log(LogLevel::Error) << "Could not open configuration.txt!";
		return false;
	}

	const auto success = exportConfiguration(confFile);
	confFile.close();
	return success && !confFile.fail();
}

bool Configuration::exportConfiguration(std::ostream& output) const
{
	for (const auto& [requiredFolderName, folderPtr]: requiredFolders)
	{
		if (!folderPtr->isOutputtable())
			continue;

		const auto folderValue = narrowPath(folderPtr->getValue());
		if (!folderValue)
		{
			Log(LogLevel::Error) << requiredFolderName << " contains characters the converter can't read. Please move it to a folder with a plain name.";
			return false;
		}
		output << requiredFolderName << " = \"" << *folderValue << "\"\n";
	}

	for (const auto& [requiredFileName, filePtr]: requiredFiles)
	{
		if (!filePtr->isOutputtable())
			continue;

		auto fileValue = narrowPath(filePtr->getValue());
		if (!fileValue)
		{
			// We ran into a case where C++ can't stringify the path, but can still use it. So copy the file to a safe name next to the original.
			try
			{
				const auto tempFile = filePtr->getValue().parent_path() / ("temp" + filePtr->getValue().extension().string());
				std::filesystem::copy_file(filePtr->getValue(), tempFile, std::filesystem::copy_options::overwrite_existing);
				filePtr->setValue(tempFile);
				fileValue = narrowPath(tempFile);
				Log(LogLevel::Warning) << requiredFileName << " has an unreadable name, using a copy at " << fileValue.value_or("") << " instead.";
			}
			catch (std::exception& e)
			{
				Log(LogLevel::Error) << "Could not copy " << requiredFileName << " to a readable name: " << e.what();
			}
			if (!fileValue)
			{
				Log(LogLevel::Error) << requiredFileName << " contains characters the converter can't read. Please rename it.";
				return false;
			}
		}

		output << requiredFileName << " = \"" << *fileValue << "\"\n";
	}

	if (!autoGenerateModsFrom.empty())
	{
		output << "selectedMods = {\n";
		for (const auto& mod: autolocatedMods)
			if (preloadedModFileNames.contains(mod.getFileName()))
			{
				output << "\t\"" << narrowPath(mod.getFileName()).value_or("") << "\"\n";
			}
		output << "}\n";
	}

	for (const auto& option: options)
	{
		if (option->getCheckBoxSelector().first)
		{
			output << option->getName() << " = { ";
			for (const auto& value: option->getValues())
			{
				output << "\"" << stripQuotes(value) << "\" ";
			}
			output << "}\n";
		}
		else
		{
			output << option->getName() << " = \"" << stripQuotes(option->getValue()) << "\"\n";
		}
	}
	return true;
}

path Configuration::getSecondTailSource() const
{
	return converterFolder / "log.txt";
}

void Configuration::clearSecondLog() const
{
	std::ofstream clearSecondLog(converterFolder / "log.txt");
	clearSecondLog.close();
}

void Configuration::autoLocateMods()
{
	autolocatedMods.clear();
	// Do we have a mod path?
	const auto& folderItr = requiredFolders.find(autoGenerateModsFrom);
	if (folderItr == requiredFolders.end())
		return;
	auto modPath = folderItr->second->getValue();
	if (modPath.empty())
		return;

	// Does it exist?
	if (!commonItems::DoesFolderExist(modPath))
	{
		Log(LogLevel::Warning) << "Mod path: " << pathToUTF8(modPath) << " does not exist or can not be accessed!";
		return;
	}

	// Are we looking at documents directory?
	if (commonItems::DoesFolderExist(modPath / "mod"))
		modPath /= "mod";

	// Are there mods inside?
	std::vector<path> validModFiles;
	for (const auto& file: commonItems::GetAllFilesInFolder(modPath))
	{
		if (file.extension() != ".mod")
			continue;
		validModFiles.emplace_back(file);
	}

	if (validModFiles.empty())
	{
		Log(LogLevel::Warning) << "No mod files could be found in " << pathToUTF8(modPath);
		return;
	}

	for (const auto& modFile: validModFiles)
	{
		FronterMod theMod(modPath / modFile);
		if (theMod.getName().empty())
		{
			Log(LogLevel::Warning) << "Mod at " << pathToUTF8(modPath / modFile) << " has no defined name, skipping.";
			continue;
		}
		autolocatedMods.emplace_back(theMod);
	}

	// filter broken filenames from preloaded list.
	std::set<path> modNames;
	for (const auto& mod: autolocatedMods)
		modNames.insert(mod.getFileName());

	std::erase_if(preloadedModFileNames, [&modNames](const path& modName) {
		return !modNames.contains(modName);
	});
}

void Configuration::setEnabledMods(const std::set<int>& selection)
{
	preloadedModFileNames.clear();
	for (auto counter = 0; counter < static_cast<int>(autolocatedMods.size()); counter++)
	{
		if (selection.contains(counter))
		{
			preloadedModFileNames.insert(autolocatedMods[counter].getFileName());
		}
	}
}
