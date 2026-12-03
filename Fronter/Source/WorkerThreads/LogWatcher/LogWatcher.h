#pragma once
#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <atomic>
#include <filesystem>
#include <wx/thread.h>

// Tails a log file in its own thread.
// - Emitter mode sends every line to the parent window as a LogMessageEvent (this is how the log grid gets filled).
// - Transcriber mode copies every line into our own log.txt, with its original log level (this is how converter's log reaches us).
// The thread is joinable: whoever starts it must call terminateTail() and Wait() before deleting it.
class LogWatcher final: public wxThread
{
  public:
	explicit LogWatcher(wxEvtHandler* pParent): wxThread(wxTHREAD_JOINABLE), m_pParent(pParent) {}
	void terminateTail() { terminate = true; }
	void setTailSource(const std::filesystem::path& theSource) { tailSource = theSource; }
	void setTranscriberMode(const bool mode) { transcriberMode = mode; }
	void setEmitterMode(const bool mode) { emitterMode = mode; }

  private:
	void* Entry() override;
	std::atomic<bool> terminate = false;
	std::filesystem::path tailSource;
	bool transcriberMode = false;
	bool emitterMode = false;

  protected:
	wxEvtHandler* m_pParent;
};
