#ifndef URI_H
#define URI_H

#include "object/object.h"
#include "uri_action.h"

#include <string>
#include <vector>

// RFC 3986 generic syntax:
//
//   foo://user:pass@example.com:8042/over/there?name=ferret#nose
//        \__/   \__/ \_________/ \__/\_________/ \_________/ \__/
//         |      |       |        |      |          |        |
//      scheme userinfo host     port   path       query   fragment
//
// The parser stores raw (still percent-encoded) component text.  Decoding is
// an explicit operation (UriCodec::decode) so that recomposition and
// normalization never lose the original spelling.
namespace n_uri {

	class Curi : public Object
	{
	public:
		string s_uri;          // original text; build() refreshes it after edits
		string scheme;
		string userinfo;
		string host;           // "[::1]" keeps the brackets; host_name() strips them
		string port;
		string path;
		string query;
		string fragment;

		// RFC 3986 section 5.3: an empty component ("?") and an undefined
		// component (no "?") are different.  The flags preserve that.
		bool has_scheme;
		bool has_authority;
		bool has_userinfo;
		bool has_port;
		bool has_query;
		bool has_fragment;

		bool valid;            // false when a character violates the ABNF
		string error;          // first violation, in English, stable text

	public:
		Curi();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		int clear_all();
		int parse(const string &text);
		int parse(const char *text);
		string authority() const;
		string build() const;
		string host_name() const;          // IPv6 literal without brackets
		int default_port() const;          // scheme default or 0
		bool is_absolute() const;          // scheme present
		bool same_origin(const Curi &other) const;
		int normalize();
		int resolve(const Curi &base, const Curi &ref, Curi &out) const;

		static bool is_scheme(const string &s);
		static string remove_dot_segments(const string &path);
		static string merge_paths(const Curi &base, const string &ref_path);

		// Command object actions.
		int do_parse(void *p = nullptr);
		int do_build(void *p = nullptr);
		int do_resolve(void *p = nullptr);
		int do_normalize(void *p = nullptr);
		int do_encode(void *p = nullptr);
		int do_decode(void *p = nullptr);
		int do_query(void *p = nullptr);
		int do_valid(void *p = nullptr);
		int do_help(void *p = nullptr);

		int set_action_parameter(int argc, char *argv[]) override;
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;

	public:
		// CLI parameter slots (argv[2] is always the primary parameter).
		string s_text;
		string s_base;
		string s_ref;
		string s_key;
		string s_part;
		string s_out_scheme;
		string s_out_userinfo;
		string s_out_host;
		string s_out_port;
		string s_out_path;
		string s_out_query;
		string s_out_fragment;
		int form;
		int print_help;
		int q_set;      // --query was present, even when empty
		int f_set;      // --fragment was present, even when empty
	};

} // namespace n_uri
using namespace n_uri;

#endif // URI_H
