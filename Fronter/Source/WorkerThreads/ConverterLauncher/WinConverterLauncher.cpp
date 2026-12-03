#include "CommonFunctions.h"
#include "ConverterLauncher.h"
#include "LaunchCommand.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <Windows.h>
#include <vector>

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

	if (!CreateProcess(nullptr,					 // No module name (use command line)
			  commandLine.data(),					 // Command line
			  nullptr,									 // Process handle not inheritable
			  nullptr,									 // Thread handle not inheritable
			  FALSE,										 // Set handle inheritance to FALSE
			  CREATE_NO_WINDOW,						 // Don't pop a console window
			  nullptr,									 // Use parent's environment block
			  command->workingDirectory.c_str(), // Run inside converter's folder
			  &si,										 // Pointer to STARTUPINFO structure
			  &pi))
	{
		Log(LogLevel::Error) << "Could not execute converter: " << std::to_string(GetLastError()) << " " << commonItems::GetLastErrorString();
		return false;
	}

	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD exitCode = 0;
	const auto gotExitCode = GetExitCodeProcess(pi.hProcess, &exitCode);
	CloseHandle(pi.hProcess);
	CloseHandle(pi.hThread);

	if (!gotExitCode)
	{
		Log(LogLevel::Warning) << "Could not read converter's exit code, assuming failure.";
		return false;
	}
	return exitCode == 0;
}
