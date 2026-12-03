#include "LogTail.h"
#include <fstream>
#include <iterator>

std::vector<std::string> LogTail::readNewLines(const bool flushPartial)
{
	std::vector<std::string> lines;

	std::error_code errorCode;
	const auto fileSize = std::filesystem::file_size(source, errorCode);
	if (!errorCode)
	{
		if (fileSize < position)
		{
			// The log was cleared or recreated underneath us. Start over.
			position = 0;
			partialLine.clear();
		}

		if (fileSize > position)
		{
			std::ifstream logFile(source, std::ios::in | std::ios::binary);
			if (logFile.is_open())
			{
				logFile.seekg(static_cast<std::streamoff>(position));
				const std::string newData((std::istreambuf_iterator<char>(logFile)), std::istreambuf_iterator<char>());
				position += newData.size();
				partialLine += newData;

				std::size_t lineStart = 0;
				for (auto newLine = partialLine.find('\n'); newLine != std::string::npos; newLine = partialLine.find('\n', lineStart))
				{
					auto line = partialLine.substr(lineStart, newLine - lineStart);
					if (!line.empty() && line.back() == '\r')
						line.pop_back();
					lines.emplace_back(std::move(line));
					lineStart = newLine + 1;
				}
				partialLine.erase(0, lineStart);
			}
		}
	}

	if (flushPartial && !partialLine.empty())
	{
		if (partialLine.back() == '\r')
			partialLine.pop_back();
		lines.emplace_back(std::move(partialLine));
		partialLine.clear();
	}

	return lines;
}
