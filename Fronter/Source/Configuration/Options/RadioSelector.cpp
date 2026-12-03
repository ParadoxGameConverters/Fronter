#include "RadioSelector.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"
#include <algorithm>

RadioSelector::RadioSelector(std::istream& theStream)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
	normalizeDefaults();
}

void RadioSelector::normalizeDefaults()
{
	if (radioOptions.empty())
	{
		Log(LogLevel::Warning) << "Radio selector has no options!";
		return;
	}

	// Exactly one option must be selected, otherwise we'd be exporting an empty value to the converter.
	auto selected = false;
	for (const auto& option: radioOptions)
	{
		if (!option->getValue())
			continue;
		if (selected)
		{
			Log(LogLevel::Warning) << "Radio selector has more than one default option, " << option->getName() << " will not be selected by default.";
			option->unsetValue();
		}
		selected = true;
	}
	if (!selected)
	{
		Log(LogLevel::Warning) << "Radio selector has no default option, defaulting to " << radioOptions.front()->getName() << ".";
		radioOptions.front()->setValue();
	}
}

void RadioSelector::registerKeys()
{
	registerKeyword("radioOption", [this](std::istream& theStream) {
		optionCounter++;
		auto newOption = std::make_shared<RadioOption>(theStream, optionCounter);
		radioOptions.emplace_back(newOption);
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}

std::string RadioSelector::getSelectedValue() const
{
	for (const auto& option: radioOptions)
		if (option->getValue())
			return option->getName();
	return std::string();
}

int RadioSelector::getSelectedID() const
{
	for (const auto& option: radioOptions)
		if (option->getValue())
			return option->getID();
	return 0;
}

void RadioSelector::setSelectedID(const int selection)
{
	// An unknown selection must not leave us with nothing selected. Keep what we have.
	if (std::ranges::none_of(radioOptions, [selection](const auto& option) {
			 return option->getID() == selection;
		 }))
	{
		Log(LogLevel::Warning) << "Attempted setting a radio selector ID that does not exist!";
		return;
	}
	for (const auto& option: radioOptions)
	{
		if (option->getID() == selection)
			option->setValue();
		else
			option->unsetValue();
	}
}

void RadioSelector::setSelectedValue(const std::string& selection)
{
	// An unknown selection (say, from an old configuration.txt) must not leave us with nothing selected. Keep what we have.
	if (std::ranges::none_of(radioOptions, [&selection](const auto& option) {
			 return option->getName() == selection;
		 }))
	{
		Log(LogLevel::Warning) << "Attempted setting a radio selector value that does not exist: " << selection << ", keeping " << getSelectedValue() << ".";
		return;
	}
	for (const auto& option: radioOptions)
	{
		if (option->getName() == selection)
			option->setValue();
		else
			option->unsetValue();
	}
}