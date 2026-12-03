#ifndef PATH_STRING_H
#define PATH_STRING_H
#include <filesystem>
#include <string>

// For logging and display. path::string() throws on windows when a path holds characters outside the system codepage
// (cyrillic user name on a western windows, for example); UTF-8 can hold anything, and our log is UTF-8.
inline std::string pathToUTF8(const std::filesystem::path& thePath)
{
	const auto utf8 = thePath.u8string();
	return {utf8.begin(), utf8.end()};
}

#endif // PATH_STRING_H
