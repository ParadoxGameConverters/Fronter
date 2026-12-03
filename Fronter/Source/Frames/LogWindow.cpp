#include "LogWindow.h"
#include "../Utils/PathString.h"
#include "../Utils/Theme.h"
#include "Log.h"
#include "OSCompatibilityLayer.h"
#include <algorithm>
#define tr localization->translate

wxDEFINE_EVENT(wxEVT_PROGRESSMESSAGE, LogMessageEvent);

void FronterGridCellRenderer::Draw(wxGrid& grid, wxGridCellAttr& attr, wxDC& dc, const wxRect& rect, const int row, const int col, bool isSelected)
{
	wxGridCellStringRenderer::Draw(grid, attr, dc, rect, row, col, false);
}

void LogWindow::OnSize(wxSizeEvent& event)
{
	const auto width = GetClientSize().x - wxSystemSettings::GetMetric(wxSYS_VSCROLL_X);
	theGrid->SetColSize(2, width - theGrid->GetColSize(0) - theGrid->GetColSize(1));
	event.Skip();
}

LogWindow::LogWindow(wxWindow* parent, std::shared_ptr<Localization> theLocalization): wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize)
{
	m_pParent = parent;
	Bind(wxEVT_TAILTHREAD, &LogWindow::OnTailPush, this);
	localization = std::move(theLocalization);

	theGrid = new wxGrid(this, wxID_ANY);

	theGrid->SetDefaultRenderer(new FronterGridCellRenderer); // We are using our own grid renderer which disables selections.

	theGrid->CreateGrid(0, 3, wxGrid::wxGridSelectCells);
	theGrid->EnableEditing(false);
	theGrid->HideCellEditControl();
	theGrid->HideRowLabels();
	theGrid->SetColLabelValue(0, tr("LOGTIME"));
	theGrid->SetColLabelValue(1, tr("LOGSEVERITY"));
	theGrid->SetColLabelValue(2, tr("LOGMESSAGE"));
	theGrid->SetColLabelAlignment(wxLEFT, wxCENTER);
	theGrid->SetScrollRate(0, 20);
	theGrid->SetColLabelSize(20);
	// Adapt grid colours to system theme (dark/light).
	if (Theme::IsDarkMode())
	{
		theGrid->SetDefaultCellBackgroundColour(wxColour(45, 45, 45));
		theGrid->SetDefaultCellTextColour(wxColour(220, 220, 220));
		theGrid->SetLabelBackgroundColour(wxColour(55, 55, 55));
		theGrid->SetLabelTextColour(wxColour(220, 220, 220));
		theGrid->SetGridLineColour(wxColour(70, 70, 70));
	}
	else
	{
		theGrid->SetDefaultCellBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
		theGrid->SetDefaultCellTextColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
		theGrid->SetLabelBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNFACE));
		theGrid->SetLabelTextColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNTEXT));
		theGrid->SetGridLineColour(wxSystemSettings::GetColour(wxSYS_COLOUR_BTNSHADOW));
	}
	theGrid->Bind(wxEVT_GRID_CELL_LEFT_CLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_CELL_RIGHT_CLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_CELL_RIGHT_DCLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_LABEL_LEFT_CLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_LABEL_LEFT_DCLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_LABEL_RIGHT_CLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_LABEL_RIGHT_DCLICK, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_SELECT_CELL, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_GRID_COL_MOVE, &LogWindow::eatClick, this);
	theGrid->Bind(wxEVT_SIZE, &LogWindow::OnSize, this);
	theGrid->DisableDragColSize();
	theGrid->DisableDragRowSize();
	theGrid->DisableDragCell();
	theGrid->DisableDragColMove();
	theGrid->DisableDragGridSize();
	theGrid->DisableCellEditControl();
	theGrid->DisableColResize(0);
	theGrid->DisableColResize(1);
	theGrid->SetColMinimalWidth(0, 150);
	theGrid->SetColMinimalWidth(1, 100);
	theGrid->SetColSize(0, 150);
	theGrid->SetColSize(1, 100);

	auto* logBox = new wxBoxSizer(wxVERTICAL);
	this->SetSizer(logBox);
	wxWindowBase::Layout();
	logBox->Fit(this);
	logBox->Add(theGrid, 1, wxEXPAND | wxALL);

	initializeTail();
}

void LogWindow::eatClick(wxGridEvent& WXUNUSED(event))
{
	// yum.
}

LogWindow::~LogWindow()
{
	stopTails();
}

void LogWindow::initializeTail()
{
	logWatcher = new LogWatcher(this);
	logWatcher->setEmitterMode(true);
	logWatcher->setTailSource("log.txt");
	if (logWatcher->Create() != wxTHREAD_NO_ERROR || logWatcher->Run() != wxTHREAD_NO_ERROR)
	{
		delete logWatcher;
		logWatcher = nullptr;
		wxMessageBox("Could not start log watcher, the log will stay empty.", "Fronter", wxOK | wxICON_WARNING);
	}
}

void LogWindow::initializeSecondTail(const std::filesystem::path& tailSource)
{
	// A previous conversion's tail must be fully stopped before we start following the converter's log anew.
	stopTail(logWatcher2);

	logWatcher2 = new LogWatcher(this);
	logWatcher2->setTranscriberMode(true);
	logWatcher2->setTailSource(tailSource);
	if (logWatcher2->Create() != wxTHREAD_NO_ERROR || logWatcher2->Run() != wxTHREAD_NO_ERROR)
	{
		delete logWatcher2;
		logWatcher2 = nullptr;
		Log(LogLevel::Error) << "Could not start following converter's log. Check " << pathToUTF8(tailSource) << " once the converter is done.";
	}
}

