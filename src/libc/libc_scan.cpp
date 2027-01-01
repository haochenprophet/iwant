#include "libc_scan.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace n_libc {

namespace {

static int scan_error(int *err_out, int code)
{
	if (err_out != nullptr) *err_out = code;
	return -1;
}

static void skip_ws(const std::string &in, size_t &pos)
{
	while (pos < in.size() && std::isspace((unsigned char)in[pos])) ++pos;
}

static bool parse_uint_field(const std::string &fmt, size_t &i, size_t limit, size_t &out)
{
	size_t start = i;
	size_t v = 0;

	while (i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9')
	{
		unsigned int d = (unsigned int)(fmt[i] - '0');

		if (v > (limit - d) / 10) return false;
		v = v * 10 + d;
		++i;
	}
	if (i == start) return false;
	out = v;
	return true;
}

static bool in_int_range(unsigned long long v, bool neg, const std::string &len)
{
	if (len == "hh") return neg ? v <= 128 : v <= 127;
	if (len == "h") return neg ? v <= 32768 : v <= 32767;
	if (len == "l") return true;
	if (len == "ll" || len == "j" || len == "z" || len == "t") return true;
	return neg ? v <= 2147483648ULL : v <= 2147483647ULL;
}

static bool in_uint_range(unsigned long long v, const std::string &len)
{
	if (len == "hh") return v <= 255;
	if (len == "h") return v <= 65535;
	if (len == "l") return v <= (unsigned long long)ULONG_MAX;
	if (len == "ll" || len == "j" || len == "z" || len == "t") return true;
	return v <= 4294967295ULL;
}

} // namespace

int ClibcScan::scan(const std::string &input, const std::string &format,
	ClibcScanResult &result, int *err_out, const ClibcScanOptions &options)
{
	size_t i = 0;
	size_t pos = 0;
	bool input_failure = false;

	result = ClibcScanResult();
	if (err_out != nullptr) *err_out = 0;
	while (i < format.size())
	{
		if (std::isspace((unsigned char)format[i]))
		{
			while (i < format.size() && std::isspace((unsigned char)format[i])) ++i;
			skip_ws(input, pos);
			continue;
		}
		if (format[i] != '%')
		{
			if (pos >= input.size()) { input_failure = true; break; }
			if (input[pos] != format[i]) break;
			++pos;
			++i;
			continue;
		}
		++i;
		if (i >= format.size()) return scan_error(err_out, EINVAL);
		if (format[i] == '%')
		{
			if (pos >= input.size()) { input_failure = true; break; }
			if (input[pos] != '%') break;
			++pos;
			++i;
			continue;
		}
		bool suppress = false;
		if (format[i] == '*') { suppress = true; ++i; }
		size_t width = 0;
		bool has_width = false;
		if (i < format.size() && format[i] >= '0' && format[i] <= '9')
		{
			size_t j = i;

			if (!parse_uint_field(format, j, options.max_width, width)) return scan_error(err_out, EOVERFLOW);
			has_width = true;
			i = j;
		}
		std::string length;
		if (i < format.size() && (format[i] == 'h' || format[i] == 'l' || format[i] == 'j' ||
			format[i] == 'z' || format[i] == 't' || format[i] == 'L'))
		{
			length.push_back(format[i++]);
			if (i < format.size() && (length == "h" || length == "l") && format[i] == length[0])
				length.push_back(format[i++]);
		}
		if (i >= format.size()) return scan_error(err_out, EINVAL);
		char conv = format[i++];

		if (conv == 'n')
		{
			if (suppress) return scan_error(err_out, EINVAL);
			result.counts.push_back((long long)pos);
			continue;
		}
		bool no_ws = (conv == 'c' || conv == '[');
		if (!no_ws) skip_ws(input, pos);
		if (pos >= input.size()) { input_failure = true; break; }

		/* Suppression is implemented by scanning into a scratch value and
		   discarding it; this keeps the native %n argument alignment simple. */
		std::string spec = "%";
		size_t field = has_width ? width : 0;
		if (has_width)
		{
			char wb[32];

			std::snprintf(wb, sizeof(wb), "%zu", width);
			spec += wb;
		}

		if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X')
		{
			bool signed_conv = (conv == 'd' || conv == 'i');
			std::string ispec = spec + (signed_conv ? "ll" : "ll");
			char cbuf[2] = { conv, 0 };
			ispec += cbuf;
			ispec += "%n";
			if (signed_conv)
			{
				long long v = 0;
				int used = -1;
				int rc = std::sscanf(input.c_str() + pos, ispec.c_str(), &v, &used);

				if (used <= 0 || rc != 1)
				{
					if (rc == EOF || pos >= input.size()) input_failure = true;
					break;
				}
				unsigned long long mag = v < 0 ? (unsigned long long)(-(v + 1)) + 1ULL : (unsigned long long)v;
				if (!in_int_range(mag, v < 0, length))
				{
					errno = ERANGE;
					return scan_error(err_out, ERANGE);
				}
				pos += (size_t)used;
				if (!suppress)
				{
					result.values.push_back(LibcValue::makeInt(v));
					++result.assigned;
				}
			}
			else
			{
				unsigned long long v = 0;
				int used = -1;
				int rc = std::sscanf(input.c_str() + pos, ispec.c_str(), &v, &used);

				if (used <= 0 || rc != 1)
				{
					if (rc == EOF || pos >= input.size()) input_failure = true;
					break;
				}
				if (!in_uint_range(v, length))
				{
					errno = ERANGE;
					return scan_error(err_out, ERANGE);
				}
				pos += (size_t)used;
				if (!suppress)
				{
					result.values.push_back(LibcValue::makeUInt(v));
					++result.assigned;
				}
			}
			continue;
		}
		if (conv == 'f' || conv == 'F' || conv == 'e' || conv == 'E' || conv == 'g' ||
			conv == 'G' || conv == 'a' || conv == 'A')
		{
			char cbuf[2] = { conv, 0 };
			std::string ispec = spec;
			int used = -1;

			if (length == "L")
			{
				long double v = 0;
				ispec += "L";
				ispec += cbuf;
				ispec += "%n";
				int rc = std::sscanf(input.c_str() + pos, ispec.c_str(), &v, &used);

				if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
				pos += (size_t)used;
				if (!suppress) { result.values.push_back(LibcValue::makeReal(v)); ++result.assigned; }
			}
			else if (length == "l")
			{
				double v = 0;
				ispec += "l";
				ispec += cbuf;
				ispec += "%n";
				int rc = std::sscanf(input.c_str() + pos, ispec.c_str(), &v, &used);

				if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
				pos += (size_t)used;
				if (!suppress) { result.values.push_back(LibcValue::makeReal((long double)v)); ++result.assigned; }
			}
			else
			{
				float v = 0;
				ispec += cbuf;
				ispec += "%n";
				int rc = std::sscanf(input.c_str() + pos, ispec.c_str(), &v, &used);

				if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
				pos += (size_t)used;
				if (!suppress) { result.values.push_back(LibcValue::makeReal((long double)v)); ++result.assigned; }
			}
			continue;
		}
		if (conv == 'c')
		{
			size_t w = has_width ? width : 1;
			if (w == 0 || w > options.max_string) return scan_error(err_out, EOVERFLOW);
			char wb[32];
			std::vector<char> buf(w + 1, 0);
			int used = -1;

			std::snprintf(wb, sizeof(wb), "%zu", w);
			spec = "%";
			spec += wb;
			spec += "c%n";
			int rc = std::sscanf(input.c_str() + pos, spec.c_str(), &buf[0], &used);

			if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
			pos += (size_t)used;
			if (!suppress)
			{
				result.values.push_back(LibcValue::makeString(std::string(&buf[0], (size_t)used)));
				++result.assigned;
			}
			continue;
		}
		if (conv == 's')
		{
			size_t w = has_width ? width : options.max_string;
			if (w == 0 || w > options.max_string) return scan_error(err_out, EOVERFLOW);
			char wb[32];
			std::vector<char> buf(w + 1, 0);
			int used = -1;

			std::snprintf(wb, sizeof(wb), "%zu", w);
			spec = "%";
			spec += wb;
			spec += "s%n";
			int rc = std::sscanf(input.c_str() + pos, spec.c_str(), &buf[0], &used);

			if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
			pos += (size_t)used;
			if (!suppress)
			{
				result.values.push_back(LibcValue::makeString(std::string(&buf[0], (size_t)used)));
				++result.assigned;
			}
			continue;
		}
		if (conv == '[')
		{
			std::string scan_set;
			bool negate = false;

			if (i < format.size() && format[i] == '^') { negate = true; ++i; }
			if (i >= format.size()) return scan_error(err_out, EINVAL);
			if (format[i] == ']') { scan_set.push_back(']'); ++i; }
			while (i < format.size() && format[i] != ']') scan_set.push_back(format[i++]);
			if (i >= format.size()) return scan_error(err_out, EINVAL);
			++i;//skip closing ]
			if (scan_set.empty()) return scan_error(err_out, EINVAL);
			size_t w = has_width ? width : options.max_string;
			if (w == 0 || w > options.max_string) return scan_error(err_out, EOVERFLOW);
			char wb[32];
			std::vector<char> buf(w + 1, 0);
			int used = -1;

			std::snprintf(wb, sizeof(wb), "%zu", w);
			spec = "%";
			spec += wb;
			spec += "[";
			if (negate) spec += "^";
			spec += scan_set;
			spec += "]%n";
			int rc = std::sscanf(input.c_str() + pos, spec.c_str(), &buf[0], &used);

			if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
			pos += (size_t)used;
			if (!suppress)
			{
				result.values.push_back(LibcValue::makeString(std::string(&buf[0], (size_t)used)));
				++result.assigned;
			}
			continue;
		}
		if (conv == 'p')
		{
			void *v = nullptr;
			int used = -1;

			spec += "p%n";
			int rc = std::sscanf(input.c_str() + pos, spec.c_str(), &v, &used);

			if (used <= 0 || rc != 1) { if (rc == EOF) input_failure = true; break; }
			pos += (size_t)used;
			if (!suppress)
			{
				result.values.push_back(LibcValue::makeUInt((unsigned long long)(uintptr_t)v));
				++result.assigned;
			}
			continue;
		}
		(void)field;
		return scan_error(err_out, EINVAL);
	}
	result.consumed = pos;
	result.eof = input_failure;
	result.matched = !input_failure;
	return result.assigned;
}

}
