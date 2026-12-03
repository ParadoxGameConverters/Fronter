#include "ConverterLauncher.h"
#include "LaunchCommand.h"
#include "Log.h"
#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

bool ConverterLauncher::launch() const
{
	const auto command = buildLaunchCommand(configuration->getConverterFolder(), configuration->getBackendExePath(), LaunchStyle::Linux);
	if (!command)
		return false;

	// Prepared before forking: between fork and exec the child may only make async-signal-safe calls.
	const auto shellCommand = command->commandLine.string();
	const auto parentPid = getpid();

	const auto childPid = fork();
	if (childPid == -1)
	{
		Log(LogLevel::Error) << "Could not execute converter: " << std::strerror(errno);
		return false;
	}
	if (childPid == 0)
	{
		// Should Fronter be closed mid-conversion, the converter goes down with it instead of running on unseen.
		// The command execs the converter in place of the shell, so the signal reaches the converter itself.
		prctl(PR_SET_PDEATHSIG, SIGTERM);
		if (getppid() != parentPid) // Fronter already gone before the line above took hold.
			_exit(127);
		execl("/bin/sh", "sh", "-c", shellCommand.c_str(), static_cast<char*>(nullptr));
		_exit(127); // exec failed, shell's own "command not found" code.
	}

	int status = 0;
	while (waitpid(childPid, &status, 0) == -1)
	{
		if (errno != EINTR)
		{
			Log(LogLevel::Warning) << "Lost track of the converter (" << std::strerror(errno) << "), assuming failure.";
			return false;
		}
	}
	// The converter succeeded only if it exited normally with 0.
	return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
