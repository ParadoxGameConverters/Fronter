#include "MainFrame.h"
#include "../UpdateChecker/UpdateChecker.h"
#include "../Utils/Theme.h"
#include "LogWindow.h"
#include "Tabs/ConvertTab.h"
#include "Tabs/OptionsTab.h"
#include "Tabs/PathsTab.h"
#include "wx/splitter.h"
#include <wx/artprov.h>
#define tr localization->translate


MainFrame::MainFrame(const wxString& title, const wxPoint& pos, const wxSize& size): wxFrame(nullptr, wxID_ANY, title, pos, size)
{
	Bind(wxEVT_MENU, &MainFrame::OnCheckForUpdates, this, wxID_REFRESH);
	Bind(wxEVT_MENU, &MainFrame::OnReadUpdateDescription, this, wxID_INFO);
	Bind(wxEVT_MENU, &MainFrame::OnExit, this, wxID_EXIT);
	Bind(wxEVT_CLOSE_WINDOW, &MainFrame::OnClose, this);
	Bind(wxEVT_MENU, &MainFrame::OnAbout, this, wxID_ABOUT);
	Bind(wxEVT_MENU, &MainFrame::OnSupportUs, this, wxID_NETWORK);
	Bind(wxEVT_PROGRESSMESSAGE, &MainFrame::OnProgressMessage, this);
	Bind(wxEVT_LOGLEVELCHANGED, &MainFrame::OnLogLevelChange, this);
	Bind(wxEVT_BLANKLOG, &MainFrame::OnBlankLog, this);
	Bind(wxEVT_UPDATEMODS, &MainFrame::OnUpdateMods, this);
}

void MainFrame::initFrame()
{
	auto* vbox = new wxBoxSizer(wxVERTICAL);
	notebook = new wxNotebook(this, wxID_ANY, wxDefaultPosition, wxSize(-1, 400));
	notebook->SetMaxSize(wxSize(-1, 400));
	if (Theme::IsDarkMode())
	{
		notebook->SetBackgroundColour(wxColour(45, 45, 45));
		notebook->SetForegroundColour(wxColour(220, 220, 220));
	}

	auto* pathsTab = new PathsTab(notebook);
	pathsTab->loadConfiguration(configuration);
	pathsTab->loadLocalization(localization);
	pathsTab->initializePaths();
	pathsTab->SetBackgroundColour(Theme::GetThemedColour(wxColour(255, 245, 245), wxColour(55, 35, 35)));

	modsTab = new ModsTab(notebook);
	modsTab->loadConfiguration(configuration);
	modsTab->loadLocalization(localization);
	modsTab->initializeMods();
	modsTab->SetBackgroundColour(Theme::GetThemedColour(wxColour(245, 255, 255), wxColour(35, 55, 55)));

	optionsTab = new OptionsTab(notebook);
	optionsTab->loadConfiguration(configuration);
	optionsTab->loadLocalization(localization);
	optionsTab->initializeOptions();
	optionsTab->SetBackgroundColour(Theme::GetThemedColour(wxColour(245, 255, 245), wxColour(35, 55, 35)));

	convertTab = new ConvertTab(notebook);
	convertTab->loadConfiguration(configuration);
	convertTab->loadLocalization(localization);
	convertTab->loadSelf(this);
	convertTab->initializeConvert();
	convertTab->SetBackgroundColour(Theme::GetThemedColour(wxColour(245, 245, 255), wxColour(35, 35, 55)));

	notebook->AddPage(pathsTab, tr("PATHSTAB"));
	notebook->AddPage(modsTab, tr("MODSTAB"));
	notebook->AddPage(optionsTab, tr("OPTIONSTAB"));
	notebook->AddPage(convertTab, tr("CONVERTTAB"));
	notebook->Layout();
	// The options tab is a scrolled window: its virtual size must cover every option box,
	// otherwise the scrollbar range stays at the (empty) window size and the options that
	// don't fit into the visible area cannot be reached.
	optionsTab->FitInside();

	logWindow = new LogWindow(this, localization);
	logWindow->SetMinSize(wxSize(-1, 200));

	vbox->Add(notebook, wxSizerFlags(1).Expand().Border(wxALL, 1));
	vbox->Add(logWindow, wxSizerFlags(1).Expand().Border(wxALL, 1));

	this->SetSizer(vbox);
	if (Theme::IsDarkMode())
	{
		this->SetBackgroundColour(wxColour(45, 45, 45));
	}
	this->Centre();
	Bind(wxEVT_SIZE, &MainFrame::onResize, this);
}

void MainFrame::onResize(wxSizeEvent& event)
{
	// layout everything in the dialog
	optionsTab->FitInside();
	optionsTab->Layout();
	event.Skip();
}

void MainFrame::initSecondTail(const std::filesystem::path& tailSource) const
{
	logWindow->initializeSecondTail(tailSource);
}

void MainFrame::terminateSecondTail() const
{
	logWindow->terminateSecondTail();
}

void MainFrame::OnExit(wxCommandEvent& WXUNUSED(event))
{
	Close(true);
}

