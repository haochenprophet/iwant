#include "libc_bindings.h"
#include "libc_format.h"

#include "ctime/ctime.h"
#include "ctime/localtime.h"
#include "ctime/strftime.h"
#include "ctime/time.h"
#include "cstdio/clearerr.h"
#include "cstdio/fclose.h"
#include "cstdio/feof.h"
#include "cstdio/ferror.h"
#include "cstdio/fflush.h"
#include "cstdio/fgetc.h"
#include "cstdio/fgets.h"
#include "cstdio/fileno.h"
#include "cstdio/fopen.h"
#include "cstdio/fprintf.h"
#include "cstdio/fputc.h"
#include "cstdio/fputs.h"
#include "cstdio/fread.h"
#include "cstdio/fseek.h"
#include "cstdio/ftell.h"
#include "cstdio/fwrite.h"
#include "cstdio/remove.h"
#include "cstdio/rename.h"
#include "cstdio/rewind.h"
#include "cstdio/tmpfile.h"
#include "cstdio/ungetc.h"
#include "cstdlib/getenv.h"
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
#include <string>
#include <vector>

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

/* R4: printf family uses ClibcFormat's typed engine (no C varargs, no truncation). */
static int thunk_printf(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string out;
	int err = 0;
	int n;
	size_t wrote;

	(void)ctx;
	if (args.empty() || args[0].type != libc_string) return -1;
	std::vector<LibcValue> rest(args.begin() + 1, args.end());
	n = ClibcFormat::format(args[0].s, rest, out, &err);
	if (n < 0) { errno = err; return -1; }
	if (out.size() != (size_t)n) { errno = EIO; return -1; }
	wrote = Cfwrite::fwrite_c(out.data(), 1, out.size(), stdout);
	if (out.size() != 0 && wrote != out.size()) { errno = EIO; return -1; }
	result.output = out;
	result.value = LibcValue::makeInt((long long)n);
	result.err = 0;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_format_string(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string out;
	int err = 0;
	int n;

	(void)ctx;
	if (args.empty() || args[0].type != libc_string) return -1;
	std::vector<LibcValue> rest(args.begin() + 1, args.end());
	n = ClibcFormat::format(args[0].s, rest, out, &err);
	if (n < 0) { errno = err; return -1; }
	result.value = LibcValue::makeString(out);
	result.err = 0;
	result.err_captured = true;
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

/* ---- R5: FILE handle I/O, memory handle overloads, env/time ---- */
static FILE *libc_file(LibcContext *ctx, const LibcValue &v)
{
	if (ctx == nullptr || ctx->handles == nullptr || v.type != libc_handle) return nullptr;
	return (FILE *)ctx->handles->lookup(v.i, libc_handle_file, nullptr);
}

static unsigned char *libc_mem(LibcContext *ctx, const LibcValue &v, size_t *size_out)
{
	if (ctx == nullptr || ctx->handles == nullptr || v.type != libc_handle) return nullptr;
	return (unsigned char *)ctx->handles->lookup(v.i, libc_handle_memory, size_out);
}

static bool libc_data(const LibcValue &v, LibcContext *ctx, const unsigned char *&ptr, size_t &len,
	std::vector<unsigned char> &owner)
{
	if (v.isStringLike())
	{
		owner = v.asBytes();
		ptr = owner.empty() ? nullptr : owner.data();
		len = owner.size();
		return true;
	}
	if (v.type == libc_handle && ctx != nullptr && ctx->handles != nullptr)
	{
		ptr = (const unsigned char *)ctx->handles->lookup(v.i, libc_handle_memory, &len);
		return ptr != nullptr;
	}
	return false;
}

static int thunk_memcpy_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t dsz = 0;
	unsigned char *dst;
	std::vector<unsigned char> owner;
	const unsigned char *src;
	size_t slen = 0;
	size_t n;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	dst = libc_mem(ctx, args[0], &dsz);
	if (dst == nullptr) { errno = EBADF; return -1; }
	if (!libc_data(args[1], ctx, src, slen, owner)) { errno = EBADF; return -1; }
	n = (size_t)args[2].asUInt();
	if (n > dsz || n > slen) { errno = ERANGE; return -1; }
	if (n != 0) Cmemcpy::memcpy_c(dst, src, n);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(args[0].i);
	result.status = 0;
	return 0;
}

static int thunk_memmove_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t dsz = 0;
	unsigned char *dst;
	std::vector<unsigned char> owner;
	const unsigned char *src;
	size_t slen = 0;
	size_t n;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	dst = libc_mem(ctx, args[0], &dsz);
	if (dst == nullptr) { errno = EBADF; return -1; }
	if (!libc_data(args[1], ctx, src, slen, owner)) { errno = EBADF; return -1; }
	n = (size_t)args[2].asUInt();
	if (n > dsz || n > slen) { errno = ERANGE; return -1; }
	if (n != 0) Cmemmove::memmove_c(dst, src, n);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(args[0].i);
	result.status = 0;
	return 0;
}

