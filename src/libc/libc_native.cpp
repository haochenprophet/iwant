#include "libc_bindings.h"

#include "cstdio/fclose.h"
#include "cstdio/fopen.h"
#include "cstdio/fwrite.h"
#include "cstdlib/calloc.h"
#include "cstdlib/free.h"
#include "cstdlib/malloc.h"
#include "cstdlib/realloc.h"
#include "math/abs.h"
#include "string/memchr.h"
#include "string/memcmp.h"
#include "string/memcpy.h"
#include "string/memmove.h"
#include "string/memset.h"
#include "string/strcat.h"
#include "string/strchr.h"
#include "string/strcpy.h"
#include "string/strerror.h"
#include "string/strlen.h"
#include "string/strncat.h"
#include "string/strncpy.h"
#include "string/strpbrk.h"
#include "string/strrchr.h"
#include "string/strstr.h"
#include "cstdlib/strtod.h"
#include "cstdlib/strtof.h"
#include "cstdlib/strtol.h"
#include "cstdlib/strtold.h"
#include "cstdlib/strtoll.h"
#include "cstdlib/strtoul.h"
#include "cstdlib/strtoull.h"

#include <cerrno>
#include <climits>
#include <cstdint>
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
	if (n > dst.size() || n > src.size()) { errno = ERANGE; return -1; }
	if (n != 0) Cmemcpy::memcpy_c(dst.data(), src.data(), n);
	dst.resize(n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_memmove(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::vector<unsigned char> src;
	size_t n;

	(void)ctx;
	if (args.size() != 3 || args[0].type != libc_bytes || !args[1].isStringLike()) return -1;
	dst = args[0].b;
	src = args[1].asBytes();
	n = (size_t)args[2].asUInt();
	if (n > dst.size() || n > src.size()) { errno = ERANGE; return -1; }
	if (n != 0) Cmemmove::memmove_c(dst.data(), src.data(), n);
	dst.resize(n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_memset(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	size_t n;
	int c;

	(void)ctx;
	if (args.size() != 3 || args[0].type != libc_bytes) return -1;
	dst = args[0].b;
	c = (int)args[1].asInt();
	n = (size_t)args[2].asUInt();
	if (n > dst.size()) { errno = ERANGE; return -1; }
	if (n != 0) Cmemset::memset_c(dst.data(), c, n);
	dst.resize(n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_memcmp(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> a;
	std::vector<unsigned char> b;
	size_t n;

	(void)ctx;
	if (args.size() != 3 || !args[0].isStringLike() || !args[1].isStringLike()) return -1;
	a = args[0].asBytes();
	b = args[1].asBytes();
	n = (size_t)args[2].asUInt();
	if (n > a.size() || n > b.size()) { errno = ERANGE; return -1; }
	result.value = LibcValue::makeInt(Cmemcmp::memcmp_c(a.empty() ? nullptr : a.data(),
		b.empty() ? nullptr : b.data(), n));
	result.status = 0;
	return 0;
}

static int thunk_memchr(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> a;
	size_t n;
	int c;
	const void *p;

	(void)ctx;
	if (args.size() != 3 || !args[0].isStringLike()) return -1;
	a = args[0].asBytes();
	c = (int)args[1].asInt();
	n = (size_t)args[2].asUInt();
	if (n > a.size()) { errno = ERANGE; return -1; }
	p = Cmemchr::memchr_c(a.empty() ? nullptr : a.data(), c, n);
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)((const unsigned char *)p - a.data()));
	result.status = 0;
	return 0;
}

static int thunk_strcpy(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::string src;

	(void)ctx;
	if (args.size() != 2 || args[0].type != libc_bytes) return -1;
	dst = args[0].b;
	src = args[1].asString();
	if (src.size() + 1 > dst.size()) { errno = ERANGE; return -1; }
	Cstrcpy::strcpy_c((char *)dst.data(), src.c_str());
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_strncpy(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::string src;
	size_t n;

	(void)ctx;
	if (args.size() != 3 || args[0].type != libc_bytes) return -1;
	dst = args[0].b;
	src = args[1].asString();
	n = (size_t)args[2].asUInt();
	if (n > dst.size()) { errno = ERANGE; return -1; }
	if (n != 0) Cstrncpy::strncpy_c((char *)dst.data(), src.c_str(), n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_strcat(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::string src;
	size_t used;

	(void)ctx;
	if (args.size() != 2 || args[0].type != libc_bytes) return -1;
	dst = args[0].b;
	src = args[1].asString();
	used = 0;
	while (used < dst.size() && dst[used] != 0) ++used;
	if (used == dst.size() || used + src.size() + 1 > dst.size()) { errno = ERANGE; return -1; }
	Cstrcat::strcat_c((char *)dst.data(), src.c_str());
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_strncat(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::vector<unsigned char> dst;
	std::string src;
	size_t n;
	size_t used;

	(void)ctx;
	if (args.size() != 3 || args[0].type != libc_bytes) return -1;
	dst = args[0].b;
	src = args[1].asString();
	n = (size_t)args[2].asUInt();
	used = 0;
	while (used < dst.size() && dst[used] != 0) ++used;
	if (used == dst.size() || used + n + 1 > dst.size()) { errno = ERANGE; return -1; }
	Cstrncat::strncat_c((char *)dst.data(), src.c_str(), n);
	result.value = LibcValue::makeBytes(dst);
	result.status = 0;
	return 0;
}

static int thunk_strchr(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *p;

	(void)ctx;
	if (args.size() != 2) return -1;
	s = args[0].asString();
	p = Cstrchr::strchr_c(s.c_str(), (int)args[1].asInt());
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)(p - s.c_str()));
	result.status = 0;
	return 0;
}

static int thunk_strrchr(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *p;

	(void)ctx;
	if (args.size() != 2) return -1;
	s = args[0].asString();
	p = Cstrrchr::strrchr_c(s.c_str(), (int)args[1].asInt());
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)(p - s.c_str()));
	result.status = 0;
	return 0;
}

static int thunk_strstr(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	std::string needle;
	char *p;

	(void)ctx;
	if (args.size() != 2) return -1;
	s = args[0].asString();
	needle = args[1].asString();
	p = Cstrstr::strstr_c(s.c_str(), needle.c_str());
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)(p - s.c_str()));
	result.status = 0;
	return 0;
}

static int thunk_strpbrk(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	std::string accept;
	char *p;

	(void)ctx;
	if (args.size() != 2) return -1;
	s = args[0].asString();
	accept = args[1].asString();
	p = Cstrpbrk::strpbrk_c(s.c_str(), accept.c_str());
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)(p - s.c_str()));
	result.status = 0;
	return 0;
}

