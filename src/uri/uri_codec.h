#ifndef URI_CODEC_H
#define URI_CODEC_H

#include "object/object.h"

#include <string>
#include <utility>
#include <vector>

// Percent-encoding codec for RFC 3986.  A worker class: it has no action table
// and is never registered as a command object.
namespace n_uri {

	enum class UriPart
	{
		generic,
		path,
		query,
		fragment,
		userinfo,
		host,
		form,       // query/form rules: space may be written as '+'
	};

	class CuriCodec : public Object
	{
	public:
		CuriCodec();
		int my_init(void *p = nullptr) override;
		size_t my_size() override;

		static bool is_hex(char c);
		static int hex_value(char c);
		static bool is_unreserved(unsigned char c);
		static bool is_sub_delim(unsigned char c);
		static bool is_pchar(unsigned char c);
		static bool allowed(unsigned char c, UriPart part);
		static const char *part_name(UriPart part);
		static UriPart part_from_name(const string &name);

		// Encode every byte that is not allowed in the requested component.
		// Existing '%' is encoded unless it already starts a valid triplet and
		// keep_escapes is true (used by build/normalize, not by user input).
		static string encode(const string &in, UriPart part = UriPart::path,
			bool space_as_plus = false, bool keep_escapes = false);

		// Decode '%HH'.  Returns -1 on a malformed triplet and leaves out
		// untouched.  plus_as_space applies the HTML form rule only.
		static int decode(const string &in, string &out, bool plus_as_space = false,
			string *err = nullptr);

		// Uppercase every triplet; decode triplets that spell unreserved
		// characters (RFC 3986 section 6.2.2.2).
		static int normalize_percent(string &s, string *err = nullptr,
			bool preserve_dot = false);

		// Validate characters and percent triplets without decoding.
		static int validate(const string &s, UriPart part, string *err = nullptr);

		static int split_query(const string &query,
			std::vector<std::pair<string, string> > &out,
			bool decode_values = true, bool form = false, string *err = nullptr);
		static string build_query(const std::vector<std::pair<string, string> > &in,
			bool encode_values = true, bool form = false);

		static string to_hex(unsigned char c);
	};

} // namespace n_uri
using namespace n_uri;

#endif // URI_CODEC_H
