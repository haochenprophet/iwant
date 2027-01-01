#include "libc_format.h"

#include <cerrno>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace n_libc {

namespace {

static int set_error(int *err_out, int code)
{
	if (err_out != nullptr) *err_out = code;
	return -1;
}

static bool is_flag(char c)
{
	return c == '-' || c == '+' || c == ' ' || c == '#' || c == '0' || c == '\'';
}

static bool parse_digits(const std::string &fmt, size_t &i, size_t limit, size_t &out)
{
	size_t v = 0;
	size_t start = i;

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

static bool has_positional(const std::string &fmt, size_t i, size_t &after)
{
	size_t j = i;
	size_t v = 0;

	if (j >= fmt.size() || fmt[j] < '1' || fmt[j] > '9') return false;
	while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9')
	{
		v = v * 10 + (size_t)(fmt[j] - '0');
		if (v > 1000000u) return false;
		++j;
	}
	if (j < fmt.size() && fmt[j] == '$' && v >= 1)
	{
		after = v - 1;
		return true;
	}
	return false;
}

/* Appends one native-formatted conversion.  Returns 0 on success. */
template <typename T>
static int append_native(const std::string &spec, T value, std::string &out, size_t max_output, int *err_out)
{
	int needed = std::snprintf(nullptr, 0, spec.c_str(), value);

	if (needed < 0) return set_error(err_out, EINVAL);
	if (out.size() + (size_t)needed > max_output) return set_error(err_out, EOVERFLOW);
	if (needed == 0) return 0;
	std::vector<char> buf((size_t)needed + 1);
	int wrote = std::snprintf(&buf[0], buf.size(), spec.c_str(), value);

	if (wrote < 0) return set_error(err_out, EINVAL);
	if (wrote != needed) needed = wrote;
	if (out.size() + (size_t)needed > max_output) return set_error(err_out, EOVERFLOW);
	out.append(&buf[0], (size_t)needed);
	return 0;
}

static bool signed_range(const std::string &len, long long v)
{
	if (len == "hh") return v >= -128 && v <= 127;
	if (len == "h") return v >= -32768 && v <= 32767;
	if (len == "l") return v >= (long long)LONG_MIN && v <= (long long)LONG_MAX;
	if (len == "ll" || len == "j" || len == "z" || len == "t")
		return v >= (long long)LLONG_MIN && v <= (long long)LLONG_MAX;
	return v >= (long long)INT_MIN && v <= (long long)INT_MAX;
}

static bool unsigned_fits(const std::string &len, const LibcValue &v, unsigned long long &out)
{
	unsigned long long u;
	long long s = 0;

	if (v.type == libc_uint) u = v.u;
	else if (v.type == libc_int || v.type == libc_bool)
	{
		s = v.asInt();
		u = (unsigned long long)s;
	}
	else return false;
	if (len == "l") { out = u; return s >= 0 ? u <= (unsigned long long)ULONG_MAX : true; }
	if (len == "ll" || len == "j" || len == "z" || len == "t")
	{
		out = u;
		return s >= 0 ? true : true;
	}
	/* none/hh/h: the argument is passed as unsigned int (hh/h narrow after). */
	if (s < 0) { out = (unsigned long long)(unsigned int)(unsigned long long)s; return true; }
	if (u > (unsigned long long)UINT_MAX) return false;
	out = u;
	return true;
}

static int append_int(const std::string &spec, const std::string &len, bool is_signed,
	const LibcValue &v, std::string &out, size_t max_output, int *err_out)
{
	if (is_signed)
	{
		if (!v.isIntegral() || v.type == libc_handle) return set_error(err_out, EINVAL);
		long long s = v.asInt();
		if (!signed_range(len, s)) return set_error(err_out, ERANGE);
		if (len == "l") return append_native(spec, (long)s, out, max_output, err_out);
		if (len == "ll") return append_native(spec, (long long)s, out, max_output, err_out);
		if (len == "j") return append_native(spec, (intmax_t)s, out, max_output, err_out);
		if (len == "z") return append_native(spec, (long long)s, out, max_output, err_out);
		if (len == "t") return append_native(spec, (ptrdiff_t)s, out, max_output, err_out);
		return append_native(spec, (int)s, out, max_output, err_out);
	}
	unsigned long long u = 0;

	if (!unsigned_fits(len, v, u)) return set_error(err_out, EINVAL);
	if (len == "l") return append_native(spec, (unsigned long)u, out, max_output, err_out);
	if (len == "ll") return append_native(spec, (unsigned long long)u, out, max_output, err_out);
	if (len == "j") return append_native(spec, (uintmax_t)u, out, max_output, err_out);
	if (len == "z") return append_native(spec, (size_t)u, out, max_output, err_out);
	if (len == "t") return append_native(spec, (size_t)u, out, max_output, err_out);
	return append_native(spec, (unsigned int)u, out, max_output, err_out);
}

static bool integral_arg(const LibcValue &v)
{
	return v.type == libc_int || v.type == libc_uint || v.type == libc_bool;
}

} // namespace

int ClibcFormat::format(const std::string &fmt, const std::vector<LibcValue> &args,
	std::string &out, int *err_out, const ClibcFormatOptions &options)
{
	size_t i = 0;
	size_t next_seq = 0;
	bool used_pos = false;
	bool used_seq = false;

	out.clear();
	if (err_out != nullptr) *err_out = 0;
	while (i < fmt.size())
	{
		if (fmt[i] != '%')
		{
			if (out.size() + 1 > options.max_output) return set_error(err_out, EOVERFLOW);
			out.push_back(fmt[i++]);
			continue;
		}
		++i;
		if (i >= fmt.size()) return set_error(err_out, EINVAL);
		if (fmt[i] == '%')
		{
			if (out.size() + 1 > options.max_output) return set_error(err_out, EOVERFLOW);
			out.push_back('%');
			++i;
			continue;
		}

		size_t value_idx = 0;
		bool value_pos = false;
		size_t star_width_idx = 0;
		bool has_star_width = false;
		size_t star_prec_idx = 0;
		bool has_star_prec = false;

		if (has_positional(fmt, i, value_idx))
		{
			value_pos = true;
			used_pos = true;
			i = fmt.find('$', i) + 1;
		}
		std::string flags;
		while (i < fmt.size() && is_flag(fmt[i])) flags.push_back(fmt[i++]);
		std::string width;
		if (i < fmt.size() && fmt[i] == '*')
		{
			++i;
			has_star_width = true;
			size_t after = 0;
			if (has_positional(fmt, i, after))
			{
				used_pos = true;
				star_width_idx = after;
				i = fmt.find('$', i) + 1;
			}
			else
			{
				if (used_pos) return set_error(err_out, EINVAL);
				used_seq = true;
				star_width_idx = next_seq++;
			}
		}
		else if (i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9')
		{
			size_t w = 0;
			size_t j = i;

			if (!parse_digits(fmt, j, options.max_field, w)) return set_error(err_out, EOVERFLOW);
			width = fmt.substr(i, j - i);
			i = j;
		}
		std::string prec;
		bool has_prec = false;
		if (i < fmt.size() && fmt[i] == '.')
		{
			++i;
			has_prec = true;
			if (i < fmt.size() && fmt[i] == '*')
			{
				++i;
				has_star_prec = true;
				size_t after = 0;
				if (has_positional(fmt, i, after))
				{
					if (used_seq) return set_error(err_out, EINVAL);
					used_pos = true;
					star_prec_idx = after;
					i = fmt.find('$', i) + 1;
				}
				else
				{
					if (used_pos) return set_error(err_out, EINVAL);
					used_seq = true;
					star_prec_idx = next_seq++;
				}
			}
			else
			{
				size_t p = 0;
				size_t j = i;

				if (i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9')
				{
					if (!parse_digits(fmt, j, options.max_field, p)) return set_error(err_out, EOVERFLOW);
					prec = fmt.substr(i, j - i);
					i = j;
				}
				else
				{
					prec = "0";
				}
			}
		}
		std::string length;
		if (i < fmt.size() && (fmt[i] == 'h' || fmt[i] == 'l' || fmt[i] == 'j' ||
			fmt[i] == 'z' || fmt[i] == 't' || fmt[i] == 'L'))
		{
			length.push_back(fmt[i++]);
			if (i < fmt.size() && (length == "h" || length == "l") && fmt[i] == length[0])
				length.push_back(fmt[i++]);
		}
		if (i >= fmt.size()) return set_error(err_out, EINVAL);
		char conv = fmt[i++];
		if (value_pos && used_seq) return set_error(err_out, EINVAL);

		/* Resolve * arguments. */
		if (has_star_width)
		{
			if (star_width_idx >= args.size() || !integral_arg(args[star_width_idx]))
				return set_error(err_out, EINVAL);
			long long w = args[star_width_idx].asInt();

			if (w == INT_MIN || w > (long long)options.max_field || w < -(long long)options.max_field)
				return set_error(err_out, EOVERFLOW);
			if (w < 0)
			{
				if (flags.find('-') == std::string::npos) flags.push_back('-');
				w = -w;
			}
			char buf[32];

			std::snprintf(buf, sizeof(buf), "%d", (int)w);
			width = buf;
		}
		if (has_star_prec)
		{
			if (star_prec_idx >= args.size() || !integral_arg(args[star_prec_idx]))
				return set_error(err_out, EINVAL);
			long long p = args[star_prec_idx].asInt();

			if (p > (long long)options.max_field) return set_error(err_out, EOVERFLOW);
			if (p >= 0)
			{
				char buf[32];

				std::snprintf(buf, sizeof(buf), "%lld", p);
				prec = buf;
			}
			else
			{
				has_prec = false;
				prec.clear();
			}
		}
		if (width.size() > 0)
		{
			size_t w = (size_t)std::strtoull(width.c_str(), nullptr, 10);
			if (w > options.max_field) return set_error(err_out, EOVERFLOW);
		}
		if (has_prec && prec.size() > 0)
		{
			size_t p = (size_t)std::strtoull(prec.c_str(), nullptr, 10);
			if (p > options.max_field) return set_error(err_out, EOVERFLOW);
		}

		if (conv == 'n')
		{
			if (!options.allow_percent_n || options.percent_n_counts == nullptr)
				return set_error(err_out, EPERM);
			options.percent_n_counts->push_back((long long)out.size());
			continue;
		}

		/* Resolve the value argument (unless %% handled above). */
		if (!value_pos)
		{
			if (used_pos) return set_error(err_out, EINVAL);
			used_seq = true;
			value_idx = next_seq++;
		}
		if (value_idx >= args.size()) return set_error(err_out, EINVAL);
		const LibcValue &v = args[value_idx];
		std::string spec = "%";

		spec += flags;
		if (width.size() > 0) spec += width;
		if (has_prec)
		{
			spec += ".";
			spec += prec;
		}
		spec += length;
		spec.push_back(conv);

		/* Validate length/conv compatibility. */
		bool ok = true;

		switch (conv)
		{
		case 'd':
		case 'i':
		case 'u':
		case 'o':
		case 'x':
		case 'X':
			if (!(length.empty() || length == "hh" || length == "h" || length == "l" ||
				length == "ll" || length == "j" || length == "z" || length == "t")) ok = false;
			break;
		case 'f':
		case 'F':
		case 'e':
		case 'E':
		case 'g':
		case 'G':
		case 'a':
		case 'A':
			if (!(length.empty() || length == "l" || length == "L")) ok = false;
			break;
		case 'c':
			if (!length.empty()) ok = false;
			break;
		case 's':
			if (!length.empty()) ok = false;
			break;
		case 'p':
			if (!length.empty()) ok = false;
			break;
		default:
			ok = false;
			break;
		}
		if (!ok) return set_error(err_out, EINVAL);

		int rc = 0;

		if (conv == 'd' || conv == 'i')
		{
			rc = append_int(spec, length, true, v, out, options.max_output, err_out);
		}
		else if (conv == 'u' || conv == 'o' || conv == 'x' || conv == 'X')
		{
			rc = append_int(spec, length, false, v, out, options.max_output, err_out);
		}
		else if (conv == 'f' || conv == 'F' || conv == 'e' || conv == 'E' ||
			conv == 'g' || conv == 'G' || conv == 'a' || conv == 'A')
		{
			if (v.type != libc_real) return set_error(err_out, EINVAL);
			if (length == "L") rc = append_native(spec, (long double)v.r, out, options.max_output, err_out);
			else rc = append_native(spec, (double)v.r, out, options.max_output, err_out);
		}
		else if (conv == 'c')
		{
			if (!integral_arg(v)) return set_error(err_out, EINVAL);
			rc = append_native(spec, (int)v.asInt(), out, options.max_output, err_out);
		}
		else if (conv == 's')
		{
			if (!v.isStringLike()) return set_error(err_out, EINVAL);
			std::string s = v.asString();

			rc = append_native(spec, s.c_str(), out, options.max_output, err_out);
			if (rc == 0 && out.size() > options.max_output) rc = set_error(err_out, EOVERFLOW);
		}
		else if (conv == 'p')
		{
			unsigned long long id = 0;

			if (v.type == libc_handle) id = (unsigned long long)v.i;
			else if (integral_arg(v)) id = v.asUInt();
			else return set_error(err_out, EINVAL);
			rc = append_native(spec, (void *)(uintptr_t)id, out, options.max_output, err_out);
		}
		if (rc != 0) return -1;
	}
	if (out.size() > options.max_output) return set_error(err_out, EOVERFLOW);
	return (int)out.size();
}

}
