#include "OptionBox.h"
#include "../../Configuration/Configuration.h"
#include "../../Configuration/Options/Option.h"
#include "../../Utils/Theme.h"
#include "OSCompatibilityLayer.h"
#include <algorithm>
#include <wx/textctrl.h>
#define tr localization->translate

OptionBox::OptionBox(wxWindow* parent, const std::string& theName, const std::shared_ptr<Option>& theOption):
	 wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxEXPAND), optionName(theName)
{
	option = theOption;
}

void OptionBox::initializeOption()
{
	SetMinSize(wxSize(280, 150));

	auto* boxSizer = new wxBoxSizer(wxHORIZONTAL);
	SetSizer(boxSizer);
	SetBackgroundColour(Theme::GetThemedColour(wxColour(240, 240, 240), wxColour(50, 50, 50)));

	auto* boxHolder = new wxWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE | wxEXPAND);
	boxHolder->SetMinSize(wxSize(270, 140));

	boxSizer->Add(boxHolder, wxSizerFlags(1).Border(wxALL, 5));
	auto* flexGridSizer = new wxFlexGridSizer(1, 3, 3);
	boxHolder->SetSizer(flexGridSizer);
	boxHolder->SetBackgroundColour(Theme::GetThemedColour(wxColour(230, 230, 230), wxColour(60, 60, 60)));

	auto* st = new wxStaticText(boxHolder, wxID_ANY, tr(option->getDisplayName()), wxDefaultPosition, wxDefaultSize);
	st->SetToolTip(localization->translateOptional(option->getTooltip()));
	st->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
	flexGridSizer->Add(st, wxSizerFlags(1).Border(wxALL, 5));
	st->SetMinSize(wxSize(260, -1));
	st->Wrap(260);

	if (option->getRadioSelector().first)
	{
		auto first = true;
		for (const auto& radioOption: option->getRadioSelector().second->getOptions())
		{
			wxRadioButton* theButton;
			if (first)
			{
				theButton =
					 new wxRadioButton(boxHolder, radioOption->getID(), tr(radioOption->getDisplayName()), wxDefaultPosition, wxDefaultSize, wxRB_GROUP | wxEXPAND);
				first = false;
			}
			else
			{
				theButton = new wxRadioButton(boxHolder, radioOption->getID(), tr(radioOption->getDisplayName()), wxDefaultPosition, wxDefaultSize, wxEXPAND);
			}
			theButton->SetToolTip(localization->translateOptional(radioOption->getTooltip()));
			theButton->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
			// The model always holds exactly one selection (preloaded or default), so the buttons simply mirror it.
			theButton->SetValue(radioOption->getValue());

			theButton->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent& event) {
				option->setRadioSelectorID(event.GetId());
			});

			flexGridSizer->Add(theButton, wxSizerFlags(1).Border(wxLEFT | wxRIGHT, 5).Expand());
		}
	}

	if (option->getTextSelector().first)
	{
		const auto& selector = option->getTextSelector().second;
		long flag;
		if (selector->isEditable())
		{
			flag = wxBORDER_DEFAULT;
		}
		else
		{
			flag = wxBORDER_DEFAULT | wxTE_READONLY;
		}
		textField = new wxTextCtrl(boxHolder, wxID_ANY, selector->getValue(), wxDefaultPosition, wxDefaultSize, flag);
		textField->SetToolTip(localization->translateOptional(selector->getTooltip()));
		if (Theme::IsDarkMode())
		{
			textField->SetBackgroundColour(wxColour(60, 60, 60));
			textField->SetForegroundColour(wxColour(220, 220, 220));
		}

		textField->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
			const auto result = commonItems::convertUTF8ToASCII(commonItems::UTF16ToUTF8(event.GetString().ToStdWstring()));
			option->setTextSelectorValue(result);
			if (event.GetString() != wxString(result))
			{
				// ChangeValue doesn't fire another wxEVT_TEXT, unlike SetValue.
				const auto insertionPoint = textField->GetInsertionPoint();
				textField->ChangeValue(result);
				textField->SetInsertionPoint(std::min(insertionPoint, textField->GetLastPosition()));
			}
		});
		flexGridSizer->Add(textField, wxSizerFlags(1).Border(wxALL, 5).Expand().CenterHorizontal());
	}

	if (option->getCheckBoxSelector().first)
	{
		for (const auto& checkBoxOption: option->getCheckBoxSelector().second->getOptions())
		{
			auto* theCheckBox = new wxCheckBox(boxHolder,
				 checkBoxOption->getID(),
				 tr(checkBoxOption->getDisplayName()),
				 wxDefaultPosition,
				 wxDefaultSize,
				 wxEXPAND,
				 wxDefaultValidator,
				 checkBoxOption->getName());
			theCheckBox->SetToolTip(localization->translateOptional(checkBoxOption->getTooltip()));
			theCheckBox->SetForegroundColour(Theme::GetThemedColour(wxColour(0, 0, 0), wxColour(220, 220, 220)));
			if (option->isCheckBoxSelectorPreloaded())
			{
				if (option->getCheckBoxSelector().second->getSelectedIDs().count(checkBoxOption->getID()))
				{
					theCheckBox->SetValue(true);
				}
				else
				{
					theCheckBox->SetValue(false);
				}
			}
			else
			{
				theCheckBox->SetValue(checkBoxOption->isDefault());
			}

			theCheckBox->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& WXUNUSED(event)) {
				std::set<int> toSelect;
				for (const auto& checkPtr: checkBoxes)
				{
					if (checkPtr->GetValue())
						toSelect.insert(checkPtr->GetId());
				}
				option->setCheckBoxSelectorIDs(toSelect);
			});

			checkBoxes.emplace_back(theCheckBox);
			flexGridSizer->Add(theCheckBox, wxSizerFlags(1).Border(wxLEFT | wxRIGHT, 5).Expand());
		}
	}

	// Fit the box to its content: wide enough for the longest entry, tall enough for every entry but no taller,
	// so a row of short options stays compact. A control's size right after creation is not its final size on GTK,
	// so ask the sizer instead, and count the holder's own border and margin, otherwise long labels get clipped.
	const auto content = flexGridSizer->CalcMin();
	const auto contentWidth = content.GetWidth() + 2 * 5 + 2;
	const auto contentHeight = content.GetHeight() + 2 * 5 + 2;
	SetMinSize(wxSize(std::max(contentWidth, GetMinWidth()), std::max(contentHeight, GetMinHeight())));
	boxHolder->Layout();
}
