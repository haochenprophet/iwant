#ifndef URI_QUERY_H
#define URI_QUERY_H

#include "object/object.h"
#include "uri_codec.h"

#include <string>
#include <utility>
#include <vector>

// Query-string worker: parses and builds application/x-www-form-urlencoded
// pairs while leaving the RFC 3986 URI parser scheme-agnostic.
namespace n_uri {

	class CuriQuery : public Object
	{
	public:
		using Object::get; // keep the base virtual visible
		CuriQuery();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int parse(const string &query, std::vector<std::pair<string, string> > &out,
			bool form = false, string *err = nullptr);
		int get(const string &query, const string &key, std::vector<string> &values,
			bool form = false, string *err = nullptr);
		int set(const string &query, const string &key, const string &value, string &out,
			bool form = false);
		int remove(const string &query, const string &key, string &out, bool form = false);
	};

} // namespace n_uri
using namespace n_uri;

#endif // URI_QUERY_H
