#include "LaunchCommand.h"
#include "../../Utils/PathString.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"

namespace
{
std::filesystem::path quoteForWindows(const std::filesystem::path& thePath)
{
	// Windows paths can't contain double quotes, so plain quoting is enough.
	std::filesystem::path quoted("\"");
	quoted += thePath;
	quoted += "\"";
	return quoted;
}

std::filesystem::path quoteForShell(const std::filesystem::path& thePath)
{
	// Single quotes switch off all shell expansion; a single quote inside is closed, escaped and reopened.
	std::string quoted = "'";
	for (const auto character: thePath.string())
	{
		if (character == '\'')
			quoted += "'\\''";
		else
			quoted += character;
	}
	quoted += "'";
	return quoted;
}
} // namespace

std::optional<LaunchCommand> buildLaunchCommand(const std::filesystem::path& converterFolder,
	 const std::filesystem::path& backendExePath,
	 const LaunchStyle style)
{
	if (backendExePath.empty())
	{
		Log(LogLevel::Error) << "Converter location has not been set!";
		return std::nullopt;
	}

	LaunchCommand command;
	command.executable = converterFolder / backendExePath;
	if (style == LaunchStyle::Windows && !backendExePath.has_extension())
		command.executable += ".exe";

	if (!commonItems::DoesFileExist(command.executable))
	{
		Log(LogLevel::Error) << "Could not find converter executable at " << pathToUTF8(command.executable) << "!";
		return std::nullopt;
	}

	std::error_code errorCode;
	const auto absoluteExecutable = std::filesystem::absolute(command.executable, errorCode);
	if (!errorCode)
		command.executable = absoluteExecutable;
	command.workingDirectory = command.executable.parent_path();

	const auto isJar = command.executable.extension() == ".jar";
	const auto fileName = command.executable.filename();

	if (style == LaunchStyle::Windows)
	{
		if (isJar)
		{
			command.commandLine = "java.exe -jar ";
			command.commandLine += quoteForWindows(fileName);
		}
		else
		{
			command.commandLine = quoteForWindows(command.executable);
		}
	}
	else
	{
		command.commandLine = "cd ";
		command.commandLine += quoteForShell(command.workingDirectory);
		command.commandLine += " && exec "; // exec: the converter takes the shell's place and gets its signals.
		if (isJar)
		{
			command.commandLine += "java -jar ";
			command.commandLine += quoteForShell(fileName);
		}
		else
		{
			command.commandLine += "./";
			command.commandLine += quoteForShell(fileName);
		}
	}

	return command;
}
