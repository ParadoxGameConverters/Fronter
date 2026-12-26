#ifndef UPDATE_INFO_H
#define UPDATE_INFO_H



#include <string>



// Compares the commit id we were built from against the one published online. Whitespace and newlines are ignored.
// An empty remote id means we couldn't learn anything, which is not a reason to bother the user.
[[nodiscard]] bool isNewerCommit(const std::string& localCommitId, const std::string& remoteCommitId);

// Reads GitHub's comparison of the released commit with ours. Builds that are ahead of the release, off on their own branch,
// or unknown to GitHub (404) are not outdated. If GitHub doesn't give a usable answer (rate limit...), we assume we're behind.
[[nodiscard]] bool isBehindRelease(const std::string& jsonResponse);

#endif // UPDATE_INFO_H
