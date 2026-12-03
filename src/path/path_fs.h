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

	struct CpathInfo
	{
		bool exists;
		bool is_file;
		bool is_dir;
		bool is_link;
		bool readonly;
		bool hidden;
		bool system;
		unsigned long long attributes;
		long long size;
		long long mtime;
		long long atime;
		long long ctime;

		CpathInfo() : exists(false), is_file(false), is_dir(false), is_link(false),
			readonly(false), hidden(false), system(false), attributes(0),
			size(0), mtime(0), atime(0), ctime(0) {}
	};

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

		// Round 11: query/show surface.
		static int info(const std::string &path, CpathInfo &out, std::string *err = nullptr);
		static bool is_link(const std::string &path);
		// Resolved target of a link (Windows: final path after reparse resolution);
		// returns -1 with an error when path is not a link.
		static int readlink(const std::string &path, std::string &out, std::string *err = nullptr);
		static std::string volume_root(const std::string &path);
		static unsigned long long disk_free(const std::string &path);
		static std::string type_name(const CpathInfo &info);

		// Round 12: create actions.
		static int make_dir(const std::string &path, bool recursive, bool ok_if_exists,
			std::string *err = nullptr);
		static int touch(const std::string &path, std::string *err = nullptr);
		// Exclusive create: fails when the path already exists (O_EXCL semantics).
		static int create_empty(const std::string &path, std::string *err = nullptr);
		// Unique (not yet existing) path under dir; prefix defaults to "path".
		static int temp_path(const std::string &dir, const std::string &prefix,
			std::string &out, std::string *err = nullptr);

		// Round 13: delete actions.
		static int remove_file(const std::string &path, std::string *err = nullptr);
		static int remove_dir(const std::string &path, std::string *err = nullptr);
		// Recursive delete. Refuses "", ".", "..", volume/UNC roots; depth cap 128;
		// directory reparse points are removed themselves, never followed.
		static int remove_tree(const std::string &path, std::string *err = nullptr);

		// Round 14: modify actions.
		static int rename_path(const std::string &from, const std::string &to,
			bool overwrite, std::string *err = nullptr);
		// kind: 0 = readonly, 1 = hidden (Windows only).
		static int set_attribute(const std::string &path, int kind, bool value,
			std::string *err = nullptr);
		static int set_times(const std::string &path, long long mtime, long long atime,
			std::string *err = nullptr);
		// Create a symbolic link; target_is_dir is auto-detected when possible.
		static int create_symlink(const std::string &target, const std::string &link,
			std::string *err = nullptr);

		// Round 15: recursive find / tree / du / detailed list.
		// Round 16: shared validation for mutating actions.
		// Component <= 255 bytes, total path <= 4096 bytes, empty rejected.
		static int validate_path(const std::string &path, std::string *err = nullptr);

		static int find(const std::string &root_dir, const std::string &pattern,
			bool case_insensitive, std::vector<std::string> &out, std::string *err = nullptr);
		static int tree(const std::string &root_dir, int max_depth,
			std::vector<std::string> &out, std::string *err = nullptr);
		static int du(const std::string &root_dir, unsigned long long &bytes,
			unsigned long long &files, std::string *err = nullptr);
		static int list_detail(const std::string &dir, std::vector<std::string> &out,
			std::string *err = nullptr);
	};

} // namespace n_path
using namespace n_path;

#endif // PATH_FS_H
