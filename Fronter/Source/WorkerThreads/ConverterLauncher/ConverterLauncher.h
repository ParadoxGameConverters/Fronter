#pragma once
#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include "../../Configuration/Configuration.h"
#include <wx/thread.h>

wxDECLARE_EVENT(wxEVT_CONVERTERDONE, wxCommandEvent);

// Runs the converter backend and waits for it. Posts wxEVT_CONVERTERDONE with int 1 (success) or 0 (failure) to the parent.
class ConverterLauncher final: public wxThread
{
  public:
	explicit ConverterLauncher(wxEvtHandler* pParent): wxThread(wxTHREAD_DETACHED), m_pParent(pParent) {}
	void loadConfiguration(const std::shared_ptr<Configuration>& theConfiguration) { configuration = theConfiguration; }

  private:
	void* Entry() override;
	[[nodiscard]] bool launch() const; // platform specific
	void reportDone(bool success) const;

	std::shared_ptr<Configuration> configuration;

  protected:
	wxEvtHandler* m_pParent;
};
