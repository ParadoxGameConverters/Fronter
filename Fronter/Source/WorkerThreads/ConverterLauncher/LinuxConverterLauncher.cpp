#include "ConverterLauncher.h"
#include "LaunchCommand.h"
#include "Log.h"
#include <cstdlib>
#include <sys/wait.h>

bool ConverterLauncher::launch() const
{
	const auto command = buildLaunchCommand(configuration->getConverterFolder(), configuration->getBackendExePath(), LaunchStyle::Linux);
	if (!command)
		return false;

	const auto result = std::system(command->commandLine.string().c_str());
	if (result == -1)
	{
		Log(LogLevel::Error) << "Could not execute converter!";
		return false;
	}
	// system() returns the shell's wait status; the converter succeeded only if it exited normally with 0.
	return WIFEXITED(result) && WEXITSTATUS(result) == 0;
}
