#include "CommonFunctions.h"
#include "ConverterLauncher.h"
#include "LaunchCommand.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <Windows.h>
#include <vector>

namespace
{
void warnConverterNotTied(const std::string& failedCall)
{
	const auto errorCode = GetLastError(); // before logging can overwrite it
	Log(LogLevel::Warning) << "Could not tie the converter to Fronter (" << failedCall << " failed: " << std::to_string(errorCode)
								  << "). If you close Fronter mid-conversion, the converter will keep running in the background.";
}

// A job that kills everything in it once its last handle closes, which at the latest happens when Fronter exits.
HANDLE createKillOnCloseJob()
{
	const auto job = CreateJobObject(nullptr, nullptr);
	if (!job)
	{
		warnConverterNotTied("CreateJobObject");
		return nullptr;
	}
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits)))
	{
		warnConverterNotTied("SetInformationJobObject");
		CloseHandle(job);
		return nullptr;
	}
	return job;
}
} // namespace

bool ConverterLauncher::launch() const
{
	const auto command = buildLaunchCommand(configuration->getConverterFolder(), configuration->getBackendExePath(), LaunchStyle::Windows);
	if (!command)
		return false;

	STARTUPINFO si{};
	si.cb = sizeof(si);
	PROCESS_INFORMATION pi{};

	// CreateProcess may write into the command line, so it needs its own writable, null-terminated buffer of any length.
	const auto& nativeCommand = command->commandLine.native();
	std::vector<wchar_t> commandLine(nativeCommand.begin(), nativeCommand.end());
	commandLine.push_back(L'\0');

	// The converter has no window. Should Fronter be closed mid-conversion, nobody could see or stop it,
	// and the next conversion would race it for the same output. The job takes it down together with us.
	const auto job = createKillOnCloseJob();

	if (!CreateProcess(nullptr,						// No module name (use command line)
			  commandLine.data(),						// Command line
			  nullptr,										// Process handle not inheritable
			  nullptr,										// Thread handle not inheritable
			  FALSE,											// Set handle inheritance to FALSE
			  CREATE_NO_WINDOW | CREATE_SUSPENDED, // No console window; don't start before it's in the job
			  nullptr,										// Use parent's environment block
			  command->workingDirectory.c_str(),	// Run inside converter's folder
			  &si,											// Pointer to STARTUPINFO structure
			  &pi))
	{
		Log(LogLevel::Error) << "Could not execute converter: " << std::to_string(GetLastError()) << " " << commonItems::GetLastErrorString();
		if (job)
			CloseHandle(job);
		return false;
	}

	if (job && !AssignProcessToJobObject(job, pi.hProcess))
		warnConverterNotTied("AssignProcessToJobObject");
	ResumeThread(pi.hThread);

	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD exitCode = 0;
	const auto gotExitCode = GetExitCodeProcess(pi.hProcess, &exitCode);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);
	if (job)
		CloseHandle(job); // Converter is done by now, closing kills nothing.

	if (!gotExitCode)
	{
		Log(LogLevel::Warning) << "Could not read converter's exit code, assuming failure.";
		return false;
	}
	return exitCode == 0;
}
