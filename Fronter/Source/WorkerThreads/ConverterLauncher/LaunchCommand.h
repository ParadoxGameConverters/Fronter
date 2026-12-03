#ifndef LAUNCH_COMMAND_H
#define LAUNCH_COMMAND_H
#include <filesystem>
#include <optional>
#include <string>

enum class LaunchStyle
{
	Windows, // CreateProcess command line
	Linux		// shell command for /bin/sh -c
};

#ifdef _WIN32
constexpr auto nativeLaunchStyle = LaunchStyle::Windows;
#else
constexpr auto nativeLaunchStyle = LaunchStyle::Linux;
#endif

struct LaunchCommand
{
	std::filesystem::path executable;		 // The backend file we're about to run (exe, jar or linux binary).
	std::filesystem::path workingDirectory; // The backend runs inside its own folder, that's where it looks for configuration.txt.
	std::filesystem::path commandLine;		 // Kept as a path so it holds the native (wide on windows) string.
};

// Assembles the command that runs the converter backend, located at converterFolder/backendExePath.
// Every path is quoted so spaces and other oddities in user folders don't break the launch.
// Returns nullopt (with the reason logged) if there is nothing sensible to launch.
std::optional<LaunchCommand> buildLaunchCommand(const std::filesystem::path& converterFolder,
	 const std::filesystem::path& backendExePath,
	 LaunchStyle style = nativeLaunchStyle);

#endif // LAUNCH_COMMAND_H
