#include "uri_codec.h"

#include <stdio.h>
#include <string.h>

namespace n_uri {

	CuriCodec::CuriCodec()
	{
		this->my_init();
	}

	int CuriCodec::my_init(void *p)
	{
		this->name = "CuriCodec";
		this->alias = "uri_codec";
		return 0;
	}

	size_t CuriCodec::my_size()
	{
		return sizeof(CuriCodec);
	}

	bool CuriCodec::is_hex(char c)
	{
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
	}

	int CuriCodec::hex_value(char c)
	{
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	}

	bool CuriCodec::is_unreserved(unsigned char c)
	{
		return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			(c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~';
	}

	bool CuriCodec::is_sub_delim(unsigned char c)
	{
		return c == '!' || c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' ||
			c == '*' || c == '+' || c == ',' || c == ';' || c == '=';
	}

	bool CuriCodec::is_pchar(unsigned char c)
	{
		return is_unreserved(c) || is_sub_delim(c) || c == ':' || c == '@';
	}

	bool CuriCodec::allowed(unsigned char c, UriPart part)
	{
		if (is_unreserved(c)) return true;
		switch (part)
		{
		case UriPart::path:
			return is_sub_delim(c) || c == ':' || c == '@' || c == '/';
		case UriPart::query:
		case UriPart::fragment:
			return is_sub_delim(c) || c == ':' || c == '@' || c == '/' || c == '?';
		case UriPart::userinfo:
			return is_sub_delim(c) || c == ':';
		case UriPart::host:
			// Reg-name plus the delimiters used by IP-literals.  Host
			// validation is tightened by Curi::parse for [IPv6].
			return is_sub_delim(c) || c == ':' || c == '[' || c == ']';
		case UriPart::form:
			return false; // x-www-form-urlencoded keeps only unreserved
		case UriPart::generic:
		default:
			return is_sub_delim(c) || c == ':' || c == '/' || c == '?' ||
				c == '#' || c == '[' || c == ']' || c == '@';
		}
	}

	const char *CuriCodec::part_name(UriPart part)
	{
		switch (part)
		{
		case UriPart::path: return "path";
		case UriPart::query: return "query";
		case UriPart::fragment: return "fragment";
		case UriPart::userinfo: return "userinfo";
		case UriPart::host: return "host";
		case UriPart::form: return "form";
		default: return "generic";
		}
	}

	UriPart CuriCodec::part_from_name(const string &name)
	{
		if (name == "path") return UriPart::path;
		if (name == "query") return UriPart::query;
		if (name == "fragment") return UriPart::fragment;
		if (name == "userinfo") return UriPart::userinfo;
		if (name == "host") return UriPart::host;
		if (name == "form") return UriPart::form;
		return UriPart::generic;
	}

	string CuriCodec::to_hex(unsigned char c)
	{
		static const char *digits = "0123456789ABCDEF";
		char buf[3];
		buf[0] = '%';
		buf[1] = digits[(c >> 4) & 0x0F];
		buf[2] = digits[c & 0x0F];
		return string(buf, 3);
	}

	string CuriCodec::encode(const string &in, UriPart part, bool space_as_plus, bool keep_escapes)
	{
		string out;
		size_t i;

		out.reserve(in.size() + in.size() / 4);
		for (i = 0; i < in.size(); i++)
		{
			unsigned char c = (unsigned char)in[i];

			if (keep_escapes && c == '%' && i + 2 < in.size() &&
				is_hex(in[i + 1]) && is_hex(in[i + 2]))
			{
				out.append(in, i, 3);
				i += 2;
				continue;
			}
			if (allowed(c, part))
			{
				out.push_back((char)c);
				continue;
			}
			if (c == ' ' && space_as_plus && (part == UriPart::query || part == UriPart::form))
			{
				out.push_back('+');
				continue;
			}
			out += to_hex(c);
		}
		return out;
	}

	int CuriCodec::decode(const string &in, string &out, bool plus_as_space, string *err)
	{
		size_t i;

		out.clear();
		out.reserve(in.size());
		for (i = 0; i < in.size(); i++)
		{
			char c = in[i];

			if (c == '%')
			{
				if (i + 2 >= in.size() || !is_hex(in[i + 1]) || !is_hex(in[i + 2]))
				{
					if (err) *err = "malformed percent-escape";
					return -1;
				}
				out.push_back((char)((hex_value(in[i + 1]) << 4) | hex_value(in[i + 2])));
				i += 2;
				continue;
			}
			if (c == '+' && plus_as_space)
			{
				out.push_back(' ');
				continue;
			}
			out.push_back(c);
		}
		return 0;
	}

	int CuriCodec::normalize_percent(string &s, string *err, bool preserve_dot)
	{
		string out;
		size_t i;

		out.reserve(s.size());
		for (i = 0; i < s.size(); i++)
		{
			char c = s[i];

			if (c != '%')
			{
				out.push_back(c);
				continue;
			}
			if (i + 2 >= s.size() || !is_hex(s[i + 1]) || !is_hex(s[i + 2]))
			{
				if (err) *err = "malformed percent-escape";
				return -1;
			}
			unsigned char v = (unsigned char)((hex_value(s[i + 1]) << 4) | hex_value(s[i + 2]));
			if (is_unreserved(v) && !(preserve_dot && v == '.'))
			{
				out.push_back((char)v);
			}
			else
			{
				out += to_hex(v);
			}
			i += 2;
		}
		s.swap(out);
		return 0;
	}

	int CuriCodec::validate(const string &s, UriPart part, string *err)
	{
		size_t i;

		for (i = 0; i < s.size(); i++)
		{
			unsigned char c = (unsigned char)s[i];

			if (c == '%')
			{
				if (i + 2 >= s.size() || !is_hex(s[i + 1]) || !is_hex(s[i + 2]))
				{
					if (err) *err = "malformed percent-escape";
					return -1;
				}
				i += 2;
				continue;
			}
			if (!allowed(c, part))
			{
				char buf[96];
				snprintf(buf, sizeof(buf), "illegal character 0x%02X in %s",
					(unsigned int)c, part_name(part));
				if (err) *err = buf;
				return -1;
			}
		}
		return 0;
	}

	int CuriCodec::split_query(const string &query,
		std::vector<std::pair<string, string> > &out,
		bool decode_values, bool form, string *err)
	{
		size_t start = 0;

		out.clear();
		if (query.empty()) return 0;
		while (start <= query.size())
		{
			size_t amp = query.find('&', start);
			string item = (amp == string::npos) ? query.substr(start) : query.substr(start, amp - start);
			if (!item.empty())
			{
				size_t eq = item.find('=');
				string key = (eq == string::npos) ? item : item.substr(0, eq);
				string value = (eq == string::npos) ? string() : item.substr(eq + 1);
				if (decode_values)
				{
					string dk, dv;
					if (0 != decode(key, dk, form, err)) return -1;
					if (0 != decode(value, dv, form, err)) return -1;
					key.swap(dk);
					value.swap(dv);
				}
				out.push_back(std::make_pair(key, value));
			}
			if (amp == string::npos) break;
			start = amp + 1;
		}
		return 0;
	}

	string CuriCodec::build_query(const std::vector<std::pair<string, string> > &in,
		bool encode_values, bool form)
	{
		string out;
		size_t i;

		for (i = 0; i < in.size(); i++)
		{
			if (i) out.push_back('&');
			if (encode_values)
			{
				out += encode(in[i].first, form ? UriPart::form : UriPart::query, form);
				out.push_back('=');
				out += encode(in[i].second, form ? UriPart::form : UriPart::query, form);
			}
			else
			{
				out += in[i].first;
				out.push_back('=');
				out += in[i].second;
			}
		}
		return out;
	}

} // namespace n_uri