static int thunk_strerror(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	char *p;

	(void)ctx;
	if (args.size() != 1) return -1;
	p = Cstrerror::strerror_c((int)args[0].asInt());
	if (p == nullptr) return -1;
	result.value = LibcValue::makeString(std::string(p));
	result.status = 0;
	return 0;
}

/* ---- integer/floating conversions: endptr is reported in result.outputs[0] ---- */
static int finish_endptr(const std::string &s, char *end, int saved_errno, LibcResult &result)
{
	const char *begin = s.c_str();
	const char *finish = begin + s.size();
	long long off = 0;

	/* Some libc/ASan interceptor paths leave endptr untouched or outside the
	   input on EINVAL; never compute an out-of-range offset from it. */
	if (end != nullptr)
	{
		unsigned long long b = (unsigned long long)(uintptr_t)begin;
		unsigned long long e = (unsigned long long)(uintptr_t)finish;
		unsigned long long p = (unsigned long long)(uintptr_t)end;
		if (p >= b && p <= e) off = (long long)(p - b);
	}
	result.err = saved_errno;
	result.err_captured = true;
	result.outputs.clear();
	result.outputs.push_back(LibcValue::makeInt(off));
	result.status = 0;
	return 0;
}

static int thunk_strtol(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;
	int base = 10;
	long v;

	(void)ctx;
	if (args.empty()) return -1;
	s = args[0].asString();
	if (args.size() > 1) base = (int)args[1].asInt();
	if (args.size() > 2) return -1;
	v = (args.size() > 1) ? Cstrtol::strtol_c(s.c_str(), &end, base) : Cstrtol::strtol_c(s.c_str(), &end, 10);
	int saved_errno = errno;
	result.value = LibcValue::makeInt((long long)v);
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtoul(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;
	int base = 10;
	unsigned long v;

	(void)ctx;
	if (args.empty()) return -1;
	s = args[0].asString();
	if (args.size() > 1) base = (int)args[1].asInt();
	if (args.size() > 2) return -1;
	v = (args.size() > 1) ? Cstrtoul::strtoul_c(s.c_str(), &end, base) : Cstrtoul::strtoul_c(s.c_str(), &end, 10);
	int saved_errno = errno;
	result.value = LibcValue::makeUInt((unsigned long long)v);
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtoll(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;
	int base = 10;
	long long v;

	(void)ctx;
	if (args.empty()) return -1;
	s = args[0].asString();
	if (args.size() > 1) base = (int)args[1].asInt();
	if (args.size() > 2) return -1;
	v = (args.size() > 1) ? Cstrtoll::strtoll_c(s.c_str(), &end, base) : Cstrtoll::strtoll_c(s.c_str(), &end, 10);
	int saved_errno = errno;
	result.value = LibcValue::makeInt(v);
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtoull(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;
	int base = 10;
	unsigned long long v;

	(void)ctx;
	if (args.empty()) return -1;
	s = args[0].asString();
	if (args.size() > 1) base = (int)args[1].asInt();
	if (args.size() > 2) return -1;
	v = (args.size() > 1) ? Cstrtoull::strtoull_c(s.c_str(), &end, base) : Cstrtoull::strtoull_c(s.c_str(), &end, 10);
	int saved_errno = errno;
	result.value = LibcValue::makeUInt(v);
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtod(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;

	(void)ctx;
	if (args.size() != 1) return -1;
	s = args[0].asString();
	result.value = LibcValue::makeReal((long double)Cstrtod::strtod_c(s.c_str(), &end));
	int saved_errno = errno;
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtof(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;

	(void)ctx;
	if (args.size() != 1) return -1;
	s = args[0].asString();
	result.value = LibcValue::makeReal((long double)Cstrtof::strtof_c(s.c_str(), &end));
	int saved_errno = errno;
	return finish_endptr(s, end, saved_errno, result);
}

static int thunk_strtold(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string s;
	char *end = nullptr;

	(void)ctx;
	if (args.size() != 1) return -1;
	s = args[0].asString();
	result.value = LibcValue::makeReal(Cstrtold::strtold_c(s.c_str(), &end));
	int saved_errno = errno;
	return finish_endptr(s, end, saved_errno, result);
}

/* ---- resource handles: malloc/free/calloc/realloc/fopen/fclose ---- */
static int thunk_malloc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	void *p;
	size_t n;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 1) return -1;
	n = (size_t)args[0].asUInt();
	p = Cmalloc::malloc_c(n);
	int saved_errno = errno;
	if (p == nullptr)
	{
		result.value = LibcValue::makeHandle(0);
		result.status = 0;
		return 0;
	}
	result.err = saved_errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(ctx->handles->add_memory(p, n, true, "malloc"));
	result.status = 0;
	return 0;
}

static int thunk_calloc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	void *p;
	size_t n;
	size_t sz;
	size_t total;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 2) return -1;
	n = (size_t)args[0].asUInt();
	sz = (size_t)args[1].asUInt();
	if (n != 0 && sz > SIZE_MAX / n) { errno = ENOMEM; return -1; }
	total = n * sz;
	p = Ccalloc::calloc_c(n, sz);
	int saved_errno = errno;
	if (p == nullptr)
	{
		result.value = LibcValue::makeHandle(0);
		result.status = 0;
		return 0;
	}
	result.err = saved_errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(ctx->handles->add_memory(p, total, true, "calloc"));
	result.status = 0;
	return 0;
}

static int thunk_realloc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t old_size = 0;
	void *ptr;
	void *np;
	size_t n;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 2 || args[0].type != libc_handle) return -1;
	ptr = ctx->handles->lookup(args[0].i, libc_handle_memory, &old_size);
	if (ptr == nullptr) { errno = EBADF; return -1; }
	n = (size_t)args[1].asUInt();
	np = Crealloc::realloc_c(ptr, n);
	int saved_errno = errno;

	result.err = saved_errno;
	result.err_captured = true;
	if (n == 0)
	{
		/* C permits realloc(p,0) to free and return NULL; reflect that. */
		if (np == nullptr)
		{
			ctx->handles->remove(args[0].i);
			result.value = LibcValue::makeHandle(0);
			result.status = 0;
			return 0;
		}
		ctx->handles->replace_memory(args[0].i, np, 0);
		result.value = LibcValue::makeHandle(args[0].i);
		result.status = 0;
		return 0;
	}
	if (np == nullptr)
	{
		result.value = LibcValue::makeHandle(args[0].i);
		return -1;
	}
	ctx->handles->replace_memory(args[0].i, np, n);
	result.value = LibcValue::makeHandle(args[0].i);
	result.status = 0;
	return 0;
}

