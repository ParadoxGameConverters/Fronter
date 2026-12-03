#include "PathsTab.h"
#include "../../Configuration/PathFinder.h"
#include "../../Utils/Theme.h"
#include "OSCompatibilityLayer.h"
#include <filesystem>
#include <ranges>
#include <wx/filepicker.h>


using std::filesystem::current_path;
using std::filesystem::path;

#define tr localization->translate



wxDEFINE_EVENT(wxEVT_UPDATEMODS, wxCommandEvent);

PathsTab::PathsTab(wxWindow* parent): wxNotebookPage(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize)
{
	m_pParent = parent;
}

void PathsTab::initializePaths()
{
	// Initialize a 2-row table
	auto* gridSizer = new wxFlexGridSizer(2, 2, 5);
	SetSizer(gridSizer);

	const auto documentsDir = PathFinder::getUserDocumentsFolder();
	const PathFinder::SteamLookup steamLookup = [](const std::string& steamID) {
		return commonItems::getSteamInstallPath(steamID);
	};

	for (const auto& folder: configuration->getRequiredFolders() | std::ranges::views::values)
	{
		pickerCounter++;
		auto* st = new wxStaticText(this, wxID_ANY, tr(folder->getDisplayName()), wxDefaultPosition);
		st->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));

		const auto folderPath = PathFinder::resolveFolderPath(*folder, documentsDir, steamLookup);

		auto* dirPickerCtrl = new wxDirPickerCtrl(this,
			 pickerCounter,
			 wxString(folderPath.wstring()),
			 tr("BROWSE"),
			 wxDefaultPosition,
			 wxSize(650, wxDefaultCoord),
			 wxFLP_USE_TEXTCTRL | wxFLP_SMALL);
		dirPickerCtrl->Bind(wxEVT_DIRPICKER_CHANGED, &PathsTab::OnPathChanged, this);
		dirPickerCtrl->SetInitialDirectory(wxString(folderPath.wstring()));
		if (Theme::IsDarkMode())
		{
			if (auto* tc = dirPickerCtrl->GetTextCtrl())
			{
				tc->SetBackgroundColour(wxColour(60, 60, 60));
				tc->SetForegroundColour(wxColour(220, 220, 220));
			}
			// Also theme the picker button
			for (auto* child: dirPickerCtrl->GetChildren())
			{
				child->SetBackgroundColour(wxColour(70, 70, 70));
				child->SetForegroundColour(wxColour(220, 220, 220));
			}
		}
		folder->setID(pickerCounter);
		folder->setValue(folderPath);
		// Intermezzo for mod detection
		if (!configuration->getAutoGenerateModsFrom().empty() && folder->getName() == configuration->getAutoGenerateModsFrom())
			configuration->autoLocateMods();
		// Carry on
		st->SetToolTip(localization->translateOptional(folder->getTooltip()));
		GetSizer()->Add(st, 0, wxLEFT | wxRIGHT | wxALIGN_CENTER_VERTICAL, 5, nullptr);
		GetSizer()->Add(dirPickerCtrl, 0, wxLEFT | wxRIGHT | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5, nullptr);
	}

	for (const auto& file: configuration->getRequiredFiles() | std::ranges::views::values)
	{
		pickerCounter++;
		auto* st = new wxStaticText(this, wxID_ANY, tr(file->getDisplayName()), wxDefaultPosition);
		st->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));

		const auto resolvedFile = PathFinder::resolveFilePath(*file, documentsDir, current_path());
		const auto& filePath = resolvedFile.file;
		const auto& initialPath = resolvedFile.initialDirectory;

		std::string allowedExtension;
#if defined __WIN32__
		allowedExtension = file->getAllowedExtension();
#endif

		auto* filePickerCtrl = new wxFilePickerCtrl(this,
			 pickerCounter,
			 wxString(filePath.wstring()),
			 tr("BROWSE"),
			 allowedExtension,
			 wxDefaultPosition,
			 wxSize(650, wxDefaultCoord),
			 wxFLP_USE_TEXTCTRL | wxFLP_SMALL);
		filePickerCtrl->Bind(wxEVT_FILEPICKER_CHANGED, &PathsTab::OnPathChanged, this);
		filePickerCtrl->SetInitialDirectory(wxString(initialPath.wstring()));
		if (Theme::IsDarkMode())
		{
			if (auto* tc = filePickerCtrl->GetTextCtrl())
			{
				tc->SetBackgroundColour(wxColour(60, 60, 60));
				tc->SetForegroundColour(wxColour(220, 220, 220));
			}
			for (auto* child: filePickerCtrl->GetChildren())
			{
				child->SetBackgroundColour(wxColour(70, 70, 70));
				child->SetForegroundColour(wxColour(220, 220, 220));
			}
		}
		st->SetToolTip(localization->translateOptional(file->getTooltip()));
		file->setID(pickerCounter);
		file->setValue(filePath);
		GetSizer()->Add(st, 0, wxLEFT | wxRIGHT | wxALIGN_CENTER_VERTICAL, 5, nullptr);
		GetSizer()->Add(filePickerCtrl, 0, wxLEFT | wxRIGHT | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5, nullptr);
	}
}


void PathsTab::OnPathChanged(wxFileDirPickerEvent& evt)
{
	for (const auto& folder: configuration->getRequiredFolders() | std::ranges::views::values)
		if (folder->getID() == evt.GetId())
		{
			const auto validPath = commonItems::DoesFolderExist(path(evt.GetPath().ToStdWstring()));
			if (!validPath)
			{
				Log(LogLevel::Error) << "Cannot access folder: " << evt.GetPath().utf8_string() << " - Onedrive and similar symlink folders are not supported!";
				// Not bailing. We may not be able to access it but who knows, maybe converter can.
			}
			folder->setValue(evt.GetPath().ToStdWstring());
			Log(LogLevel::Info) << folder->getName() << " set to: " << evt.GetPath().utf8_string();
			// Intermezzo for mod detection
			if (!configuration->getAutoGenerateModsFrom().empty() && folder->getName() == configuration->getAutoGenerateModsFrom())
			{
				configuration->autoLocateMods();
				wxCommandEvent updateEvent(wxEVT_UPDATEMODS);
				m_pParent->AddPendingEvent(updateEvent);
			}
		}
	for (const auto& file: configuration->getRequiredFiles() | std::ranges::views::values)
		if (file->getID() == evt.GetId())
		{
			if (!commonItems::DoesFileExist(path(evt.GetPath().ToStdWstring())))
			{
				Log(LogLevel::Error) << "Cannot access file: " << evt.GetPath().utf8_string() << " - Onedrive and similar symlink folders are not supported!";
			}
			file->setValue(evt.GetPath().ToStdWstring());
			Log(LogLevel::Info) << file->getName() << " set to: " << evt.GetPath().utf8_string();
		}
}
