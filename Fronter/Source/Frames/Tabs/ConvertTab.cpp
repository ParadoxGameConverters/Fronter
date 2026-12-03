#include "ConvertTab.h"
#include "../../Utils/PathString.h"
#include "../../Utils/Theme.h"
#include "../MainFrame.h"
#include "OSCompatibilityLayer.h"
#include <algorithm>
#include <fstream>
#include <ranges>
#include <wx/wrapsizer.h>

#define tr localization->translate

wxDEFINE_EVENT(wxEVT_LOGLEVELCHANGED, wxCommandEvent);
wxDEFINE_EVENT(wxEVT_BLANKLOG, wxCommandEvent);

ConvertTab::ConvertTab(wxWindow* parent): wxNotebookPage(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize)
{
	m_pParent = parent;
	Bind(wxEVT_CONVERTERDONE, &ConvertTab::onConverterDone, this);
	Bind(wxEVT_COPIERDONE, &ConvertTab::onCopierDone, this);
}

void ConvertTab::initializeConvert()
{
	// Initialize a flex which will have 3 col, 4 rows
	auto* convertSizer = new wxGridSizer(4, 3, 0, 0);
	SetSizer(convertSizer);
	// convertSizer->SetVGap(50);

	auto* logPanel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_RAISED);
	logPanel->SetBackgroundColour(Theme::GetThemedColour(wxColour(230, 230, 245), wxColour(45, 45, 60)));
	auto* logSizer = new wxGridSizer(1, 1, 5, 5);
	logPanel->SetSizer(logSizer);

	wxArrayString boxChoices;
	boxChoices.Add(tr("LOGLEVEL0"));
	boxChoices.Add(tr("LOGLEVEL1"));
	boxChoices.Add(tr("LOGLEVEL2"));
	boxChoices.Add(tr("LOGLEVEL3"));

	auto* theButtonBox = new wxRadioBox(logPanel, wxID_ANY, tr("LOGLEVEL"), wxDefaultPosition, wxDefaultSize, boxChoices, 4);
	theButtonBox->SetSelection(1);
	theButtonBox->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	theButtonBox->SetBackgroundColour(Theme::GetThemedColour(wxColour(230, 230, 245), wxColour(45, 45, 60)));
	// wxRadioBox on MSW does not propagate foreground to its internal radio buttons - set on children as well.
	for (auto* child: theButtonBox->GetChildren())
	{
		child->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
		child->SetBackgroundColour(Theme::GetThemedColour(wxColour(230, 230, 245), wxColour(45, 45, 60)));
	}
	theButtonBox->Bind(wxEVT_RADIOBOX, [this](wxCommandEvent& event) {
		wxCommandEvent evt(wxEVT_LOGLEVELCHANGED);
		evt.SetInt(event.GetInt());
		m_pParent->AddPendingEvent(evt);
	});

	logSizer->Add(theButtonBox, wxSizerFlags(0).Center());

	convertSizer->Add(logPanel, wxSizerFlags(0).Center());

	// In the first cell goes a 2cx3r status table
	auto* statusPanel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_RAISED);
	statusPanel->SetBackgroundColour(Theme::GetThemedColour(wxColour(240, 240, 240), wxColour(50, 50, 50)));
	auto* statusSizer = new wxGridSizer(3, 2, 5, 5);
	statusPanel->SetSizer(statusSizer);

	auto* cell11 = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTSAVING"));
	cell11->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	statusSave = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTSTATUSPRE"));
	statusSave->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	auto* cell21 = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTCONVERTING"));
	cell21->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	statusConvert = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTSTATUSPRE"));
	statusConvert->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	auto* cell31 = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTCOPYING"));
	cell31->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	statusCopy = new wxStaticText(statusPanel, wxID_ANY, tr("CONVERTSTATUSPRE"));
	statusCopy->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));

	statusSizer->Add(cell11);
	statusSizer->Add(statusSave, wxSizerFlags(1).Align(1).CenterHorizontal());
	statusSizer->Add(cell21);
	statusSizer->Add(statusConvert, wxSizerFlags(1).Align(1).CenterHorizontal());
	statusSizer->Add(cell31);
	statusSizer->Add(statusCopy, wxSizerFlags(1).Align(1).CenterHorizontal());

	convertSizer->Add(statusPanel, wxSizerFlags(0).Center());
	convertSizer->AddStretchSpacer(0);

	// second row the gauge

	// In goes a 1cx2r holder table
	auto* gaugePanel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_RAISED);
	gaugePanel->SetBackgroundColour(Theme::GetThemedColour(wxColour(230, 245, 230), wxColour(45, 60, 45)));
	auto* gaugeSizer = new wxGridSizer(2, 1, 5, 5);
	gaugePanel->SetSizer(gaugeSizer);

	// Scale goes to 109.
	gauge = new wxGauge(gaugePanel, wxID_ANY, 109, wxDefaultPosition, wxDefaultSize, wxHORIZONTAL);
	gaugeCounter = new wxStaticText(gaugePanel, wxID_ANY, "0%");
	gaugeCounter->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));

	gaugeSizer->Add(gauge, wxSizerFlags(1).Top().CenterHorizontal());
	gaugeSizer->Add(gaugeCounter, wxSizerFlags(1).Top().CenterHorizontal());

	convertSizer->AddStretchSpacer(0);
	convertSizer->Add(gaugePanel, wxSizerFlags(1).Top().CenterHorizontal());
	convertSizer->AddStretchSpacer(0);

	// in third row goes a button

	convertButton = new wxButton(this, wxID_ANY, tr("CONVERTBUTTON"), wxDefaultPosition, wxDefaultSize);
	if (Theme::IsDarkMode())
	{
		convertButton->SetBackgroundColour(wxColour(60, 60, 60));
		convertButton->SetForegroundColour(wxColour(220, 220, 220));
	}
	convertButton->Bind(wxEVT_BUTTON, &ConvertTab::onConvertStarted, this);

	convertSizer->AddStretchSpacer(0);
	convertSizer->Add(convertButton, wxSizerFlags(1).Top().CenterHorizontal());
	convertSizer->AddStretchSpacer(0);

	// Fourth row is blank for cosmetics.

	Layout();
}