void MainFrame::OnClose(wxCloseEvent& event)
{
	// Closing mid-conversion would leave the converter running headless, or a half-copied mod behind.
	if (event.CanVeto() && convertTab && convertTab->isBusy())
	{
		if (wxMessageBox(tr("CONVERTINPROGRESSBODY"), tr("CONVERTINPROGRESSTITLE"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
		{
			event.Veto();
			return;
		}
	}
	if (logWindow)
		logWindow->stopTails();
	event.Skip(); // default handler destroys the frame.
}

void MainFrame::OnAbout(wxCommandEvent& WXUNUSED(event))
{
	wxMessageBox(tr("ABOUTBODY"), tr("ABOUTTITLE"), wxOK | wxICON_INFORMATION);
}

void MainFrame::OnSupportUs(wxCommandEvent& WXUNUSED(event))
{
	wxLaunchDefaultBrowser("https://www.patreon.com/ParadoxGameConverters");
}

void MainFrame::OnCheckForUpdates(wxCommandEvent& WXUNUSED(event))
{
	checkForUpdates(false);
}

void MainFrame::checkForUpdates(const bool quiet)
{
	wxBusyCursor busy;
	if (isUpdateAvailable("commit_id.txt", configuration->getPagesCommitIdUrl(), configuration->getName()))
	{
		showUpdateButton();
		if (!quiet && wxMessageBox(tr("NEWVERSIONBODY"), tr("NEWVERSIONTITLE"), wxYES_NO | wxICON_INFORMATION, this) == wxYES)
			openGitHubReleasePage();
	}
	else if (!quiet && wxMessageBox(tr("NONEWVERSIONBODY"), tr("NONEWVERSIONTITLE"), wxYES_NO | wxICON_INFORMATION, this) == wxYES)
	{
		openReleasePages();
	}
}

void MainFrame::OnReadUpdateDescription(wxCommandEvent& WXUNUSED(event))
{
	wxBusyCursor busy;
	const auto info = getLatestReleaseInfo(configuration->getName());
	if (info.version.empty())
		wxMessageBox(tr("NOUPDATEDESCRIPTION"), tr("READUPDATEDESCRIPTION"), wxOK | wxICON_WARNING, this);
	else if (wxMessageBox(getUpdateMessageBody(tr("UPDATEDESCRIPTIONBODY"), info), tr("READUPDATEDESCRIPTION"), wxYES_NO | wxICON_INFORMATION, this) == wxYES)
		openGitHubReleasePage();
}

void MainFrame::showUpdateButton()
{
	auto* statusBar = GetStatusBar();
	if (updateButton || !statusBar)
		return;

	updateButton = new wxButton(statusBar, wxID_ANY, tr("NEWVERSIONTITLE"), wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxBU_EXACTFIT);
	updateButton->SetBitmap(wxArtProvider::GetBitmap(wxART_GO_DOWN, wxART_BUTTON, FromDIP(wxSize(16, 16))));
	updateButton->SetBackgroundColour(statusBar->GetBackgroundColour());
	updateButton->SetForegroundColour(statusBar->GetForegroundColour());
	updateButton->SetCursor(wxCursor(wxCURSOR_HAND));
	updateButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		openGitHubReleasePage();
	});

	const int fieldWidths[] = {-1, updateButton->GetBestSize().GetWidth()};
	statusBar->SetFieldsCount(2, fieldWidths);
	const auto placeButton = [this, statusBar] {
		wxRect field;
		if (statusBar->GetFieldRect(1, field))
			updateButton->SetSize(field);
	};
	statusBar->Bind(wxEVT_SIZE, [placeButton](wxSizeEvent& event) {
		placeButton();
		event.Skip();
	});
	placeButton();
}

void MainFrame::openGitHubReleasePage() const
{
	if (!configuration->getLatestGitHubConverterReleaseUrl().empty())
		wxLaunchDefaultBrowser(configuration->getLatestGitHubConverterReleaseUrl());
}

void MainFrame::openReleasePages() const
{
	if (!configuration->getConverterReleaseForumThread().empty())
		wxLaunchDefaultBrowser(configuration->getConverterReleaseForumThread());
	openGitHubReleasePage();
}

void MainFrame::OnLanguageChange(wxCommandEvent& event)
{
	localization->saveLanguage(event.GetId() - languageMenuBaseID);
	wxMessageBox(tr("LANGUAGESAVEDBODY"), tr("LANGUAGESAVED"), wxOK | wxICON_INFORMATION);
}

void MainFrame::OnProgressMessage(wxCommandEvent& event)
{
	convertTab->setProgress(event.GetInt());
}

void MainFrame::OnLogLevelChange(wxCommandEvent& event)
{
	logWindow->setLogLevel(event.GetInt());
}

void MainFrame::OnBlankLog(wxCommandEvent& WXUNUSED(event))
{
	logWindow->blankLog();
}

void MainFrame::OnUpdateMods(wxCommandEvent& WXUNUSED(event))
{
	notebook->RemovePage(1); // Why bother updating when we can delete.
	modsTab->Destroy();

	modsTab = new ModsTab(notebook); // New tab altogether.
	modsTab->loadConfiguration(configuration);
	modsTab->loadLocalization(localization);
	modsTab->initializeMods();
	modsTab->SetBackgroundColour(Theme::GetThemedColour(wxColour(245, 255, 255), wxColour(35, 55, 55)));

	notebook->InsertPage(1, modsTab, tr("MODSTAB"), true, -1); // Back where it was.
	notebook->Layout();
	notebook->SetSelection(0); // Tab back to paths.
}