void LogWindow::terminateSecondTail()
{
	// Stopping waits for the tail to read the last lines of converter's log, so nothing gets lost.
	stopTail(logWatcher2);
}

void LogWindow::stopTails()
{
	stopTail(logWatcher2);
	stopTail(logWatcher);
}

void LogWindow::stopTail(LogWatcher*& watcher)
{
	if (!watcher)
		return;
	watcher->terminateTail();
	watcher->Wait();
	delete watcher;
	watcher = nullptr;
}

void LogWindow::OnTailPush(LogMessageEvent& event)
{
	const auto logMessage = event.GetMessage();
	const auto timestamp = "  " + logMessage.timestamp + "  ";

	auto bgcolor = wxColour(0, 0, 0);
	auto fgcolor = wxColour(0, 0, 0);
	std::string severity;
	if (logMessage.logLevel == LogLevel::Info)
	{
		bgcolor = Theme::GetThemedColour(wxColour(255, 255, 255), wxColour(50, 50, 50));
		fgcolor = Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220));
		severity = "  INFO  ";
	}
	else if (logMessage.logLevel == LogLevel::Debug)
	{
		bgcolor = Theme::GetThemedColour(wxColour(200, 200, 200), wxColour(65, 65, 65));
		fgcolor = Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(200, 200, 200));
		severity = "  DEBUG  ";
	}
	else if (logMessage.logLevel == LogLevel::Warning)
	{
		bgcolor = Theme::GetThemedColour(wxColour(255, 255, 200), wxColour(85, 72, 0));
		fgcolor = Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(255, 230, 130));
		severity = "  WARNING  ";
	}
	else if (logMessage.logLevel == LogLevel::Error)
	{
		bgcolor = Theme::GetThemedColour(wxColour(255, 200, 200), wxColour(85, 35, 35));
		fgcolor = Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(255, 180, 180));
		severity = "  ERROR  ";
	}
	else if (logMessage.logLevel == LogLevel::Notice)
	{
		bgcolor = Theme::GetThemedColour(wxColour(200, 255, 200), wxColour(35, 70, 35));
		fgcolor = Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(170, 255, 170));
		severity = "  NOTICE  ";
	}
	else if (logMessage.logLevel == LogLevel::Progress)
	{
		// Forward the progress message, stripped version, to parent.
		try
		{
			const auto progress = std::clamp(std::stoi(logMessage.message), 0, 100);
			LogMessageEvent evt(wxEVT_PROGRESSMESSAGE);
			evt.SetInt(progress);
			m_pParent->AddPendingEvent(evt);
			return;
		}
		catch (std::exception&)
		{
			return;
		}
	}

	const auto message = "  " + logMessage.message;
	theGrid->BeginBatch();
	theGrid->AppendRows(1, false);
	theGrid->SetRowSize(logCounter, 20);
	theGrid->SetCellValue(logCounter, 0, timestamp);
	theGrid->SetCellBackgroundColour(logCounter, 0, bgcolor);
	theGrid->SetCellTextColour(logCounter, 0, fgcolor);
	theGrid->SetCellAlignment(logCounter, 0, wxCENTER, wxCENTER);
	theGrid->SetCellValue(logCounter, 1, severity);
	theGrid->SetCellBackgroundColour(logCounter, 1, bgcolor);
	theGrid->SetCellTextColour(logCounter, 1, fgcolor);
	theGrid->SetCellAlignment(logCounter, 1, wxCENTER, wxCENTER);
	theGrid->SetCellValue(logCounter, 2, commonItems::convertUTF8ToUTF16(message));
	theGrid->SetCellBackgroundColour(logCounter, 2, bgcolor);
	theGrid->SetCellTextColour(logCounter, 2, fgcolor);
	theGrid->SetCellAlignment(logCounter, 2, wxLEFT, wxCENTER);
	theGrid->DisableRowResize(logCounter);
	theGrid->HideRow(logCounter);

	auto needUpdate = false;
	if ((logMessage.logLevel == LogLevel::Debug && logLevel >= 3) || (logMessage.logLevel == LogLevel::Info && logLevel >= 2) ||
		 (logMessage.logLevel == LogLevel::Warning && logLevel >= 1) || (logMessage.logLevel == LogLevel::Error || logMessage.logLevel == LogLevel::Notice))
	{
		theGrid->ShowRow(logCounter);
		needUpdate = true;
	}
	theGrid->EndBatch();

	++logCounter;
	if (needUpdate)
	{
		theGrid->Scroll(0, logCounter);
	}
}

void LogWindow::setLogLevel(const int level)
{
	logLevel = level;
	theGrid->BeginBatch();
	for (auto row = 0; row < theGrid->GetNumberRows(); ++row)
	{
		auto value = theGrid->GetCellValue(row, 1);
		if ((value.find("DEBUG") != std::string::npos && logLevel < 3) || (value.find("INFO") != std::string::npos && logLevel < 2) ||
			 (value.find("WARNING") != std::string::npos && logLevel < 1))
			theGrid->HideRow(row);
		else
			theGrid->ShowRow(row);
	}
	theGrid->EndBatch();
	// GetParent()->Layout();
	if (logCounter > 0)
	{
		theGrid->Scroll(0, logCounter - 1);
		theGrid->MakeCellVisible(logCounter - 1, 0);
	}
}

void LogWindow::blankLog()
{
	const auto rows = theGrid->GetNumberRows();
	theGrid->DeleteRows(0, rows, true);
	logCounter = 0;
}