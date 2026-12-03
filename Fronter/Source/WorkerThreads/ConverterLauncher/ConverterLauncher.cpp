#include "ConverterLauncher.h"
#include "Log.h"

wxDEFINE_EVENT(wxEVT_CONVERTERDONE, wxCommandEvent);

void* ConverterLauncher::Entry()
{
	const auto stopWatchStart = std::chrono::steady_clock::now();
	const auto success = launch();
	const auto stopWatchEnd = std::chrono::steady_clock::now();
	Log(LogLevel::Info) << "Converter exited at: " << std::chrono::duration_cast<std::chrono::seconds>(stopWatchEnd - stopWatchStart).count() << " seconds.";
	if (!success)
	{
		Log(LogLevel::Error) << "Converter Error! See log.txt for details.";
		Log(LogLevel::Error) << "If you require assistance please upload log.txt to forums for a detailed post-mortem.";
	}

	reportDone(success);
	return nullptr;
}

void ConverterLauncher::reportDone(const bool success) const
{
	// Give the second tail a moment to transcribe the last lines of converter's log before we're declared done.
	// We wait here, in the worker thread, so the interface doesn't freeze.
	wxMilliSleep(400);

	wxCommandEvent evt(wxEVT_CONVERTERDONE);
	evt.SetInt(success ? 1 : 0);
	m_pParent->AddPendingEvent(evt);
}