static int thunk_memset_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t dsz = 0;
	unsigned char *dst;
	size_t n;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	dst = libc_mem(ctx, args[0], &dsz);
	if (dst == nullptr) { errno = EBADF; return -1; }
	n = (size_t)args[2].asUInt();
	if (n > dsz) { errno = ERANGE; return -1; }
	if (n != 0) Cmemset::memset_c(dst, (int)args[1].asInt(), n);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeHandle(args[0].i);
	result.status = 0;
	return 0;
}

static int thunk_memcmp_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t asz = 0;
	size_t bsz = 0;
	unsigned char *a;
	std::vector<unsigned char> owner;
	const unsigned char *b;
	size_t n;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	a = libc_mem(ctx, args[0], &asz);
	if (a == nullptr) { errno = EBADF; return -1; }
	if (!libc_data(args[1], ctx, b, bsz, owner)) { errno = EBADF; return -1; }
	n = (size_t)args[2].asUInt();
	if (n > asz || n > bsz) { errno = ERANGE; return -1; }
	result.value = LibcValue::makeInt(Cmemcmp::memcmp_c(a, b, n));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_memchr_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t asz = 0;
	unsigned char *a;
	size_t n;
	const void *p;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	a = libc_mem(ctx, args[0], &asz);
	if (a == nullptr) { errno = EBADF; return -1; }
	n = (size_t)args[2].asUInt();
	if (n > asz) { errno = ERANGE; return -1; }
	p = Cmemchr::memchr_c(a, (int)args[1].asInt(), n);
	result.value = LibcValue::makeInt(p == nullptr ? -1 : (long long)((const unsigned char *)p - a));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_strlen_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t sz = 0;
	unsigned char *p;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	p = libc_mem(ctx, args[0], &sz);
	if (p == nullptr) { errno = EBADF; return -1; }
	result.value = LibcValue::makeUInt(Cstrlen::strlen_c((const char *)p));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_fread_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	size_t dsz = 0;
	unsigned char *dst;
	FILE *f;
	size_t size;
	size_t count;
	size_t elems;

	if (args.size() != 4 || args[0].type != libc_handle || args[3].type != libc_handle) return -1;
	dst = libc_mem(ctx, args[0], &dsz);
	f = libc_file(ctx, args[3]);
	if (dst == nullptr || f == nullptr) { errno = EBADF; return -1; }
	size = (size_t)args[1].asUInt();
	count = (size_t)args[2].asUInt();
	if (size != 0 && count > dsz / size) { errno = ERANGE; return -1; }
	elems = Cfread::fread_c(dst, size, count, f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeUInt((unsigned long long)elems);
	result.status = 0;
	return 0;
}

static int thunk_fread_all(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	std::vector<unsigned char> out;
	unsigned char chunk[4096];
	size_t n;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	while ((n = Cfread::fread_c(chunk, 1, sizeof(chunk), f)) > 0)
	{
		if (out.size() + n > 64u * 1024u * 1024u) { errno = EOVERFLOW; return -1; }
		out.insert(out.end(), chunk, chunk + n);
	}
	if (Cferror::ferror_c(f)) { errno = EIO; return -1; }
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeBytes(out);
	result.status = 0;
	return 0;
}

static int thunk_fread_bytes(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	size_t size;
	size_t count;
	size_t total;
	size_t elems;
	std::vector<unsigned char> out;

	if (args.size() != 3 || args[2].type != libc_handle) return -1;
	f = libc_file(ctx, args[2]);
	if (f == nullptr) { errno = EBADF; return -1; }
	size = (size_t)args[0].asUInt();
	count = (size_t)args[1].asUInt();
	if (size != 0 && count > (64u * 1024u * 1024u) / size) { errno = EOVERFLOW; return -1; }
	total = size * count;
	out.resize(total);
	elems = Cfread::fread_c(total == 0 ? nullptr : out.data(), size, count, f);
	out.resize(elems * size);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeBytes(out);
	result.status = 0;
	return 0;
}

