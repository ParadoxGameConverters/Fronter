#include "SliceMessage.h"
#include "Log.h"



namespace
{
LogLevel parseLogLevel(const std::string& logLevel)
{
	if (logLevel == "INFO")
		return LogLevel::Info;
	if (logLevel == "WARNING" || logLevel == "WARN")
		return LogLevel::Warning;
	if (logLevel == "ERROR")
		return LogLevel::Error;
	if (logLevel == "PROGRESS")
		return LogLevel::Progress;
	if (logLevel == "NOTICE")
		return LogLevel::Notice;
	return LogLevel::Debug; // Debug or Unknown log level.
}
} // namespace

LogMessage sliceMessage(const std::string& message)
{
	LogMessage logMessage;

	// Logs written on windows and read elsewhere (or tailed mid-write) can carry line terminators.
	auto line = message;
	while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
		line.pop_back();

	// Is this a version dump?
	if (line.starts_with('*'))
	{
		// This is not a standard message. File as info ad verbatim.
		logMessage.message = line;
		return logMessage;
	}

	// A standard message looks like: "2026-12-03 11:00:00 [INFO] message". The timestamp is 19 characters long, and some
	// converters pad it a bit, so we expect the opening bracket somewhere between positions 20 and 24.
	const auto posOpen = line.find_first_of('[');
	if (posOpen == std::string::npos || posOpen < 20 || posOpen > 24)
	{
		// This is not a standard message. File as info ad verbatim.
		logMessage.message = line;
		return logMessage;
	}
	const auto posClose = line.find_first_of(']', posOpen);
	if (posClose == std::string::npos)
	{
		// something's very wrong with this message.
		logMessage.message = line;
		return logMessage;
	}

	logMessage.logLevel = parseLogLevel(line.substr(posOpen + 1, posClose - posOpen - 1));
	logMessage.timestamp = line.substr(0, 19);

	// The message proper follows the bracket and a single space. Either may be missing for an empty message.
	auto messageStart = posClose + 1;
	if (messageStart < line.size() && line[messageStart] == ' ')
		++messageStart;
	if (messageStart < line.size())
		logMessage.message = line.substr(messageStart);

	return logMessage;
}
