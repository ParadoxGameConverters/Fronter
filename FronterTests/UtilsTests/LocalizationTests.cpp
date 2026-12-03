#include "TestHelpers.h"
#include "Utils/Localization/Localization.h"
#include "gmock/gmock.h"
#include "gtest/gtest.h"

using testing::ElementsAre;

namespace
{
// Two languages, english complete, french partial; written the way the shipped files are (BOM, CRLF, one-space indent).
void writeLocalization(const ScratchFolder& scratch)
{
	scratch.write("converter_languages.yml", "\xEF\xBB\xBFl_english: \"English\"\r\nl_french: \"Fran\xC3\xA7\x61is\"\r\n");
	scratch.write("converter_l_english.yml",
		 "\xEF\xBB\xBFl_english:\r\n"
		 " CONVERTBUTTON: \"Convert\"\r\n"
		 " ABOUTBODY: \"Line one\\nLine two\"\r\n"
		 " EXIT: \"Exit\"\r\n");
	scratch.write("converter_l_french.yml",
		 "l_french:\n"
		 "\tCONVERTBUTTON: \"Convertir\"\n" // tab instead of space
		 "  # a comment\n"
		 " BROKEN LINE WITHOUT QUOTES\n");
}
} // namespace

TEST(LocalizationTests, LanguagesAreListedInFileOrder)
{
	const ScratchFolder scratch("LocalizationLanguages");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	EXPECT_THAT(localization.getLoadedLanguages(), ElementsAre("english", "french"));
	EXPECT_EQ(L"English", localization.translateLanguage("english"));
	EXPECT_EQ(L"Français", localization.translateLanguage("french"));
}

TEST(LocalizationTests, EnglishIsTheDefaultLanguage)
{
	const ScratchFolder scratch("LocalizationDefault");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	EXPECT_EQ("english", localization.getSetLanguage());
	EXPECT_EQ(L"Convert", localization.translate("CONVERTBUTTON"));
}

TEST(LocalizationTests, SelectedLanguageIsUsedAndFallsBackToEnglish)
{
	const ScratchFolder scratch("LocalizationFrench");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	localization.saveLanguage(1);

	EXPECT_EQ("french", localization.getSetLanguage());
	EXPECT_EQ(L"Convertir", localization.translate("CONVERTBUTTON"));
	EXPECT_EQ(L"Exit", localization.translate("EXIT")); // no french text, english it is
}

TEST(LocalizationTests, MissingTranslationShowsTheKey)
{
	const ScratchFolder scratch("LocalizationMissing");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	EXPECT_EQ(L"NOT_TRANSLATED", localization.translate("NOT_TRANSLATED"));
	EXPECT_EQ(L"", localization.translate(""));
}

TEST(LocalizationTests, EscapedNewlinesBecomeNewlines)
{
	const ScratchFolder scratch("LocalizationNewlines");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	EXPECT_EQ(L"Line one\nLine two", localization.translate("ABOUTBODY"));
}

TEST(LocalizationTests, LanguageChoiceIsSavedAndRestored)
{
	const ScratchFolder scratch("LocalizationSaved");
	writeLocalization(scratch);
	{
		Localization localization(scratch.path());
		localization.saveLanguage(1);
	}
	EXPECT_EQ("language=french", readFile(scratch / "fronter-language.txt"));

	const Localization restored(scratch.path());
	EXPECT_EQ("french", restored.getSetLanguage());
}

TEST(LocalizationTests, SavedLanguageThatIsNoLongerShippedFallsBackToEnglish)
{
	const ScratchFolder scratch("LocalizationSavedGone");
	writeLocalization(scratch);
	scratch.write("fronter-language.txt", "language=klingon");

	const Localization localization(scratch.path());

	EXPECT_EQ("english", localization.getSetLanguage());
}

TEST(LocalizationTests, ImpossibleLanguagePickIsIgnored)
{
	// Used to read past the end of the language list.
	const ScratchFolder scratch("LocalizationBadPick");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	localization.saveLanguage(2);
	localization.saveLanguage(-1);

	EXPECT_EQ("english", localization.getSetLanguage());
	EXPECT_FALSE(std::filesystem::exists(scratch / "fronter-language.txt"));
}

TEST(LocalizationTests, YmlFilesThatAreNotLocalizationAreSkipped)
{
	const ScratchFolder scratch("LocalizationNotLoc");
	writeLocalization(scratch);
	scratch.write("settings.yml", "window:\n  width: 800\n");

	Localization localization(scratch.path());

	EXPECT_EQ(L"width", localization.translate("width"));
}

TEST(LocalizationTests, MissingLocalizationLeavesKeysVisible)
{
	Localization localization(std::filesystem::path("TestScratch/no/localization"));

	EXPECT_TRUE(localization.getLoadedLanguages().empty());
	EXPECT_EQ(L"CONVERTBUTTON", localization.translate("CONVERTBUTTON"));
}

TEST(LocalizationTests, MissingTooltipStaysEmpty)
{
	// Converters reference tooltip keys they never got around to writing; a raw key as tooltip helps nobody.
	const ScratchFolder scratch("LocalizationTooltip");
	writeLocalization(scratch);
	Localization localization(scratch.path());

	EXPECT_EQ(L"", localization.translateOptional("SOMEOPTIONTIP"));
	EXPECT_EQ(L"Exit", localization.translateOptional("EXIT"));
}