static int thunk_fread_count(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	size_t count;
	std::vector<unsigned char> out;
	size_t elems;

	if (args.size() != 2 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	count = (size_t)args[1].asUInt();
	if (count > 64u * 1024u * 1024u) { errno = EOVERFLOW; return -1; }
	out.resize(count);
	elems = Cfread::fread_c(count == 0 ? nullptr : out.data(), 1, count, f);
	out.resize(elems);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeBytes(out);
	result.status = 0;
	return 0;
}

static int thunk_fwrite_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	const unsigned char *data;
	size_t dlen = 0;
	std::vector<unsigned char> owner;
	FILE *f;
	size_t size;
	size_t count;
	size_t total;
	size_t elems;

	if (args.size() != 4 || args[3].type != libc_handle) return -1;
	f = libc_file(ctx, args[3]);
	if (f == nullptr) { errno = EBADF; return -1; }
	if (!libc_data(args[0], ctx, data, dlen, owner)) { errno = EBADF; return -1; }
	size = (size_t)args[1].asUInt();
	count = (size_t)args[2].asUInt();
	if (size != 0 && count > dlen / size) { errno = ERANGE; return -1; }
	total = size * count;
	elems = Cfwrite::fwrite_c(total == 0 ? "" : (const void *)data, size, count, f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeUInt((unsigned long long)elems);
	result.status = 0;
	return 0;
}

static int thunk_fwrite_all_h(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	const unsigned char *data;
	size_t dlen = 0;
	std::vector<unsigned char> owner;
	FILE *f;
	size_t elems;

	if (args.size() != 2 || args[1].type != libc_handle) return -1;
	f = libc_file(ctx, args[1]);
	if (f == nullptr) { errno = EBADF; return -1; }
	if (!libc_data(args[0], ctx, data, dlen, owner)) { errno = EBADF; return -1; }
	elems = Cfwrite::fwrite_c(dlen == 0 ? "" : (const void *)data, 1, dlen, f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeUInt((unsigned long long)elems);
	result.status = 0;
	return 0;
}

static int thunk_fgets(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	size_t cap;
	std::vector<char> buf;
	char *line;

	if (args.size() != 2 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	cap = (size_t)args[1].asUInt();
	if (cap < 2 || cap > 1024u * 1024u) { errno = ERANGE; return -1; }
	buf.assign(cap + 1, 0);
	line = Cfgets::fgets_c(&buf[0], (int)cap, f);
	result.err = errno;
	result.err_captured = true;
	if (line == nullptr)
	{
		result.value = LibcValue();
		result.status = 0;
		return 0;
	}
	result.value = LibcValue::makeString(std::string(line));
	result.status = 0;
	return 0;
}

static int thunk_fputs(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	std::string s;
	int rc;

	if (args.size() != 2 || args[1].type != libc_handle) return -1;
	f = libc_file(ctx, args[1]);
	if (f == nullptr) { errno = EBADF; return -1; }
	s = args[0].asString();
	rc = Cfputs::fputs_c(s.c_str(), f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_fputc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	int rc;

	if (args.size() != 2 || args[1].type != libc_handle) return -1;
	f = libc_file(ctx, args[1]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rc = Cfputc::fputc_c((int)args[0].asInt(), f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_fgetc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	int rc;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rc = Cfgetc::fgetc_c(f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_ungetc(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	int rc;

	if (args.size() != 2 || args[1].type != libc_handle) return -1;
	f = libc_file(ctx, args[1]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rc = Cungetc::ungetc_c((int)args[0].asInt(), f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_fflush(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f = nullptr;
	int rc;

	if (args.size() != 1) return -1;
	if (args[0].type == libc_handle && args[0].i != 0)
	{
		f = libc_file(ctx, args[0]);
		if (f == nullptr) { errno = EBADF; return -1; }
	}
	rc = Cfflush::fflush_c(f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_fseek(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	int rc;

	if (args.size() != 3 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rc = Cfseek::fseek_c(f, (long)args[1].asInt(), (int)args[2].asInt());
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_ftell(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	long rc;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rc = Cftell::ftell_c(f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt((long long)rc);
	result.status = 0;
	return 0;
}

static int thunk_rewind(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	Crewind::rewind_c(f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue();
	result.status = 0;
	return 0;
}

static int thunk_feof(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	result.value = LibcValue::makeInt(Cfeof::feof_c(f));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_ferror(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	result.value = LibcValue::makeInt(Cferror::ferror_c(f));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_clearerr(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	Cclearerr::clearerr_c(f);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue();
	result.status = 0;
	return 0;
}

static int thunk_fileno(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	if (args.size() != 1 || args[0].type != libc_handle) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	result.value = LibcValue::makeInt(Cfileno::fileno_c(f));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_fprintf(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;
	std::string out;
	int err = 0;
	int n;
	size_t wrote;
	std::vector<LibcValue> rest;

	if (args.size() < 2 || args[1].type != libc_string) return -1;
	f = libc_file(ctx, args[0]);
	if (f == nullptr) { errno = EBADF; return -1; }
	rest.assign(args.begin() + 2, args.end());
	n = ClibcFormat::format(args[1].s, rest, out, &err);
	if (n < 0) { errno = err; return -1; }
	wrote = Cfwrite::fwrite_c(out.data(), 1, out.size(), f);
	if (out.size() != 0 && wrote != out.size()) { errno = EIO; return -1; }
	result.err = 0;
	result.err_captured = true;
	result.value = LibcValue::makeInt((long long)n);
	result.status = 0;
	return 0;
}

static int thunk_tmpfile(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	FILE *f;

	(void)args;
	if (ctx == nullptr || ctx->handles == nullptr) return -1;
	f = Ctmpfile::tmpfile_c();
	if (f == nullptr)
	{
		result.err = errno;
		result.err_captured = true;
		result.value = LibcValue::makeHandle(0);
		result.status = 0;
		return 0;
	}
	result.value = LibcValue::makeHandle(ctx->handles->add_file(f, "tmpfile", true));
	result.err = errno;
	result.err_captured = true;
	result.status = 0;
	return 0;
}

static int thunk_remove(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string path;
	int rc;

	(void)ctx;
	if (args.size() != 1) return -1;
	path = args[0].asString();
	rc = Cremove::remove_c(path.c_str());
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_rename(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string a;
	std::string b;
	int rc;

	(void)ctx;
	if (args.size() != 2) return -1;
	a = args[0].asString();
	b = args[1].asString();
	rc = Crename::rename_c(a.c_str(), b.c_str());
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt(rc);
	result.status = 0;
	return 0;
}

static int thunk_getenv(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string name;
	char *v;

	(void)ctx;
	if (args.size() != 1) return -1;
	name = args[0].asString();
	v = Cgetenv::getenv_c(name.c_str());
	result.err = errno;
	result.err_captured = true;
	if (v == nullptr)
	{
		result.value = LibcValue();
		result.status = 0;
		return 0;
	}
	result.value = LibcValue::makeString(std::string(v));
	result.status = 0;
	return 0;
}

static int thunk_time(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	time_t t;

	(void)args;
	(void)ctx;
	t = Ctime::time_c(nullptr);
	result.err = errno;
	result.err_captured = true;
	result.value = LibcValue::makeInt((long long)t);
	result.status = 0;
	return 0;
}

static int thunk_ctime(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	time_t t;
	char *s;

	(void)ctx;
	if (args.size() != 1) return -1;
	t = (time_t)args[0].asInt();
	s = Cctime::ctime_c(&t);
	result.err = errno;
	result.err_captured = true;
	if (s == nullptr) { result.value = LibcValue(); result.status = 0; return 0; }
	result.value = LibcValue::makeString(std::string(s));
	result.status = 0;
	return 0;
}

static int thunk_strftime(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	std::string fmt;
	time_t t;
	struct tm *tmv;
	size_t cap = 256;

	(void)ctx;
	if (args.size() != 2) return -1;
	fmt = args[0].asString();
	t = (time_t)args[1].asInt();
	if (fmt.empty())
	{
		result.value = LibcValue::makeString(std::string());
		result.err = 0;
		result.err_captured = true;
		result.status = 0;
		return 0;
	}
	tmv = Clocaltime::localtime_c(&t);
	if (tmv == nullptr) { errno = EINVAL; return -1; }
	while (cap <= 1024u * 1024u)
	{
		std::vector<char> buf(cap, 0);
		size_t n = Cstrftime::strftime_c(&buf[0], cap, fmt.c_str(), tmv);

		if (n != 0)
		{
			result.value = LibcValue::makeString(std::string(&buf[0], n));
			result.err = errno;
			result.err_captured = true;
			result.status = 0;
			return 0;
		}
		cap *= 4;
	}
	errno = EOVERFLOW;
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
static const LibcParam params_fread_h[] = {
	{ libc_handle, libc_arg_inout, "dest" }, { libc_uint, libc_arg_in, "size" },
	{ libc_uint, libc_arg_in, "count" }, { libc_handle, libc_arg_in, "stream" }
};
static const LibcParam params_fread_bytes[] = {
	{ libc_uint, libc_arg_in, "size" }, { libc_uint, libc_arg_in, "count" }, { libc_handle, libc_arg_in, "stream" }
};
static const LibcParam params_fwrite_h[] = {
	{ libc_bytes, libc_arg_in, "data" }, { libc_uint, libc_arg_in, "size" },
	{ libc_uint, libc_arg_in, "count" }, { libc_handle, libc_arg_in, "stream" }
};
static const LibcParam params_fwrite_all[] = {
	{ libc_bytes, libc_arg_in, "data" }, { libc_handle, libc_arg_in, "stream" }
};
static const LibcParam params_fgets[] = { { libc_handle, libc_arg_in, "stream" }, { libc_uint, libc_arg_in, "size" } };
static const LibcParam params_fputs[] = { { libc_string, libc_arg_in, "s" }, { libc_handle, libc_arg_in, "stream" } };
static const LibcParam params_fputc[] = { { libc_int, libc_arg_in, "c" }, { libc_handle, libc_arg_in, "stream" } };
static const LibcParam params_fgetc[] = { { libc_handle, libc_arg_in, "stream" } };
static const LibcParam params_fseek[] = {
	{ libc_handle, libc_arg_in, "stream" }, { libc_int, libc_arg_in, "offset" }, { libc_int, libc_arg_in, "whence" }
};
static const LibcParam params_fprintf[] = { { libc_handle, libc_arg_in, "stream" }, { libc_string, libc_arg_in, "format" } };
static const LibcParam params_remove[] = { { libc_string, libc_arg_in, "path" } };
static const LibcParam params_rename[] = { { libc_string, libc_arg_in, "oldpath" }, { libc_string, libc_arg_in, "newpath" } };
static const LibcParam params_getenv[] = { { libc_string, libc_arg_in, "name" } };
static const LibcParam params_time1[] = { { libc_int, libc_arg_in, "time" } };
static const LibcParam params_strftime[] = { { libc_string, libc_arg_in, "format" }, { libc_int, libc_arg_in, "time" } };
static const LibcParam params_memcpy_h[] = {
	{ libc_handle, libc_arg_inout, "dest" }, { libc_bytes, libc_arg_in, "src" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memcpy_hh[] = {
	{ libc_handle, libc_arg_inout, "dest" }, { libc_handle, libc_arg_in, "src" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memset_h[] = {
	{ libc_handle, libc_arg_inout, "dest" }, { libc_int, libc_arg_in, "c" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memcmp_h[] = {
	{ libc_handle, libc_arg_in, "a" }, { libc_bytes, libc_arg_in, "b" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memcmp_hh[] = {
	{ libc_handle, libc_arg_in, "a" }, { libc_handle, libc_arg_in, "b" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_memchr_h[] = {
	{ libc_handle, libc_arg_in, "s" }, { libc_int, libc_arg_in, "c" }, { libc_uint, libc_arg_in, "n" }
};
static const LibcParam params_strlen_h[] = { { libc_handle, libc_arg_in, "s" } };


void libc_register_native(ClibcRegistry &reg)
{
	/* core sample */
	reg.add({ "strlen", "string.h", "string", "string", "length of a C string",
		libc_flag_pure, libc_uint, 1, false, params_strlen, thunk_strlen, nullptr });
	reg.add({ "memcpy", "string.h", "string", "memory", "copy n bytes into a byte buffer",
		libc_flag_memory, libc_bytes, 3, false, params_memcpy, thunk_memcpy, nullptr });
	reg.add({ "memmove", "string.h", "string", "memory", "overlap-safe copy of n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_memcpy, thunk_memmove, nullptr });
	reg.add({ "memset", "string.h", "string", "memory", "fill n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_memset, thunk_memset, nullptr });
	reg.add({ "memcmp", "string.h", "string", "memory", "compare n bytes",
		libc_flag_pure, libc_int, 3, false, params_memcmp, thunk_memcmp, nullptr });
	reg.add({ "memchr", "string.h", "string", "memory", "byte offset of first match (-1 if none)",
		libc_flag_pure, libc_int, 3, false, params_memchr, thunk_memchr, nullptr });
	reg.add({ "strcpy", "string.h", "string", "string", "copy string into byte buffer",
		libc_flag_memory, libc_bytes, 2, false, params_strcpy, thunk_strcpy, nullptr });
	reg.add({ "strncpy", "string.h", "string", "string", "copy at most n bytes into byte buffer",
		libc_flag_memory, libc_bytes, 3, false, params_strncpy, thunk_strncpy, nullptr });
	reg.add({ "strcat", "string.h", "string", "string", "append string to byte buffer",
		libc_flag_memory, libc_bytes, 2, false, params_strcpy, thunk_strcat, nullptr });
	reg.add({ "strncat", "string.h", "string", "string", "append at most n bytes",
		libc_flag_memory, libc_bytes, 3, false, params_strncpy, thunk_strncat, nullptr });
	reg.add({ "strchr", "string.h", "string", "string", "offset of first c (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strchr, thunk_strchr, nullptr });
	reg.add({ "strrchr", "string.h", "string", "string", "offset of last c (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strchr, thunk_strrchr, nullptr });
	reg.add({ "strpbrk", "string.h", "string", "string", "offset of first accept byte (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strstr, thunk_strpbrk, nullptr });
	reg.add({ "strstr", "string.h", "string", "string", "offset of substring (-1 if none)",
		libc_flag_pure, libc_int, 2, false, params_strstr, thunk_strstr, nullptr });
	reg.add({ "strerror", "string.h", "string", "string", "error message for errno",
		libc_flag_pure | libc_flag_locale | libc_flag_stateful, libc_string, 1, false, params_strerror, thunk_strerror, nullptr });
	reg.add({ "strtol", "stdlib.h", "cstdlib", "stdlib", "parse long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_int, 2, false, params_strtol, thunk_strtol, nullptr });
	reg.add({ "strtol", "stdlib.h", "cstdlib", "stdlib", "parse long (base 10)",
		libc_flag_pure | libc_flag_out, libc_int, 1, false, params_strtod, thunk_strtol, nullptr });
	reg.add({ "strtoul", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_uint, 2, false, params_strtol, thunk_strtoul, nullptr });
	reg.add({ "strtoul", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long (base 10)",
		libc_flag_pure | libc_flag_out, libc_uint, 1, false, params_strtod, thunk_strtoul, nullptr });
	reg.add({ "strtoll", "stdlib.h", "cstdlib", "stdlib", "parse long long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_int, 2, false, params_strtol, thunk_strtoll, nullptr });
	reg.add({ "strtoll", "stdlib.h", "cstdlib", "stdlib", "parse long long (base 10)",
		libc_flag_pure | libc_flag_out, libc_int, 1, false, params_strtod, thunk_strtoll, nullptr });
	reg.add({ "strtoull", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long long; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_uint, 2, false, params_strtol, thunk_strtoull, nullptr });
	reg.add({ "strtoull", "stdlib.h", "cstdlib", "stdlib", "parse unsigned long long (base 10)",
		libc_flag_pure | libc_flag_out, libc_uint, 1, false, params_strtod, thunk_strtoull, nullptr });
	reg.add({ "strtod", "stdlib.h", "cstdlib", "stdlib", "parse double; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtod, nullptr });
	reg.add({ "strtof", "stdlib.h", "cstdlib", "stdlib", "parse float; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtof, nullptr });
	reg.add({ "strtold", "stdlib.h", "cstdlib", "stdlib", "parse long double; end offset in outputs[0]",
		libc_flag_pure | libc_flag_out, libc_real, 1, false, params_strtod, thunk_strtold, nullptr });
	reg.add({ "malloc", "stdlib.h", "cstdlib", "stdlib", "allocate a memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 1, false, params_malloc, thunk_malloc, nullptr });
	reg.add({ "calloc", "stdlib.h", "cstdlib", "stdlib", "allocate zeroed memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 2, false, params_calloc, thunk_calloc, nullptr });
	reg.add({ "realloc", "stdlib.h", "cstdlib", "stdlib", "resize memory handle",
		libc_flag_memory | libc_flag_resource, libc_handle, 2, false, params_realloc, thunk_realloc, nullptr });
	reg.add({ "free", "stdlib.h", "cstdlib", "stdlib", "release memory handle",
		libc_flag_memory, libc_void, 1, false, params_free, thunk_free, nullptr });
	reg.add({ "fopen", "stdio.h", "cstdio", "stdio", "open a stream handle",
		libc_flag_stdio | libc_flag_resource | libc_flag_fs_read, libc_handle, 2, false, params_fopen, thunk_fopen, nullptr });
	reg.add({ "fclose", "stdio.h", "cstdio", "stdio", "close a stream handle",
		libc_flag_stdio, libc_int, 1, false, params_fclose, thunk_fclose, nullptr });
	reg.add({ "sprintf", "stdio.h", "cstdio", "stdio", "format to string (value-model adaptation of C sprintf)",
		libc_flag_pure, libc_string, 1, true, params_printf, thunk_format_string, nullptr });
	reg.add({ "snprintf", "stdio.h", "cstdio", "stdio", "format to string (value-model adaptation of C snprintf)",
		libc_flag_pure, libc_string, 1, true, params_printf, thunk_format_string, nullptr });
	reg.add({ "asprintf", "stdio.h", "cstdio", "stdio", "format to string (value-model adaptation of C asprintf)",
		libc_flag_pure | libc_flag_memory, libc_string, 1, true, params_printf, thunk_format_string, nullptr });
	reg.add({ "format", "libc.h", "libc", "format", "pure typed printf engine",
		libc_flag_pure, libc_string, 1, true, params_printf, thunk_format_string, nullptr });
	reg.add({ "printf", "stdio.h", "cstdio", "stdio", "format to stdout (ClibcFormat engine)",
		libc_flag_stdio | libc_flag_io, libc_int, 1, true, params_printf, thunk_printf, nullptr });
	reg.add({ "abs", "stdlib.h", "cstdlib", "stdlib", "integer absolute value",
		libc_flag_pure, libc_int, 1, false, params_abs_int, thunk_abs, nullptr });
	reg.add({ "abs", "math.h", "math", "math", "floating-point absolute value",
		libc_flag_pure, libc_real, 1, false, params_abs_real, thunk_abs, nullptr });

	/* R5: FILE handles, memory-handle overloads, env/time */
	reg.add({ "memcpy", "string.h", "string", "memory", "copy into a memory handle (handle, data, n)",
		libc_flag_memory, libc_handle, 3, false, params_memcpy_h, thunk_memcpy_h, nullptr });
	reg.add({ "memcpy", "string.h", "string", "memory", "copy between memory handles",
		libc_flag_memory, libc_handle, 3, false, params_memcpy_hh, thunk_memcpy_h, nullptr });
	reg.add({ "memmove", "string.h", "string", "memory", "overlap-safe copy into a memory handle",
		libc_flag_memory, libc_handle, 3, false, params_memcpy_h, thunk_memmove_h, nullptr });
	reg.add({ "memmove", "string.h", "string", "memory", "overlap-safe copy between memory handles",
		libc_flag_memory, libc_handle, 3, false, params_memcpy_hh, thunk_memmove_h, nullptr });
	reg.add({ "memset", "string.h", "string", "memory", "fill a memory handle",
		libc_flag_memory, libc_handle, 3, false, params_memset_h, thunk_memset_h, nullptr });
	reg.add({ "memcmp", "string.h", "string", "memory", "compare memory handle with data",
		libc_flag_pure, libc_int, 3, false, params_memcmp_h, thunk_memcmp_h, nullptr });
	reg.add({ "memcmp", "string.h", "string", "memory", "compare two memory handles",
		libc_flag_pure, libc_int, 3, false, params_memcmp_hh, thunk_memcmp_h, nullptr });
	reg.add({ "memchr", "string.h", "string", "memory", "byte offset in memory handle (-1 if none)",
		libc_flag_pure, libc_int, 3, false, params_memchr_h, thunk_memchr_h, nullptr });
	reg.add({ "strlen", "string.h", "string", "string", "C-string length inside a memory handle",
		libc_flag_pure, libc_uint, 1, false, params_strlen_h, thunk_strlen_h, nullptr });
	reg.add({ "fread", "stdio.h", "cstdio", "stdio", "read elements into a memory handle; returns elements",
		libc_flag_stdio, libc_uint, 4, false, params_fread_h, thunk_fread_h, nullptr });
	reg.add({ "fread", "stdio.h", "cstdio", "stdio", "read size*count bytes from a stream into bytes",
		libc_flag_stdio | libc_flag_memory, libc_bytes, 3, false, params_fread_bytes, thunk_fread_bytes, nullptr });
	reg.add({ "fread", "stdio.h", "cstdio", "stdio", "read all remaining bytes from a stream",
		libc_flag_stdio | libc_flag_memory, libc_bytes, 1, false, params_fgetc, thunk_fread_all, nullptr });
	reg.add({ "fread", "stdio.h", "cstdio", "stdio", "read up to count bytes from a stream",
		libc_flag_stdio | libc_flag_memory, libc_bytes, 2, false, params_fgets, thunk_fread_count, nullptr });
	reg.add({ "fwrite", "stdio.h", "cstdio", "stdio", "write elements from data to a stream; returns elements",
		libc_flag_stdio, libc_uint, 4, false, params_fwrite_h, thunk_fwrite_h, nullptr });
	reg.add({ "fwrite", "stdio.h", "cstdio", "stdio", "write all bytes to a stream; returns bytes written",
		libc_flag_stdio, libc_uint, 2, false, params_fwrite_all, thunk_fwrite_all_h, nullptr });
	reg.add({ "fgets", "stdio.h", "cstdio", "stdio", "read a line from a stream (value void on EOF)",
		libc_flag_stdio, libc_string, 2, false, params_fgets, thunk_fgets, nullptr });
	reg.add({ "fputs", "stdio.h", "cstdio", "stdio", "write a string to a stream",
		libc_flag_stdio | libc_flag_io, libc_int, 2, false, params_fputs, thunk_fputs, nullptr });
	reg.add({ "fputc", "stdio.h", "cstdio", "stdio", "write one byte to a stream",
		libc_flag_stdio | libc_flag_io, libc_int, 2, false, params_fputc, thunk_fputc, nullptr });
	reg.add({ "fgetc", "stdio.h", "cstdio", "stdio", "read one byte from a stream",
		libc_flag_stdio | libc_flag_io, libc_int, 1, false, params_fgetc, thunk_fgetc, nullptr });
	reg.add({ "ungetc", "stdio.h", "cstdio", "stdio", "push back one byte onto a stream",
		libc_flag_stdio, libc_int, 2, false, params_fputc, thunk_ungetc, nullptr });
	reg.add({ "fflush", "stdio.h", "cstdio", "stdio", "flush a stream (handle 0 flushes all)",
		libc_flag_stdio | libc_flag_io, libc_int, 1, false, params_fgetc, thunk_fflush, nullptr });
	reg.add({ "fseek", "stdio.h", "cstdio", "stdio", "seek a stream",
		libc_flag_stdio, libc_int, 3, false, params_fseek, thunk_fseek, nullptr });
	reg.add({ "ftell", "stdio.h", "cstdio", "stdio", "current stream position",
		libc_flag_stdio, libc_int, 1, false, params_fgetc, thunk_ftell, nullptr });
	reg.add({ "rewind", "stdio.h", "cstdio", "stdio", "rewind a stream",
		libc_flag_stdio, libc_void, 1, false, params_fgetc, thunk_rewind, nullptr });
	reg.add({ "feof", "stdio.h", "cstdio", "stdio", "stream EOF indicator",
		libc_flag_stdio, libc_int, 1, false, params_fgetc, thunk_feof, nullptr });
	reg.add({ "ferror", "stdio.h", "cstdio", "stdio", "stream error indicator",
		libc_flag_stdio, libc_int, 1, false, params_fgetc, thunk_ferror, nullptr });
	reg.add({ "clearerr", "stdio.h", "cstdio", "stdio", "clear stream indicators",
		libc_flag_stdio, libc_void, 1, false, params_fgetc, thunk_clearerr, nullptr });
	reg.add({ "fileno", "stdio.h", "cstdio", "stdio", "file descriptor of a stream",
		libc_flag_stdio, libc_int, 1, false, params_fgetc, thunk_fileno, nullptr });
	reg.add({ "fprintf", "stdio.h", "cstdio", "stdio", "format and write to a stream",
		libc_flag_stdio | libc_flag_io, libc_int, 2, true, params_fprintf, thunk_fprintf, nullptr });
	reg.add({ "tmpfile", "stdio.h", "cstdio", "stdio", "create an anonymous temporary stream handle",
		libc_flag_stdio | libc_flag_resource | libc_flag_fs_write, libc_handle, 0, false, nullptr, thunk_tmpfile, nullptr });
	reg.add({ "remove", "stdio.h", "cstdio", "stdio", "remove a file or directory",
		libc_flag_fs_write, libc_int, 1, false, params_remove, thunk_remove, nullptr });
	reg.add({ "rename", "stdio.h", "cstdio", "stdio", "rename a path",
		libc_flag_fs_write, libc_int, 2, false, params_rename, thunk_rename, nullptr });
	reg.add({ "getenv", "stdlib.h", "cstdlib", "stdlib", "read an environment variable (void if unset)",
		libc_flag_env, libc_string, 1, false, params_getenv, thunk_getenv, nullptr });
	reg.add({ "time", "time.h", "ctime", "time", "current time",
		libc_flag_time | libc_flag_nondeterministic, libc_int, 0, false, nullptr, thunk_time, nullptr });
	reg.add({ "ctime", "time.h", "ctime", "time", "formatted local time string",
		libc_flag_time | libc_flag_stateful | libc_flag_locale, libc_string, 1, false, params_time1, thunk_ctime, nullptr });
	reg.add({ "strftime", "time.h", "ctime", "time", "format a time_t using localtime",
		libc_flag_time | libc_flag_locale | libc_flag_stateful, libc_string, 2, false, params_strftime, thunk_strftime, nullptr });
}

}
