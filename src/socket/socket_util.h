#ifndef SOCKET_UTIL_H
#define SOCKET_UTIL_H

#include "object/object.h"

#include <string>
#include <vector>

// Small protocol helpers shared by http, ftp and smtp.  No sockets, no actions.
namespace n_socket {

	class CnetUtil : public Object
	{
	public:
		CnetUtil();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		static string lower(const string &s);
		static string upper(const string &s);
		static string trim(const string &s);
		static string rtrim(const string &s);
		static bool iequals(const string &a, const string &b);
		static bool starts_with(const string &s, const string &prefix);
		static bool ends_with(const string &s, const string &suffix);
		static std::vector<string> split(const string &s, char sep);
		static std::vector<string> split_ws(const string &s);
		static string join(const std::vector<string> &items, const string &sep);
		static string base64_encode(const string &in);
		static int base64_decode(const string &in, string &out, string *err = nullptr);
		static string url_decode_plus(const string &in);
		static bool parse_int(const string &s, long long *out, long long min_value,
			long long max_value);
		static string int_to_string(long long value);
		static string random_token(size_t bytes);
	};

} // namespace n_socket
using namespace n_socket;

#endif // SOCKET_UTIL_H
