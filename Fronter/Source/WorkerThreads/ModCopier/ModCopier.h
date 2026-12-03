#pragma once
#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include "../../Configuration/Configuration.h"
#include <wx/thread.h>

wxDECLARE_EVENT(wxEVT_COPIERDONE, wxCommandEvent);

// Copies converted mod into target game's mod folder and registers it with the launcher.
// Posts wxEVT_COPIERDONE with int 1 (success) or 0 (failure) to the parent.
class ModCopier final: public wxThread
{
  public:
	explicit ModCopier(wxEvtHandler* pParent): wxThread(wxTHREAD_DETACHED), m_pParent(pParent) {}
	void loadConfiguration(const std::shared_ptr<Configuration>& theConfiguration) { configuration = theConfiguration; }

  private:
	void* Entry() override;

	std::shared_ptr<Configuration> configuration;

  protected:
	wxEvtHandler* m_pParent;
};
