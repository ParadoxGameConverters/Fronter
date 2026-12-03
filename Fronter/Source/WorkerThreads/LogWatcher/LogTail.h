#ifndef LOG_TAIL_H
#define LOG_TAIL_H
#include <filesystem>
#include <string>
#include <vector>

// Follows a text log that another process (or our own Log) keeps appending to, like "tail -f".
// - The file may not exist yet; we simply return nothing until it does.
// - A line is only returned once its newline arrives, so a line caught mid-write is not split in two.
// - If the file shrinks (it was cleared or recreated), we start reading it again from the top.
class LogTail
{
  public:
	explicit LogTail(std::filesystem::path theSource): source(std::move(theSource)) {}

	// Returns all complete lines appended since the last call. With flushPartial, an unterminated last line is returned too.
	[[nodiscard]] std::vector<std::string> readNewLines(bool flushPartial = false);

	[[nodiscard]] const auto& getSource() const { return source; }

  private:
	std::filesystem::path source;
	std::uintmax_t position = 0;
	std::string partialLine;
};

#endif // LOG_TAIL_H
