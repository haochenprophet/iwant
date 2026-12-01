#include "socket_util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace n_socket {

	static const char net_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

	CnetUtil::CnetUtil()
	{
		this->my_init();
	}

	int CnetUtil::my_init(void *p)
	{
		this->name = "CnetUtil";
		this->alias = "net_util";
		return 0;
	}

	size_t CnetUtil::my_size()
	{
		return sizeof(CnetUtil);
	}

	string CnetUtil::lower(const string &s)
	{
		string out(s);
		size_t i;

		for (i = 0; i < out.size(); i++)
		{
			if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
		}
		return out;
	}

	string CnetUtil::upper(const string &s)
	{
		string out(s);
		size_t i;

		for (i = 0; i < out.size(); i++)
		{
			if (out[i] >= 'a' && out[i] <= 'z') out[i] = (char)(out[i] - 'a' + 'A');
		}
		return out;
	}

	string CnetUtil::trim(const string &s)
	{
		size_t b = 0;
		size_t e = s.size();

		while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) b++;
		while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) e--;
		return s.substr(b, e - b);
	}

	string CnetUtil::rtrim(const string &s)
	{
		size_t e = s.size();

		while (e > 0 && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) e--;
		return s.substr(0, e);
	}

	bool CnetUtil::iequals(const string &a, const string &b)
	{
		if (a.size() != b.size()) return false;
		return lower(a) == lower(b);
	}

	bool CnetUtil::starts_with(const string &s, const string &prefix)
	{
		return s.size() >= prefix.size() && 0 == s.compare(0, prefix.size(), prefix);
	}

	bool CnetUtil::ends_with(const string &s, const string &suffix)
	{
		return s.size() >= suffix.size() &&
			0 == s.compare(s.size() - suffix.size(), suffix.size(), suffix);
	}

	std::vector<string> CnetUtil::split(const string &s, char sep)
	{
		std::vector<string> out;
		size_t start = 0;

		while (start <= s.size())
		{
			size_t at = s.find(sep, start);
			if (at == string::npos)
			{
				out.push_back(s.substr(start));
				break;
			}
			out.push_back(s.substr(start, at - start));
			start = at + 1;
		}
		return out;
	}

	std::vector<string> CnetUtil::split_ws(const string &s)
	{
		std::vector<string> out;
		size_t i = 0;

		while (i < s.size())
		{
			while (i < s.size() && isspace((unsigned char)s[i])) i++;
			size_t start = i;
			while (i < s.size() && !isspace((unsigned char)s[i])) i++;
			if (i > start) out.push_back(s.substr(start, i - start));
		}
		return out;
	}

	string CnetUtil::join(const std::vector<string> &items, const string &sep)
	{
		string out;
		size_t i;

		for (i = 0; i < items.size(); i++)
		{
			if (i) out += sep;
			out += items[i];
		}
		return out;
	}

	string CnetUtil::base64_encode(const string &in)
	{
		string out;
		size_t i;

		out.reserve(((in.size() + 2) / 3) * 4);
		for (i = 0; i + 2 < in.size(); i += 3)
		{
			unsigned int v = ((unsigned char)in[i] << 16) |
				((unsigned char)in[i + 1] << 8) | (unsigned char)in[i + 2];
			out.push_back(net_b64[(v >> 18) & 0x3F]);
			out.push_back(net_b64[(v >> 12) & 0x3F]);
			out.push_back(net_b64[(v >> 6) & 0x3F]);
			out.push_back(net_b64[v & 0x3F]);
		}
		if (i < in.size())
		{
			unsigned int v = ((unsigned char)in[i] << 16);
			if (i + 1 < in.size()) v |= ((unsigned char)in[i + 1] << 8);
			out.push_back(net_b64[(v >> 18) & 0x3F]);
			out.push_back(net_b64[(v >> 12) & 0x3F]);
			out.push_back(i + 1 < in.size() ? net_b64[(v >> 6) & 0x3F] : '=');
			out.push_back('=');
		}
		return out;
	}

	int CnetUtil::base64_decode(const string &in, string &out, string *err)
	{
		int table[256];
		unsigned int acc = 0;
		int bits = 0;
		size_t i;

		memset(table, -1, sizeof(table));
		for (i = 0; i < 64; i++) table[(unsigned char)net_b64[i]] = (int)i;
		out.clear();
		for (i = 0; i < in.size(); i++)
		{
			unsigned char c = (unsigned char)in[i];
			if (c == '=') break;
			if (c == ' ' || c == '\r' || c == '\n' || c == '\t') continue;
			if (table[c] < 0)
			{
				if (err) *err = "invalid base64 character";
				return -1;
			}
			acc = (acc << 6) | (unsigned int)table[c];
			bits += 6;
			if (bits >= 8)
			{
				bits -= 8;
				out.push_back((char)((acc >> bits) & 0xFF));
			}
		}
		return 0;
	}

	string CnetUtil::url_decode_plus(const string &in)
	{
		string out;

		out.reserve(in.size());
		for (size_t i = 0; i < in.size(); i++)
		{
			if (in[i] == '+')
			{
				out.push_back(' ');
			}
			else if (in[i] == '%' && i + 2 < in.size() &&
				isxdigit((unsigned char)in[i + 1]) && isxdigit((unsigned char)in[i + 2]))
			{
				int hi = isdigit((unsigned char)in[i + 1]) ? in[i + 1] - '0' :
					(tolower((unsigned char)in[i + 1]) - 'a' + 10);
				int lo = isdigit((unsigned char)in[i + 2]) ? in[i + 2] - '0' :
					(tolower((unsigned char)in[i + 2]) - 'a' + 10);
				out.push_back((char)((hi << 4) | lo));
				i += 2;
			}
			else
			{
				out.push_back(in[i]);
			}
		}
		return out;
	}

	bool CnetUtil::parse_int(const string &s, long long *out, long long min_value,
		long long max_value)
	{
		char *end = nullptr;
		long long v;

		if (!out || s.empty()) return false;
		v = strtoll(s.c_str(), &end, 10);
		if (!end || *end != '\0') return false;
		if (v < min_value || v > max_value) return false;
		*out = v;
		return true;
	}

	string CnetUtil::int_to_string(long long value)
	{
		char buf[32];
		snprintf(buf, sizeof(buf), "%lld", value);
		return string(buf);
	}

	string CnetUtil::random_token(size_t bytes)
	{
		static unsigned int counter = 0;
		static int seeded = 0;
		string out;
		size_t i;

		if (!seeded)
		{
			unsigned int seed = (unsigned int)time(nullptr) ^ (unsigned int)(size_t)&counter;
			srand(seed);
			seeded = 1;
		}
		for (i = 0; i < bytes; i++)
		{
			unsigned int v = (unsigned int)(rand() ^ (counter++ * 2654435761u));
			char buf[3];
			snprintf(buf, sizeof(buf), "%02x", v & 0xFF);
			out += buf;
		}
		return out;
	}

} // namespace n_socket