static int thunk_free(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	void *ptr;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 1) return -1;
	if (args[0].type == libc_handle && args[0].i == 0)
	{
		result.value = LibcValue();
		result.status = 0;
		return 0;
	}
	if (args[0].type != libc_handle) return -1;
	ptr = ctx->handles->lookup(args[0].i, libc_handle_memory, nullptr);
	if (ptr == nullptr) { errno = EBADF; return -1; }
	Cfree::free_c(ptr);
	ctx->handles->remove(args[0].i);
	result.value = LibcValue();
	result.status = 0;
	return 0;
}

static int thunk_fopen(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string path;
	std::string mode;
	FILE *f;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 2) return -1;
	path = args[0].asString();
	mode = args[1].asString();
	f = Cfopen::fopen_c(path.c_str(), mode.c_str());
	int saved_errno = errno;
	if (f == nullptr)
	{
		result.value = LibcValue::makeHandle(0);
		result.status = 0;
		return 0;
	}
	result.err = saved_errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(ctx->handles->add_file(f, path, true));
	result.status = 0;
	return 0;
}

static int thunk_fclose(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	if (args.size() != 1 || args[0].type != libc_handle) { errno = EBADF; return -1; }
	f = (FILE *)ctx->handles->lookup(args[0].i, libc_handle_file, nullptr);
	if (f == nullptr) { errno = EBADF; return -1; }
	int rc = Cfclose::fclose_c(f);
	int saved_errno = errno;

	result.err = saved_errno;
	result.err_captured = true;
	ctx->handles->remove(args[0].i);
	result.value = LibcValue::makeInt(rc);
	result.status = (rc == 0) ? 0 : -1;
	return result.status;
}

