#include "libc_bindings.h"

#include "cstdio/fwrite.h"
#include "math/abs.h"
#include "string/memcpy.h"
#include "string/strlen.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

namespace n_libc {

static int thunk_strlen(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;

	(void)ctx;
	if (args.size() != 1 || !args[0].isStringLike()) return -1;
	s = args[0].asString();
	result.value = LibcValue::makeUInt(Cstrlen::strlen_c(s.c_str()));
	result.status = 0;
	return 0;
}

static int thunk_memcpy(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::vector<unsigned char> src;
	size_t n;

	(void)ctx;
	if (args.size() != 3 || args[0].type != libc_bytes || !args[1].isStringLike()) return -1;
	if (!args[2].isIntegral()) return -1;
	dst = args[0].b;
	src = args[1].asBytes();
	n = (size_t)args[2].asUInt();
	if (n > dst.size() || n > src.size()) return -1;
	Cmemcpy::memcpy_c(dst.data(), src.data(), n);
	dst.resize(n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

//R2 keeps the sample printf path; R4 replaces it with ClibcFormat's full
//conversion engine (%d/%i/%u/%ld/%lld/%f/%g/%e/%s/%c/%%).
static int format_printf_sample(const std::string &fmt, const std::vector<LibcValue> &args,
	size_t first, std::string &out)
{
	size_t arg = first;

	for (size_t i = 0; i < fmt.size(); ++i)
	{
		if (fmt[i] != '%') { out.push_back(fmt[i]); continue; }
		if (i + 1 < fmt.size() && fmt[i + 1] == '%') { out.push_back('%'); ++i; continue; }

		size_t start = i;
		size_t j = i + 1;
		while (j < fmt.size() && std::strchr("#0- +'I", fmt[j])) ++j;
		if (j < fmt.size() && fmt[j] == '*') return -1;
		while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9') ++j;
		if (j < fmt.size() && fmt[j] == '.')
		{
			++j;
			while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9') ++j;
		}
		std::string length;
		if (j + 1 < fmt.size() && (fmt[j] == 'l' || fmt[j] == 'h'))
		{
			length.push_back(fmt[j]);
			++j;
			if (j < fmt.size() && fmt[j] == length[0]) { length.push_back(fmt[j]); ++j; }
		}
		if (j >= fmt.size() || arg >= args.size()) return -1;

		char conv = fmt[j];
		std::string spec = fmt.substr(start, j - start + 1);
		char buf[512];
		int n = -1;
		const LibcValue &v = args[arg];

		if (conv == 'd' || conv == 'i')
		{
			if (length == "ll") n = std::snprintf(buf, sizeof buf, spec.c_str(), v.asInt());
			else if (length == "l") n = std::snprintf(buf, sizeof buf, spec.c_str(), (long)v.asInt());
			else n = std::snprintf(buf, sizeof buf, spec.c_str(), (int)v.asInt());
		}
		else if (conv == 'u')
		{
			if (length == "ll") n = std::snprintf(buf, sizeof buf, spec.c_str(), v.asUInt());
			else if (length == "l") n = std::snprintf(buf, sizeof buf, spec.c_str(), (unsigned long)v.asUInt());
			else n = std::snprintf(buf, sizeof buf, spec.c_str(), (unsigned)v.asUInt());
		}
		else if (conv == 'f' || conv == 'g' || conv == 'e' || conv == 'E')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), (double)v.asReal());
		}
		else if (conv == 's')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), v.asString().c_str());
		}
		else if (conv == 'c')
		{
			n = std::snprintf(buf, sizeof buf, spec.c_str(), (int)v.asInt());
		}
		else
		{
			return -1;
		}
		if (n < 0) return -1;
		if ((size_t)n >= sizeof buf) n = (int)sizeof buf - 1;
		out.append(buf, (size_t)n);
		++arg;
		i = j;
	}
	return (int)out.size();
}

static int thunk_printf(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string out;
	int n;

	(void)ctx;
	if (args.empty() || args[0].type != libc_string) return -1;
	n = format_printf_sample(args[0].s, args, 1, out);
	if (n < 0) return -1;
	//Route the final byte stream through the cstdio wrapper, not raw printf.
	Cfwrite::fwrite_c(out.data(), 1, out.size(), stdout);
	result.output = out;
	result.value = LibcValue::makeInt(n);
	result.status = 0;
	return 0;
}

static int thunk_abs(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	if (args.size() != 1) return -1;
	if (args[0].type == libc_int)
	{
		result.value = LibcValue::makeInt(Cabs::abs_c((int)args[0].i));
		result.status = 0;
		return 0;
	}
	if (args[0].type == libc_real)
	{
		result.value = LibcValue::makeReal(Cabs::abs_c((double)args[0].r));
		result.status = 0;
		return 0;
	}
	return -1;
}

static const LibcParam params_strlen[] = {
	{ libc_string, libc_arg_in, "s" }
};
static const LibcParam params_memcpy[] = {
	{ libc_bytes, libc_arg_inout, "dest" },
	{ libc_bytes, libc_arg_in, "src" },
	{ libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_printf[] = {
	{ libc_string, libc_arg_in, "format" }
};
static const LibcParam params_abs_int[] = {
	{ libc_int, libc_arg_in, "n" }
};
static const LibcParam params_abs_real[] = {
	{ libc_real, libc_arg_in, "x" }
};

void libc_register_native(ClibcRegistry &reg)
{
	reg.add({ "strlen", "string.h", "string", "string", "length of a C string",
		libc_flag_pure, libc_uint, 1, false, params_strlen, thunk_strlen });
	reg.add({ "memcpy", "string.h", "string", "memory", "copy n bytes into a byte buffer",
		libc_flag_memory, libc_bytes, 3, false, params_memcpy, thunk_memcpy });
	reg.add({ "printf", "stdio.h", "cstdio", "stdio", "format to stdout (sample engine in R2)",
		libc_flag_stdio | libc_flag_io, libc_int, 1, true, params_printf, thunk_printf });
	reg.add({ "abs", "stdlib.h", "cstdlib", "stdlib", "integer absolute value",
		libc_flag_pure, libc_int, 1, false, params_abs_int, thunk_abs });
	reg.add({ "abs", "math.h", "math", "math", "floating-point absolute value",
		libc_flag_pure, libc_real, 1, false, params_abs_real, thunk_abs });
}

}
