#ifndef PATH_PARSE_H
#define PATH_PARSE_H

#include "object/object.h"

#include <string>
#include <vector>

// Pure path-string parsing for the path package (round 1 of the path-class loop).
//
// Two flavors are supported explicitly instead of guessing from the host OS:
//   windows: drive ("C:"), UNC ("\\server\share"), extended ("\\?\C:\..."),
//            device ("\\.\pipe\name"), both '\' and '/' are separators
//   posix  : "/" is the only separator, "//" keeps its special double-slash root
//
// The worker never touches the filesystem: normalize/join/split are text
// operations.  Filesystem resolution (realpath/canonical, is_within, ...) lives
// in a separate worker so it can be tested independently.
namespace n_path {

	enum class PathFlavor
	{
		auto_detect = 0,
		windows = 1,
		posix = 2,
	};

	struct CpathParts
	{
		std::string root;        // "C:\\", "\\\\server\\share\\", "\\\\?\\C:\\", "/", "//" or empty
		std::string drive;       // "C:" or empty
		std::string unc_server;  // UNC server name when unc==true
		std::string unc_share;   // UNC share name when unc==true
		std::string dir;         // path minus base, keeps its trailing separator when non-empty
		std::string base;        // last component (may be empty when path ends with a separator)
		std::string ext;         // ".txt" or empty
		std::vector<std::string> comps; // components after the root, without empty/"." entries
		bool absolute;
		bool unc;
		bool extended;
		bool has_drive;

		CpathParts() : absolute(false), unc(false), extended(false), has_drive(false) {}
	};

	class CpathParse : public Object
	{
	public:
		CpathParse();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		// Flavor helpers.
		static PathFlavor detect(const std::string &path);
		static std::string flavor_name(PathFlavor f);
		static char separator(PathFlavor f);
		static bool is_url(const std::string &path);

		// Classification.
		static bool is_absolute(const std::string &path, PathFlavor f = PathFlavor::auto_detect);
		static bool is_relative(const std::string &path, PathFlavor f = PathFlavor::auto_detect);

		// Parsing.
		static bool split(const std::string &path, CpathParts &out,
			PathFlavor f = PathFlavor::auto_detect);
		static std::string root(const std::string &path, PathFlavor f = PathFlavor::auto_detect);
		static std::vector<std::string> components(const std::string &path,
			PathFlavor f = PathFlavor::auto_detect);

		// Separator text conversion (both separators -> one).
		static std::string to_separator(const std::string &path, char sep,
			PathFlavor f = PathFlavor::auto_detect);

		// Lexical siblings of split().
		static std::string dirname(const std::string &path, PathFlavor f = PathFlavor::auto_detect);
		static std::string basename(const std::string &path);
		static std::string ext(const std::string &path);
		static std::string stem(const std::string &path);
		// Lexical transformation (no filesystem access).
		static std::string normalize(const std::string &path,
			PathFlavor f = PathFlavor::auto_detect, bool keep_trailing = false);
		static std::string join(const std::string &base, const std::string &ref,
			PathFlavor f = PathFlavor::auto_detect);
		static std::string relative(const std::string &target, const std::string &base,
			PathFlavor f = PathFlavor::auto_detect);
	};

} // namespace n_path
using namespace n_path;

#endif // PATH_PARSE_H
