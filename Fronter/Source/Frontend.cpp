#include "Frontend.h"
#include "Frames/MainFrame.h"
#include "Utils/Theme.h"
#include <fstream>

wxIMPLEMENT_APP(Frontend);
#define tr localization->translate

bool Frontend::OnInit()
{
	// Fresh log for every session; the log window tails it from the top.
	std::ofstream clearLog("log.txt", std::ofstream::trunc);
	clearLog.close();

	localization = std::make_shared<Localization>();
	configuration = std::make_shared<Configuration>();
	auto* frame = new MainFrame(tr("TITLETITLE") + tr(configuration->getSourceGame()) + tr("TITLETO") + tr(configuration->getTargetGame()),
		 wxPoint(50, 50),
		 wxSize(1200, 600));
	frame->loadConfiguration(configuration);
	frame->loadLocalization(localization);
	frame->initFrame();
	if (wxFileExists("converter.ico"))
		frame->SetIcon(wxIcon(wxT("converter.ico"), wxBITMAP_TYPE_ICO, 16, 16));

	auto* menuFile = new wxMenu;
	menuFile->Append(wxID_EXIT, tr("EXIT"));
	auto* menuHelp = new wxMenu;
	menuHelp->Append(wxID_ABOUT, tr("ABOUT"));
	menuHelp->Append(wxID_NETWORK, tr("SUPPORT_US"));
	auto* menuBar = new wxMenuBar;
	menuBar->Append(menuFile, "&" + tr("MENUFILE"));
	auto* menuLanguages = new wxMenu;

	// Language items live above wx's own ids so they can't collide with stock menu items.
	auto i = 0;
	for (const auto& language: localization->getLoadedLanguages())
	{
		menuLanguages->Append(MainFrame::languageMenuBaseID + i, localization->translateLanguage(language), localization->translateLanguage(language));
		++i;
	}
	if (i > 0)
		frame->Bind(wxEVT_MENU, &MainFrame::OnLanguageChange, frame, MainFrame::languageMenuBaseID, MainFrame::languageMenuBaseID + i - 1);

	menuBar->Append(menuLanguages, "&" + tr("LANGUAGE"));
	menuBar->Append(menuHelp, "&" + tr("MENUPGCG"));
	if (configuration->getEnableUpdateChecker())
	{
		auto* menuUpdates = new wxMenu;
		menuUpdates->Append(wxID_REFRESH, tr("CHECKFORUPDATES"));
		menuUpdates->Append(wxID_INFO, tr("READUPDATEDESCRIPTION"));
		menuBar->Append(menuUpdates, "&" + tr("MENUUPDATES"));
	}

	frame->SetMenuBar(menuBar);
	frame->CreateStatusBar();
	frame->SetStatusText(tr("FOOTER"));
	if (Theme::IsDarkMode())
	{
		if (auto* sb = frame->GetStatusBar())
		{
			sb->SetBackgroundColour(wxColour(45, 45, 45));
			sb->SetForegroundColour(wxColour(220, 220, 220));
		}
	}
	frame->Show(true);
	frame->SendSizeEvent();
	frame->Refresh();
	frame->Update();

	// check for updates on startup
	if (configuration->getEnableUpdateChecker() && configuration->getCheckForUpdatesOnStartup())
		frame->checkForUpdates(true);

	return true;
}