void ConvertTab::onConvertStarted(wxCommandEvent& WXUNUSED(event))
{
	if (busy)
		return;

	wxCommandEvent evt(wxEVT_BLANKLOG);
	m_pParent->AddPendingEvent(evt);
	setProgress(0);

	// Reset statuses
	statusSave->SetLabel(tr("CONVERTSTATUSPRE"));
	statusConvert->SetLabel(tr("CONVERTSTATUSPRE"));
	statusCopy->SetLabel(tr("CONVERTSTATUSPRE"));

	auto pathsOK = true;
	for (const auto& folder: configuration->getRequiredFolders() | std::views::values)
	{
		if (folder->isMandatory() && !commonItems::DoesFolderExist(folder->getValue()))
		{
			Log(LogLevel::Error) << "Launching converter failed - mandatory folder " << folder->getName() << " at " << pathToUTF8(folder->getValue())
										<< " not found.";
			pathsOK = false;
		}
	}
	for (const auto& file: configuration->getRequiredFiles() | std::views::values)
	{
		if (file->isMandatory() && !commonItems::DoesFileExist(file->getValue()))
		{
			Log(LogLevel::Error) << "Launching converter failed - mandatory file " << file->getName() << " at " << pathToUTF8(file->getValue()) << " not found.";
			pathsOK = false;
		}
	}
	if (!pathsOK)
		return;

	busy = true;
	convertButton->Disable();

	statusSave->SetLabel(tr("CONVERTSTATUSIN"));
	if (configuration->exportConfiguration())
		statusSave->SetLabel(tr("CONVERTSTATUSPOSTSUCCESS"));
	else
	{
		statusSave->SetLabel(tr("CONVERTSTATUSPOSTFAIL"));
		finish();
		return;
	}

	statusConvert->SetLabel(tr("CONVERTSTATUSIN"));
	configuration->clearSecondLog();
	mainFrame->initSecondTail(configuration->getSecondTailSource());
	converterLauncher = new ConverterLauncher(this);
	converterLauncher->loadConfiguration(configuration);
	if (converterLauncher->Create() != wxTHREAD_NO_ERROR || converterLauncher->Run() != wxTHREAD_NO_ERROR)
	{
		delete converterLauncher;
		converterLauncher = nullptr;
		Log(LogLevel::Error) << "Could not start the converter thread!";
		mainFrame->terminateSecondTail();
		statusConvert->SetLabel(tr("CONVERTSTATUSPOSTFAIL"));
		finish();
	}
}

void ConvertTab::onConverterDone(wxCommandEvent& event)
{
	converterLauncher = nullptr; // detached thread, it deletes itself.
	const auto message = event.GetInt();
	mainFrame->terminateSecondTail();
	if (message)
	{
		statusConvert->SetLabel(tr("CONVERTSTATUSPOSTSUCCESS"));
	}
	else
	{
		statusConvert->SetLabel(tr("CONVERTSTATUSPOSTFAIL"));
		finish();
		return;
	}
	statusCopy->SetLabel(tr("CONVERTSTATUSIN"));
	modCopier = new ModCopier(this);
	modCopier->loadConfiguration(configuration);
	if (modCopier->Create() != wxTHREAD_NO_ERROR || modCopier->Run() != wxTHREAD_NO_ERROR)
	{
		delete modCopier;
		modCopier = nullptr;
		Log(LogLevel::Error) << "Could not start the mod copier thread!";
		statusCopy->SetLabel(tr("CONVERTSTATUSPOSTFAIL"));
		finish();
	}
}

void ConvertTab::onCopierDone(wxCommandEvent& event)
{
	modCopier = nullptr; // detached thread, it deletes itself.
	const auto message = event.GetInt();
	if (message)
	{
		statusCopy->SetLabel(tr("CONVERTSTATUSPOSTSUCCESS"));
		setProgress(109);
	}
	else
	{
		statusCopy->SetLabel(tr("CONVERTSTATUSPOSTFAIL"));
	}
	finish();
}

void ConvertTab::finish()
{
	busy = false;
	convertButton->Enable();
}

void ConvertTab::setProgress(const int progress)
{
	// Scale goes to 109: converter reports up to 100, the last 9 are for mod copying, and the label shows it too.
	const auto clampedProgress = std::clamp(progress, 0, gauge->GetRange());
	gauge->SetValue(clampedProgress);
	gaugeCounter->SetLabel(std::to_string(clampedProgress) + "%");
}
