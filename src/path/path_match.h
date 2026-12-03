#ifndef PATH_MATCH_H
#define PATH_MATCH_H

#include "object/object.h"

#include <string>
#include <vector>

// Glob matching worker for the path package (round 8).
//
// match():      '*' and '?' on one string (no separator semantics), like fnmatch.
// match_path(): component-aware matching; a "**" component spans zero or more
//               whole components ("src/**/*.cpp"), a '**' inside a component is
//               treated as a normal '*' run.
// has_extension(): comma / semicolon / space separated extension set (.txt,.md).
namespace n_path {

	class CpathMatch : public Object
	{
	public:
		CpathMatch();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		static bool match(const std::string &pattern, const std::string &text,
			bool case_insensitive = false);
		static bool match_path(const std::string &pattern, const std::string &path,
			bool windows = false, bool case_insensitive = false);
		static bool has_extension(const std::string &path, const std::string &extensions);
		static std::vector<std::string> filter(const std::vector<std::string> &paths,
			const std::string &pattern, bool windows = false, bool case_insensitive = false);
	};

} // namespace n_path
using namespace n_path;

#endif // PATH_MATCH_H
