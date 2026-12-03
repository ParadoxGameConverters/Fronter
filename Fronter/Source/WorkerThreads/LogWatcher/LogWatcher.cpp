#include "LogWatcher.h"
#include "Log.h"
#include "LogMessageEvent.h"
#include "LogTail.h"

wxDEFINE_EVENT(wxEVT_TAILTHREAD, LogMessageEvent);

void* LogWatcher::Entry()
{
	LogTail tail(tailSource);

	while (true)
	{
		// Once we're told to stop, we do one last read and pick up everything that's left, including an unterminated line.
		const bool finalRun = terminate;
		if (finalRun)
			wxMilliSleep(50);

		for (const auto& line: tail.readNewLines(finalRun))
		{
			const auto logMessage = sliceMessage(line);
			if (transcriberMode)
			{
				Log(logMessage.logLevel) << logMessage.message;
			}
			if (emitterMode && m_pParent)
			{
				LogMessageEvent evt(wxEVT_TAILTHREAD);
				evt.SetMessage(logMessage);
				m_pParent->QueueEvent(evt.Clone());
			}
		}

		if (finalRun)
			break;
		wxMilliSleep(50);
	}

	return nullptr;
}
