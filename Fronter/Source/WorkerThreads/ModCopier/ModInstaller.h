#ifndef MOD_INSTALLER_H
#define MOD_INSTALLER_H
#include <filesystem>
#include <optional>
#include <string>

class Configuration;

struct InstalledMod
{
	std::string targetName;				// Name of the mod as the converter wrote it, sans extension.
	std::filesystem::path modFolder; // Where the mod now lives inside target game's mod folder.
	bool metadataApproach = false;	// Vic3 onwards: mod is described by .metadata folder instead of a .mod file.
};

// Name under which the converter wrote its output: output_name option if set, otherwise the save game's name,
// normalized exactly like the converters do it.
std::optional<std::string> determineTargetName(const Configuration& configuration);

// Copies converterFolder/output/<targetName> (and <targetName>.mod for pre-vic3 games) into destinationFolder,
// replacing whatever previous conversion left there. Returns nullopt (with the reason logged) on failure.
std::optional<InstalledMod> installMod(const std::filesystem::path& converterFolder,
	 const std::filesystem::path& destinationFolder,
	 const std::string& targetName);

// The whole copy step as the frontend runs it: finds the target mod folder and the mod name in configuration and installs the mod.
std::optional<InstalledMod> copyConvertedMod(const Configuration& configuration);

#endif // MOD_INSTALLER_H
