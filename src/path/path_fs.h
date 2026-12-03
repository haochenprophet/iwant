#ifndef PATH_FS_H
#define PATH_FS_H

#include "object/object.h"

#include <string>

// Filesystem-touching path worker (round 7).
//
// Pure lexical helpers live in CpathParse; this worker is the only place that
// calls the OS.  Windows uses UTF-8 <-> UTF-16 conversion + Win32 file APIs;
// POSIX uses realpath()/getcwd()/stat().
namespace n_path {

	class CpathFs : public Object
	{
	public:
		CpathFs();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		static int getcwd(std::string &out);
		static std::string home_dir();
		static std::string temp_dir();

		// Lexical absolute path (cwd + normalize, no filesystem query).
		static int absolute(const std::string &path, std::string &out,
			std::string *err = nullptr);
		// Canonical path: resolves symlinks for existing paths, absolute+dot
		// cleanup for missing ones.  Backslashes on Windows, slashes on POSIX.
		static int canonical(const std::string &path, std::string &out,
			std::string *err = nullptr);

		static bool exists(const std::string &path);
		static bool is_file(const std::string &path);
		static bool is_dir(const std::string &path);

		// "~" / "~/x" -> home directory; "~user" is left untouched (no user DB).
		static std::string expand_user(const std::string &path);
		// Windows: %VAR% and $VAR; POSIX: $VAR and ${VAR}.  Undefined names are
		// left byte-for-byte unchanged so the caller can detect them.
		static std::string expand_env(const std::string &path);
		static std::string expand(const std::string &path);

		// Component-boundary containment after canonicalization (Windows is
		// case-insensitive).  child == parent counts as within.
		static bool is_within(const std::string &child, const std::string &parent);
		static bool is_same(const std::string &a, const std::string &b);
	};

} // namespace n_path
using namespace n_path;

#endif // PATH_FS_H
