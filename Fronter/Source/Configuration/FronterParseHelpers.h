#ifndef FRONTER_PARSE_HELPERS_H
#define FRONTER_PARSE_HELPERS_H
#include <algorithm>
#include <cctype>
#include <string>

// Fronter files say "true"/"false", but people write configs by hand and paradox script says "yes"/"no". Accept both.
inline bool isTrue(std::string value)
{
	std::ranges::transform(value, value.begin(), [](const unsigned char c) {
		return static_cast<char>(std::tolower(c));
	});
	return value == "true" || value == "yes";
}

#endif // FRONTER_PARSE_HELPERS_H
