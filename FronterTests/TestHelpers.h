#ifndef FRONTER_TEST_HELPERS_H
#define FRONTER_TEST_HELPERS_H
#include <filesystem>
#include <fstream>
#include <string>

// A private folder for one test, created empty and removed afterwards, so tests never see each other's files.
class ScratchFolder
{
  public:
	explicit ScratchFolder(const std::string& name): folder(std::filesystem::current_path() / "TestScratch" / name)
	{
		std::filesystem::remove_all(folder);
		std::filesystem::create_directories(folder);
	}
	~ScratchFolder()
	{
		std::error_code ignored;
		std::filesystem::remove_all(folder, ignored);
	}
	ScratchFolder(const ScratchFolder&) = delete;
	ScratchFolder& operator=(const ScratchFolder&) = delete;

	[[nodiscard]] const std::filesystem::path& path() const { return folder; }
	[[nodiscard]] std::filesystem::path operator/(const std::filesystem::path& relative) const { return folder / relative; }

	// Writes a file (creating folders on the way) with exactly the given content.
	std::filesystem::path write(const std::filesystem::path& relative, const std::string& content) const
	{
		const auto file = folder / relative;
		std::filesystem::create_directories(file.parent_path());
		std::ofstream stream(file, std::ios::binary | std::ios::trunc);
		stream << content;
		return file;
	}

	// Appends to a file without touching what's already there, like a converter writing its log.
	void append(const std::filesystem::path& relative, const std::string& content) const
	{
		std::ofstream stream(folder / relative, std::ios::binary | std::ios::app);
		stream << content;
	}

	void makeFolder(const std::filesystem::path& relative) const { std::filesystem::create_directories(folder / relative); }

  private:
	std::filesystem::path folder;
};

inline std::string readFile(const std::filesystem::path& file)
{
	std::ifstream stream(file, std::ios::binary);
	return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

#endif // FRONTER_TEST_HELPERS_H
