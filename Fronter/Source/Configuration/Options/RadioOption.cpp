#include "RadioOption.h"
#include "../FronterParseHelpers.h"
#include "CommonRegexes.h"
#include "Log.h"
#include "ParserHelpers.h"

RadioOption::RadioOption(std::istream& theStream, const int theID): ID(theID)
{
	registerKeys();
	parseStream(theStream);
	clearRegisteredKeywords();
}

void RadioOption::registerKeys()
{
	registerKeyword("name", [this](std::istream& theStream) {
		const commonItems::singleString nameStr(theStream);
		name = nameStr.getString();
	});
	registerKeyword("tooltip", [this](std::istream& theStream) {
		const commonItems::singleString tooltipStr(theStream);
		tooltip = tooltipStr.getString();
	});
	registerKeyword("displayName", [this](std::istream& theStream) {
		const commonItems::singleString nameStr(theStream);
		displayName = nameStr.getString();
	});
	registerKeyword("default", [this](std::istream& theStream) {
		const commonItems::singleString defaultStr(theStream);
		defaulted = isTrue(defaultStr.getString());
		if (defaulted)
			value = true;
	});
	registerRegex(commonItems::catchallRegex, commonItems::ignoreItem);
}
