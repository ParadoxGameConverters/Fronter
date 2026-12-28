#pragma once
#include <wx/wxprec.h>
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include "../Configuration/Configuration.h"
#include "../Utils/Localization/Localization.h"
#include "LogWindow.h"
#include "Tabs/ConvertTab.h"
#include "Tabs/ModsTab.h"
#include "Tabs/OptionsTab.h"
#include <wx/notebook.h>

class MainFrame final: public wxFrame
{
  public:
	MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size);

	void loadConfiguration(std::shared_ptr<Configuration> theConfiguration) { configuration = std::move(theConfiguration); }
	void loadLocalization(std::shared_ptr<Localization> theLocalization) { localization = std::move(theLocalization); }
	void initFrame();
	void initSecondTail(const std::filesystem::path& tailSource) const;
	void terminateSecondTail() const;

	void OnLanguageChange(wxCommandEvent& event);
	void OnCheckForUpdates(wxCommandEvent& event);
	void checkForUpdates(bool quiet);

	static constexpr int languageMenuBaseID = wxID_HIGHEST + 100;

  private:
	void OnExit(wxCommandEvent& event);
	void OnClose(wxCloseEvent& event);
	void openReleasePages() const;
	void openGitHubReleasePage() const;
	void showUpdateButton();
	void OnReadUpdateDescription(wxCommandEvent& event);
	void OnAbout(wxCommandEvent& event);
	void OnSupportUs(wxCommandEvent& event);
	void OnProgressMessage(wxCommandEvent& event);
	void OnLogLevelChange(wxCommandEvent& event);
	void OnBlankLog(wxCommandEvent& event);
	void OnUpdateMods(wxCommandEvent& event);

	LogWindow* logWindow = nullptr;
	wxButton* updateButton = nullptr;
	wxNotebook* notebook = nullptr;
	ModsTab* modsTab = nullptr;
	OptionsTab* optionsTab = nullptr;
	ConvertTab* convertTab = nullptr;

	void onResize(wxSizeEvent& evt);
	std::shared_ptr<Configuration> configuration;
	std::shared_ptr<Localization> localization;
};