/* R2 sample printf; R4 replaces it with ClibcFormat's full conversion engine. */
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
		if (args[0].i < (long long)INT_MIN || args[0].i > (long long)INT_MAX)
		{
			errno = ERANGE;
			return -1;
		}
		result.value = LibcValue::makeInt(Cabs::abs_c((int)args[0].i));
		result.status = 0;
		return 0;
	}
	if (args[0].type == libc_real)
	{
		result.value = LibcValue::makeReal(Cabs::abs_c((long double)args[0].r));
		result.status = 0;
		return 0;
	}
	return -1;
}

static const LibcParam params_strlen[] = { { libc_string, libc_arg_in, "s" } };
static const LibcParam params_memcpy[] = {
	{ libc_bytes, libc_arg_inout, "dest" }, { libc_bytes, libc_arg_in, "src" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memset[] = {
	{ libc_bytes, libc_arg_inout, "dest" }, { libc_int, libc_arg_in, "c" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memcmp[] = {
	{ libc_bytes, libc_arg_in, "a" }, { libc_bytes, libc_arg_in, "b" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memchr[] = {
	{ libc_bytes, libc_arg_in, "s" }, { libc_int, libc_arg_in, "c" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_strcpy[] = { { libc_bytes, libc_arg_inout, "dest" }, { libc_string, libc_arg_in, "src" } };
static const LibcParam params_strncpy[] = {
	{ libc_bytes, libc_arg_inout, "dest" }, { libc_string, libc_arg_in, "src" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_strchr[] = { { libc_string, libc_arg_in, "s" }, { libc_int, libc_arg_in, "c" } };
static const LibcParam params_strstr[] = { { libc_string, libc_arg_in, "haystack" }, { libc_string, libc_arg_in, "needle" } };
static const LibcParam params_strerror[] = { { libc_int, libc_arg_in, "errnum" } };
static const LibcParam params_printf[] = { { libc_string, libc_arg_in, "format" } };
static const LibcParam params_abs_int[] = { { libc_int, libc_arg_in, "n" } };
static const LibcParam params_abs_real[] = { { libc_real, libc_arg_in, "x" } };
static const LibcParam params_strtol[] = { { libc_string, libc_arg_in, "s" }, { libc_int, libc_arg_in, "base" } };
static const LibcParam params_strtod[] = { { libc_string, libc_arg_in, "s" } };
static const LibcParam params_malloc[] = { { libc_uint, libc_arg_in, "size" } };
static const LibcParam params_calloc[] = { { libc_uint, libc_arg_in, "count" }, { libc_uint, libc_arg_in, "size" } };
static const LibcParam params_realloc[] = { { libc_handle, libc_arg_in, "ptr" }, { libc_uint, libc_arg_in, "size" } };
static const LibcParam params_free[] = { { libc_handle, libc_arg_in, "ptr" } };
static const LibcParam params_fopen[] = { { libc_string, libc_arg_in, "path" }, { libc_string, libc_arg_in, "mode" } };
static const LibcParam params_fclose[] = { { libc_handle, libc_arg_in, "stream" } };

void libc_register_native(ClibcRegistry &reg)
{
	/* core sample */
	reg.add({ "strlen", "string.h", "string", "string", "length of a C string",
		libc_flag_pure, libc_uint, 1, false, params_strlen, thunk_strlen });
	reg.add({ "memcpy", "string.h", "string", "memory", "copy n bytes into a byte buffer",
		libc_flag_memory, libc_bytes, 3, false, params_memcpy, thunk_memcpy });
	reg.add({ "memmove", "string.h", "string", "memory", "overlap-safe copy of n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_memcpy, thunk_memmove });
	reg.add({ "memset", "string.h", "string", "memory", "fill n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_memset, thunk_memset });
	reg.add({ "memcmp", "string.h", "string", "memory", "compare n bytes",
		libc_flag_pure, libc_int, 3, false, params_memcmp, thunk_memcmp });
	reg.add({ "memchr", "string.h", "string", "memory", "byte offset of first match (-1 if none)",
		libc_flag_pure, libc_int, 3, false, params_memchr, thunk_memchr });
	reg.add({ "strcpy", "string.h", "string", "string", "copy string into byte buffer",
		libc_flag_memory, libc_bytes, 2, false, params_strcpy, thunk_strcpy });
	reg.add({ "strncpy", "string.h", "string", "string", "copy at most n bytes into byte buffer",
		libc_flag_memory, libc_bytes, 3, false, params_strncpy, thunk_strncpy });
	reg.add({ "strcat", "string.h", "string", "string", "append string to byte buffer",
		libc_flag_memory, libc_bytes, 2, false, params_strcpy, thunk_strcat });
	reg.add({ "strncat", "string.h", "string", "string", "append at most n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_strncpy, thunk_strncat });
	reg.add({ "strchr", "string.h", "string", "string", "offset of first c (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strchr, thunk_strchr });
	reg.add({ "strrchr", "string.h", "string", "string", "offset of last c (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strchr, thunk_strrchr });
	reg.add({ "strpbrk", "string.h", "string", "string", "offset of first accept byte (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strstr, thunk_strpbrk });
	reg.add({ "strstr", "string.h", "string", "string", "offset of substring (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strstr, thunk_strstr });
	reg.add({ "strerror", "string.h", "string", "string", "error message for errno",
		libc_flag_pure | libc_flag_locale | libc_flag_stateful, libc_string, 1, false, params_strerror, thunk_strerror });
	reg.add({ "strtol", "stdlib.h", "cstdlib", "stdlib", "parse long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_int, 2, false, params_strtol, thunk_strtol });
	reg.add({ "strtol", "stdlib.h", "cstdlib", "stdlib", "parse long (base 10)",
		libc_flag_pure | libc_flag_out, libc_int, 1, false, params_strtod, thunk_strtol });
	reg.add({ "strtoul", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_uint, 2, false, params_strtol, thunk_strtoul });
	reg.add({ "strtoul", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long (base 10)",
		libc_flag_pure | libc_flag_out, libc_uint, 1, false, params_strtod, thunk_strtoul });
	reg.add({ "strtoll", "stdlib.h", "cstdlib", "stdlib", "parse long long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_int, 2, false, params_strtol, thunk_strtoll });
	reg.add({ "strtoll", "stdlib.h", "cstdlib", "stdlib", "parse long long (base 10)",
		libc_flag_pure | libc_flag_out, libc_int, 1, false, params_strtod, thunk_strtoll });
	reg.add({ "strtoull", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_uint, 2, false, params_strtol, thunk_strtoull });
	reg.add({ "strtoull", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long long (base 10)",
		libc_flag_pure | libc_flag_out, libc_uint, 1, false, params_strtod, thunk_strtoull });
	reg.add({ "strtod", "stdlib.h", "cstdlib", "stdlib", "parse double; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtod });
	reg.add({ "strtof", "stdlib.h", "cstdlib", "stdlib", "parse float; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtof });
	reg.add({ "strtold", "stdlib.h", "cstdlib", "stdlib", "parse long double; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtold });
	reg.add({ "malloc", "stdlib.h", "cstdlib", "stdlib", "allocate a memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 1, false, params_malloc, thunk_malloc });
	reg.add({ "calloc", "stdlib.h", "cstdlib", "stdlib", "allocate zeroed memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 2, false, params_calloc, thunk_calloc });
	reg.add({ "realloc", "stdlib.h", "cstdlib", "stdlib", "resize memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 2, false, params_realloc, thunk_realloc });
	reg.add({ "free", "stdlib.h", "cstdlib", "stdlib", "release memory handle",
		libc_flag_memory, libc_void, 1, false, params_free, thunk_free });
	reg.add({ "fopen", "stdio.h", "cstdio", "stdio", "open a stream handle",
		libc_flag_stdio | libc_flag_resource | libc_flag_fs_read, libc_handle, 2, false, params_fopen, thunk_fopen });
	reg.add({ "fclose", "stdio.h", "cstdio", "stdio", "close a stream handle",
		libc_flag_stdio, libc_int, 1, false, params_fclose, thunk_fclose });
	reg.add({ "printf", "stdio.h", "cstdio", "stdio", "format to stdout (sample engine in R2/R3)",
		libc_flag_stdio | libc_flag_io, libc_int, 1, true, params_printf, thunk_printf });
	reg.add({ "abs", "stdlib.h", "cstdlib", "stdlib", "integer absolute value",
		libc_flag_pure, libc_int, 1, false, params_abs_int, thunk_abs });
	reg.add({ "abs", "math.h", "math", "math", "floating-point absolute value",
		libc_flag_pure, libc_real, 1, false, params_abs_real, thunk_abs });
}

}
