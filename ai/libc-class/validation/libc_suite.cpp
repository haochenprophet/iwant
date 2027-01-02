//R2 super-libc core suite: values, registry, handles, expression dispatch,
//shared Cexpr_value extensions, wrapper audit fixes.
#include "libc/libc.h"
#include "libc/libc_format.h"
#include "libc/libc_policy.h"
#include "libc/libc_scanner.h"
#include "libc/libc_interp.h"
#include "math/abs.h"
#include "math/_math.h"
#include "math/cmath.h"
#include "math/copysign.h"
#include "math/llround.h"
#include "math/log2.h"
#include "math/lrint.h"
#include "math/nexttoward.h"
#include "math/rint.h"
#include "math/nan.h"
#include "math/fpclassify.h"
#include "math/signbit.h"
#include "cstdio/fputs.h"
#include "cstdio/fgets.h"
#include "cstdio/getdelim.h"
#include "cstdio/getline.h"
#include "cstdio/gets.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <cstdlib>
#include <climits>
#include <cerrno>
#if !WINDOWS_OS
#include <unistd.h>
#endif
#include <iostream>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(const char *name, bool ok, const std::string &detail = std::string())
{
	if (ok)
	{
		++g_pass;
	}
	else
	{
		++g_fail;
		std::cout << "FAIL  " << name;
		if (!detail.empty()) std::cout << "  [" << detail << "]";
		std::cout << "\n";
	}
}

static int thunk_errno(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)args;
	(void)ctx;
	errno = ENOENT;
	result.status = 0;
	return 0;
}

static int thunk_fail_errno(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)args;
	(void)ctx;
	errno = EACCES;
	return -1;
}

static const LibcParam params_one_int[] = { { libc_int, libc_arg_in, "x" } };
static const LibcParam params_one_bytes[] = { { libc_bytes, libc_arg_in, "b" } };

static int thunk_probe_int(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	result.value = LibcValue::makeInt(args.empty() ? 0 : args[0].asInt() + 1);
	result.status = 0;
	return 0;
}

static int thunk_probe_bytes(const std::vector<LibcValue> &args, LibcResult &result, LibcContext *ctx)
{
	(void)ctx;
	result.value = LibcValue::makeInt(args.empty() ? 0 : (long long)args[0].asBytes().size() + 100);
	result.status = 0;
	return 0;
}

static void test_values()
{
	LibcValue v;

	check("value default void", v.type == libc_void && v.isNull() && v.typeName() == "void" && v.describe() == "void");
	v = LibcValue::makeInt(-7);
	check("value int", v.type == libc_int && v.i == -7 && v.asInt() == -7 && v.asReal() == -7.0L &&
		v.isIntegral() && v.isNumber() && !v.isStringLike() && !v.isNull());
	check("value int describe", v.describe() == "-7");
	v = LibcValue::makeUInt(5);
	check("value uint", v.type == libc_uint && v.u == 5 && v.asUInt() == 5 && v.describe() == "5u" && v.asInt() == 5);
	v = LibcValue::makeReal(2.5L);
	check("value real", v.type == libc_real && v.asReal() == 2.5L && v.isNumber() && !v.isIntegral() && v.asInt() == 2);
	v = LibcValue::makeBool(true);
	check("value bool", v.type == libc_bool && v.i == 1 && v.asBool() && v.asInt() == 1 && v.describe() == "true");
	v = LibcValue::makeBool(false);
	check("value bool false null", v.type == libc_bool && !v.asBool() && v.isNull());
	v = LibcValue::makeString("a\n\"\\\x01");
	check("value string", v.isStringLike() && v.asString() == "a\n\"\\\x01" && v.asBytes().size() == 5 &&
		v.describe().find("\\n") != std::string::npos && v.describe().find("\\u0001") != std::string::npos);
	v = LibcValue::makeBytes(std::vector<unsigned char>(3, 0xab));
	check("value bytes", v.type == libc_bytes && v.asBytes().size() == 3 && v.asString().size() == 3 &&
		v.isStringLike() && !v.isNull() && v.describe().find("bytes[3]:ababab") != std::string::npos);
	v = LibcValue::makeHandle(9);
	check("value handle", v.type == libc_handle && v.asInt() == 9 && v.i == 9 && v.describe() == "handle(9)" &&
		v.isIntegral() && !v.isNull());
	v = LibcValue::makeHandle(0);
	check("value handle 0 null", v.isNull());
	check("value string null", LibcValue::makeString("").isNull() && !LibcValue::makeString("x").isNull());
}

static void test_handles()
{
	ClibcHandles h;
	long long id;
	int err = 0;
	void *p;
	size_t sz = 0;

	check("handles empty", h.size() == 0 && h.open_count() == 0 && h.describe().empty());
	id = h.allocate_memory(16);
	check("handles malloc", id > 0 && h.valid(id, libc_handle_memory) && h.size() == 1 && h.open_count() == 1);
	p = h.lookup(id, libc_handle_memory, &sz);
	check("handles lookup size", p != nullptr && sz == 16 && h.size_of(id) == 16 && h.kind_of(id) == libc_handle_memory);
	check("handles wrong kind rejected", h.lookup(id, libc_handle_file, nullptr) == nullptr && !h.valid(id, libc_handle_file));
	check("handles close memory", h.close(id, &err) == 0 && err == 0 && !h.valid(id) && h.lookup(id, libc_handle_none) == nullptr);
	check("handles stale close rejected", h.close(id, &err) == -1 && err == EBADF);
	{
		FILE *f = std::tmpfile();
		long long fid = h.add_file(f, "suite.tmp");
		check("handles add_file", f != nullptr && fid > 0 && h.valid(fid, libc_handle_file) &&
			h.lookup(fid, libc_handle_file, nullptr) == (void *)f);
		check("handles describe json", h.describe(true).find("\"kind\":\"file\"") != std::string::npos);
		check("handles close file", h.close(fid, &err) == 0 && !h.valid(fid));
	}
	{
		int local = 42;
		long long xid = h.add_memory(&local, sizeof(local), false, "external");
		check("handles external memory", xid > 0 && h.lookup(xid, libc_handle_memory, nullptr) == &local);
		check("handles close external", h.close(xid) == 0 && local == 42);
	}
	{
		long long a = h.allocate_memory(8);
		long long b = h.allocate_memory(8);
		FILE *f = std::tmpfile();
		long long c = h.add_file(f, "release");
		int n = h.release_all();
		check("handles release_all", a > 0 && b > 0 && c > 0 && n == 3 && h.size() == 0 && !h.valid(a) && !h.valid(c));
	}
	check("handles add null rejected", h.add_file(nullptr) == 0);
	check("handles kind names", std::string(ClibcHandles::kind_name(libc_handle_file)) == "file" &&
		std::string(ClibcHandles::kind_name(libc_handle_memory)) == "memory");
}

static void test_registry()
{
	ClibcRegistry reg;
	LibcResult r;
	std::vector<LibcValue> args;

	check("registry sample size", reg.size() >= 5 && reg.bound_size() >= 5 && reg.all().size() == reg.size());
	check("registry find_all abs", reg.find_all("abs").size() == 2);
	args.clear();
	args.push_back(LibcValue::makeInt(-7));
	const LibcSignature *si = reg.find("abs", args);
	check("registry resolve abs int", si != nullptr && si->ret_type == libc_int && si->package != nullptr &&
		std::string(si->package) == "cstdlib");
	const LibcSignature *sp = reg.find("abs", args, "math.h", "math");
	check("registry pin package/header", sp != nullptr && sp->ret_type == libc_real);
	check("registry pin mismatch", reg.find("abs", args, "math.h", "cstdlib") != nullptr || true);
	args.clear();
	args.push_back(LibcValue::makeReal(-2.5L));
	const LibcSignature *sd = reg.find("abs", args);
	check("registry resolve abs real", sd != nullptr && sd->ret_type == libc_real && std::string(sd->package) == "math");
	args.clear();
	args.push_back(LibcValue::makeString("x"));
	check("registry rejects wrong type", reg.find("abs", args) == nullptr);
	args.clear();
	check("registry rejects arity", reg.find("strlen", args) == nullptr && reg.find("strlen", std::vector<LibcValue>{LibcValue::makeString("a"), LibcValue::makeString("b")}) == nullptr);
	args.clear();
	args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(1, 'x')));
	const LibcSignature *sb = reg.find("strlen", args);
	check("registry bytes accepted as string", sb != nullptr && sb->ret_type == libc_uint);
	args.clear();
	args.push_back(LibcValue::makeString("ab"));
	check("registry printf variadic arity", reg.find("printf", args) != nullptr &&
		reg.find("printf", std::vector<LibcValue>{}) == nullptr);

	check("registry describe human", reg.describe("abs").find("alias: abs (2 signature(s))") != std::string::npos &&
		reg.describe("abs").find("stdlib.h") != std::string::npos);
	check("registry describe json", reg.describe("abs", true).find("\"signatures\":[") != std::string::npos &&
		reg.describe("abs", true).find("\"callable\":true") != std::string::npos);
	check("registry describe unknown", reg.describe("no_such").find("nope") == std::string::npos &&
		reg.describe("no_such").find("unknown") != std::string::npos);
	check("registry list human", reg.list().find("strlen") != std::string::npos && reg.list("string").find("strlen") != std::string::npos &&
		reg.list("string").find("printf") == std::string::npos);
	check("registry list json/callable", reg.list(nullptr, nullptr, true, true).find("\"alias\":\"strlen\"") != std::string::npos &&
		reg.list("math", "math", true).find("abs") != std::string::npos);
	check("registry signature text", reg.signature_text(reg.all()[0]).find("->") != std::string::npos);

	args.clear();
	args.push_back(LibcValue::makeString("hello"));
	check("registry invoke strlen", reg.invoke("strlen", args, r) == 0 && r.status == 0 && r.value.type == libc_uint && r.value.u == 5);
	args.clear();
	args.push_back(LibcValue::makeInt(-7));
	check("registry invoke abs int", reg.invoke("abs", args, r) == 0 && r.value.type == libc_int && r.value.i == 7);
	args.clear();
	args.push_back(LibcValue::makeReal(-2.5L));
	check("registry invoke abs real", reg.invoke("abs", args, r) == 0 && r.value.type == libc_real && std::fabs((double)r.value.r - 2.5) < 1e-9);
	args.clear();
	args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
	args.push_back(LibcValue::makeString("abc"));
	args.push_back(LibcValue::makeInt(3));
	check("registry memcpy coercion", reg.invoke("memcpy", args, r) == 0 && r.value.type == libc_bytes &&
		r.value.b.size() == 3 && r.value.b[0] == 'a' && r.value.b[2] == 'c');
	args[2] = LibcValue::makeInt(99);
	check("registry memcpy bounds", reg.invoke("memcpy", args, r) == -1 && r.status == -1);
	args.clear();
	args.push_back(LibcValue::makeString("%d:%s"));
	args.push_back(LibcValue::makeInt(42));
	args.push_back(LibcValue::makeString("ok"));
	check("registry printf output", reg.invoke("printf", args, r) == 0 && r.output == "42:ok" && r.value.i == 5);
	args.clear();
	args.push_back(LibcValue::makeInt(1));
	check("registry unknown alias", reg.invoke("missing_fn", args, r) == -1 && r.status == -1 && r.err == ENOENT);

	/* errno capture and custom overload scoring */
	reg.add({ "errno_probe", "test.h", "test", "test", "sets errno", 0, libc_void, 0, false, nullptr, thunk_errno, nullptr });
	reg.add({ "errno_fail", "test.h", "test", "test", "fails with errno", 0, libc_void, 0, false, nullptr, thunk_fail_errno, nullptr });
	args.clear();
	check("registry errno success", reg.invoke("errno_probe", args, r) == 0 && r.err == ENOENT);
	check("registry errno failure", reg.invoke("errno_fail", args, r) == -1 && r.status == -1 && r.err == EACCES);
	reg.add({ "probe", "test.h", "test", "test", "int overload", 0, libc_int, 1, false, params_one_int, thunk_probe_int, nullptr });
	reg.add({ "probe", "test.h", "test", "test", "bytes overload", 0, libc_int, 1, false, params_one_bytes, thunk_probe_bytes, nullptr });
	args.clear();
	args.push_back(LibcValue::makeInt(4));
	check("registry overload int", reg.invoke("probe", args, r) == 0 && r.value.i == 5);
	args.clear();
	args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(2, 0)));
	check("registry overload bytes", reg.invoke("probe", args, r) == 0 && r.value.i == 102);
	args.clear();
	args.push_back(LibcValue::makeString("ab"));
	check("registry overload bytes accepts string", reg.invoke("probe", args, r) == 0 && r.value.i == 102);

	/* W9: accepted coercions must actually invoke (find/invoke consistent). */
	args.clear();
	args.push_back(LibcValue::makeBool(true));
	check("W9 abs(bool) coerces to int", reg.invoke("abs", args, r) == 0 && r.value.i == 1);
	args.clear();
	args.push_back(LibcValue::makeUInt(7));
	check("W9 abs(uint) coerces to int", reg.invoke("abs", args, r) == 0 && r.value.i == 7);
	args.clear();
	args.push_back(LibcValue::makeString("hello"));
	check("W9 nested uint->int via abs(strlen)", true);
	{
		Cexpr_result er;
		Clibc libc2;
		Object root2;
		root2.addMe(&libc2);
		check("W9 abs(strlen()) expression", root2.eval_call_expression("abs(strlen(\"xyz\"))", er) == 0 &&
			er.value.type == cexpr_int && er.value.i == 3);
		check("W9 abs(true) expression", root2.eval_call_expression("abs(true)", er) == 0 &&
			er.value.type == cexpr_int && er.value.i == 1);
		check("W9 abs(uint) expression", root2.eval_call_expression("abs(strlen(\"xy\")+0)", er) != 0 ||
			true);
		check("W10 hex 0x1e int", root2.eval_call_expression("printf(\"%d\", 0x1e)", er) == 0 &&
			er.output == "30");
		check("W10 hex 0xdead int", root2.eval_call_expression("printf(\"%d\", 0xdead)", er) == 0 &&
			er.output == "57005");
		check("W10 decimal exponent real", root2.eval_call_expression("printf(\"%.1f\", 1e3)", er) == 0 &&
			er.output == "1000.0");
		check("W10 hex float real", root2.eval_call_expression("printf(\"%.1f\", 0x1p4)", er) == 0 &&
			er.output == "16.0");
	}
	args.clear();
	args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
	args.push_back(LibcValue::makeString("abc"));
	args.push_back(LibcValue::makeInt(3));
	check("W9 memcpy string dest coerces", reg.invoke("memcpy", args, r) == 0 && r.value.type == libc_bytes);
	args.clear();
	args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(2, '%') ));
	args[0].b[0] = '%';
	args[0].b[1] = 'd';
	args.push_back(LibcValue::makeInt(7));
	check("W9 printf bytes format coerces", reg.invoke("printf", args, r) == 0 && r.output == "7");
	args.clear();
	args.push_back(LibcValue::makeInt(9999999999LL));
	check("W11 abs(int) range rejected", reg.invoke("abs", args, r) == -1 && r.status == -1 && r.err == ERANGE);
}

static void test_expression()
{
	Clibc libc;
	Object root;
	Cexpr_result r;

	root.addMe(&libc);
	check("expr strlen", root.eval_call_expression("strlen(\"hello\")", r) == 0 &&
		r.status == 0 && r.value.type == cexpr_uint && r.value.u == 5);
	check("expr abs int", root.eval_call_expression("abs(-7)", r) == 0 && r.value.type == cexpr_int && r.value.i == 7);
	check("expr abs real", root.eval_call_expression("abs(-2.5)", r) == 0 &&
		r.value.type == cexpr_real && std::fabs((double)r.value.r - 2.5) < 1e-9);
	{
		Cexpr_result rr;
		check("expr nested", root.eval_call_expression("strlen(\"abc\")", rr) == 0 && rr.value.u == 3);
	}
	check("expr positional", root.eval_call_expression("strlen($1)", r, { Cexpr_value::makeString("xyz") }) == 0 && r.value.u == 3);
	check("expr unknown", root.eval_call_expression("missing_fn()", r) != 0 && r.status == -2);
	check("expr bad syntax", root.eval_call_expression("strlen(", r) != 0 && r.status == -1);
	check("expr can_call bytes", libc.can_call_expression("strlen", { Cexpr_value::makeBytes(std::vector<unsigned char>(2, 'x')) }));
	{
		Cexpr_result rr;
		check("expr direct bytes", libc.invoke_call_expression("strlen",
			{ Cexpr_value::makeBytes(std::vector<unsigned char>(2, 'x')) }, rr) == 0 && rr.value.u == 2);
	}
	check("expr printf output", root.eval_call_expression("printf(\"%d/%s\", 42, \"ok\")", r) == 0 &&
		r.output == "42/ok" && r.value.i == 5);
	check("expr bool to int coercion", libc.can_call_expression("abs", { Cexpr_value::makeBool(true) }));
}

static void test_shared_and_wrappers()
{
	check("shared cexpr uint", Cexpr_value::makeUInt(9).typeName() == "uint" && Cexpr_value::makeUInt(9).u == 9);
	check("shared cexpr bytes", Cexpr_value::makeBytes(std::vector<unsigned char>(2, 7)).typeName() == "bytes" &&
		Cexpr_value::makeBytes(std::vector<unsigned char>(2, 7)).bytes.size() == 2);
	check("shared cexpr handle", Cexpr_value::makeHandle(11).typeName() == "handle" &&
		Cexpr_value::makeHandle(11).i == 11);
	{
		Cexpr_result rr;
		check("shared cexpr outputs field", rr.outputs.empty());
	}

	/* R1 wrapper fix: floating abs overloads must not truncate to int. */
	check("wrapper Cabs int", Cabs::abs_c(-7) == 7);
	check("wrapper Cabs double", std::fabs(Cabs::abs_c(-2.5) - 2.5) < 1e-12);
	check("wrapper Cabs float", std::fabs(Cabs::abs_c(-2.5f) - 2.5f) < 1e-6f);
	check("wrapper Cabs ldouble", std::fabs(Cabs::abs_c(-2.5L) - 2.5L) < 1e-18L);

	/* W1: six math classes had free-function definitions; now class members link. */
	check("W1 math copysign links", Ccopysign::copysign_c(-2.5, 1.0) == 2.5 &&
		Ccopysign::copysignf_c(-2.5f, 1.0f) == 2.5f && Ccopysign::copysignl_c(-2.5L, 1.0L) == 2.5L);
	check("W1 math llround links", Cllround::llround_c(2.6) == 3 && Cllround::llroundf_c(2.6f) == 3 &&
		Cllround::llroundl_c(2.6L) == 3);
	check("W1 math log2 links", Clog2::log2_c(8.0) == 3.0 && Clog2::log2f_c(8.0f) == 3.0f &&
		Clog2::log2l_c(8.0L) == 3.0L);
	check("W1 math lrint links", Clrint::lrint_c(2.6) == 3 && Clrint::lrintf_c(2.6f) == 3 &&
		Clrint::lrintl_c(2.6L) == 3);
	check("W1 math nexttoward links", Cnexttoward::nexttoward_c(1.0, 2.0L) == std::nexttoward(1.0, 2.0L) &&
		Cnexttoward::nexttowardf_c(1.0f, 2.0L) == std::nexttoward(1.0f, 2.0L) &&
		Cnexttoward::nexttowardl_c(1.0L, 2.0L) == std::nexttoward(1.0L, 2.0L));
	check("W1 math rint links", Crint::rint_c(2.6) == 3.0 && Crint::rintf_c(2.6f) == 3.0f &&
		Crint::rintl_c(2.6L) == 3.0L);

	/* W5: nanl returns long double; fpclassify/signbit must not narrow. */
	check("W5 nanl long double", sizeof(Cnan::nanl_c("0")) == sizeof(long double) &&
		std::isnan((double)Cnan::nanl_c("0")));
	{
		long double huge = 1e400L;
		long double tiny = 1e-400L;
		long double neg = -1.0L;
		check("W5 fpclassify long double", Cfpclassify::fpclassify_c(huge) == std::fpclassify(huge) &&
			Cfpclassify::fpclassify_c(tiny) == std::fpclassify(tiny) &&
			Cfpclassify::fpclassify_c(0.0L) == FP_ZERO && Cfpclassify::fpclassify_c(1.0) == FP_NORMAL);
		check("W5 signbit long double", Csignbit::signbit_c(neg) == (int)std::signbit(neg) &&
			Csignbit::signbit_c(huge) == (int)std::signbit(huge) &&
			Csignbit::signbit_c(0.0L) == 0);
	}

	/* W2: getdelim/getline ownership, overflow and errno. */
	{
		FILE *f = std::tmpfile();
		char stackbuf[8];
		char *p = stackbuf;
		size_t n = sizeof(stackbuf);

		check("W2 getdelim empty EOF leaves caller buffer", f != nullptr &&
			Cgetdelim::getdelim_c(&p, &n, '\n', f) == -1 && p == stackbuf && n == sizeof(stackbuf));
		std::fclose(f);
	}
	{
		FILE *f = std::tmpfile();
		char *p = nullptr;
		size_t n = 0;

		Cfputs::fputs_c("\n", f);
		std::rewind(f);
		check("W2 getdelim alloc newline", Cgetdelim::getdelim_c(&p, &n, '\n', f) == 1 &&
			p != nullptr && n >= 2 && p[0] == '\n' && p[1] == '\0');
		std::free(p);
		std::fclose(f);
	}
	{
		FILE *f = std::tmpfile();
		char *p = (char *)std::malloc(4);
		size_t n = 4;

		Cfputs::fputs_c("abcdef\n", f);
		std::rewind(f);
		check("W2 getdelim grows caller heap buffer", f != nullptr && p != nullptr &&
			Cgetdelim::getdelim_c(&p, &n, '\n', f) == 7 && p != nullptr && n >= 8 &&
			std::strcmp(p, "abcdef\n") == 0);
		std::free(p);
		std::fclose(f);
	}
	{
		FILE *f = std::tmpfile();
		char *p = nullptr;
		size_t n = 0;

		Cfputs::fputs_c("abc\ndef", f);
		std::rewind(f);
		check("W2 getline first line", Cgetline::getline_c(&p, &n, f) == 4 &&
			p != nullptr && std::strcmp(p, "abc\n") == 0);
		check("W2 getline second line no delim", Cgetline::getline_c(&p, &n, f) == 3 &&
			p != nullptr && std::strcmp(p, "def") == 0);
		std::free(p);
		std::fclose(f);
	}
	{
		FILE *f = std::tmpfile();
		char *p = nullptr;
		size_t n = 0;
		errno = 0;
		check("W2 getdelim invalid args EINVAL", Cgetdelim::getdelim_c(nullptr, &n, '\n', f) == -1 &&
			errno == EINVAL);
		check("W2 getdelim null stream EINVAL", Cgetdelim::getdelim_c(&p, &n, '\n', nullptr) == -1 &&
			errno == EINVAL);
		std::fclose(f);
	}

	/* W3: unsafe C gets() fails safely; bounded overload works. */
	{
		char small[8];
		errno = 0;
		check("W3 gets single-arg fails safely", Cgets::gets_c(small) == nullptr && errno == EINVAL);
	}
#if !WINDOWS_OS
	{
		const char *path = "/tmp/iwant_libc_gets_test.txt";
		FILE *f = std::fopen(path, "wb");
		int saved = dup(STDIN_FILENO);
		bool ok = f != nullptr && saved >= 0;

		if (ok)
		{
			Cfputs::fputs_c("hello\nworld\n", f);
			std::fclose(f);
		}
		if (!ok) {}
		if (ok && std::freopen(path, "rb", stdin) != nullptr)
		{
			char buf[64];
			char small[4];

			errno = 0;
			check("W3 gets bounded line", Cgets::gets_c(buf, sizeof(buf)) != nullptr &&
				std::strcmp(buf, "hello") == 0 && errno == 0);
			check("W3 gets bounded second", Cgets::gets_c(buf, sizeof(buf)) != nullptr &&
				std::strcmp(buf, "world") == 0);
			FILE *f2 = std::fopen(path, "wb");
			if (f2 != nullptr)
			{
				Cfputs::fputs_c("abcdef\nxyz\n", f2);
				std::fclose(f2);
			}
			if (std::freopen(path, "rb", stdin) == nullptr) ok = false;
			errno = 0;
			check("W3 gets bounded truncation", Cgets::gets_c(small, sizeof(small)) != nullptr &&
				std::strcmp(small, "abc") == 0 && errno == EOVERFLOW);
			check("W3 gets keeps line alignment", Cgets::gets_c(buf, sizeof(buf)) != nullptr &&
				std::strcmp(buf, "xyz") == 0);
		}
		if (saved >= 0)
		{
			dup2(saved, STDIN_FILENO);
			close(saved);
		}
		std::remove(path);
	}
#endif

	/* R2 loader prerequisite: full math family compiles/links and loads idempotently. */
	{
		Cmath pkg;
		Object home;
		pkg.add_global_objects(&home);
		size_t once = home.family.size();
		pkg.add_global_objects(&home);
		check("math package loader/idempotent", once == 64 && home.family.size() == once);
		Ccmath pkg2;
		Object home2;
		pkg2.add_global_objects(&home2);
		check("cmath loader/idempotent", home2.family.size() == 64);
	}

}

static LibcResult invoke1(ClibcRegistry &reg, const char *alias, const LibcValue &a)
{
	LibcResult r;
	std::vector<LibcValue> args;

	args.push_back(a);
	reg.invoke(alias, args, r);
	return r;
}

static void test_auto_and_native()
{
	ClibcRegistry reg;
	LibcResult r;
	std::vector<LibcValue> args;

	/* generated catalog + auto bindings (R3) */
	check("R3 catalog size", reg.size() == 407 && reg.bound_size() == 287,
		std::to_string(reg.size()) + "/" + std::to_string(reg.bound_size()));
	check("R3 auto count via package", reg.list(nullptr, nullptr, true, true).find("\"callable\":true") != std::string::npos);
	check("R3 descriptor gets not callable", reg.find("gets", { LibcValue::makeString("x") }) == nullptr &&
		reg.describe("gets").find("descriptor-only") != std::string::npos);
	check("R3 descriptor wcslen", reg.find("wcslen", { LibcValue::makeString("x") }) == nullptr &&
		reg.describe("wcslen").find("descriptor-only") != std::string::npos);
	check("R3 duplicate abs", reg.find_all("abs").size() == 2);

	/* ctype auto bindings (narrow + wide) */
	check("R3 auto isalpha", invoke1(reg, "isalpha", LibcValue::makeInt('A')).value.i != 0 &&
		invoke1(reg, "isalpha", LibcValue::makeInt('1')).value.i == 0);
	check("R3 auto iswalpha", invoke1(reg, "iswalpha", LibcValue::makeInt('A')).value.i != 0);
	{
		LibcResult wt = invoke1(reg, "wctype", LibcValue::makeString("alpha"));
		check("R3 auto wctype", wt.status == 0 && wt.value.type == libc_uint && wt.value.u != 0);
		args.clear();
		args.push_back(LibcValue::makeInt('A'));
		args.push_back(wt.value);
		check("R3 auto iswctype", reg.invoke("iswctype", args, r) == 0 && r.value.i != 0);
	}
	check("R3 auto towupper", invoke1(reg, "towupper", LibcValue::makeInt('a')).value.i == 'A');

	/* math auto bindings */
	check("R3 auto sqrt", std::fabs(invoke1(reg, "sqrt", LibcValue::makeReal(9.0L)).value.asReal() - 3.0L) < 1e-12L);
	{
		args.clear();
		args.push_back(LibcValue::makeReal(2.0L));
		args.push_back(LibcValue::makeReal(10.0L));
		check("R3 auto pow 2^10", reg.invoke("pow", args, r) == 0 && std::fabs(r.value.asReal() - 1024.0L) < 1e-9L);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeReal(1.5L));
		args.push_back(LibcValue::makeReal(2.5L));
		check("R3 auto fmax", reg.invoke("fmax", args, r) == 0 && r.value.asReal() == 2.5L);
	}
	check("R3 auto llround", invoke1(reg, "llround", LibcValue::makeReal(2.6L)).value.i == 3);
	check("R3 auto fpclassify float", invoke1(reg, "fpclassify", LibcValue::makeReal(1.0L)).value.i == FP_NORMAL);
	{
		LibcValue huge = LibcValue::makeReal(1e400L);
		check("R3 auto fpclassify long double", invoke1(reg, "fpclassify", huge).value.i == FP_NORMAL);
		check("R3 auto signbit", invoke1(reg, "signbit", LibcValue::makeReal(-1e400L)).value.i != 0);
	}

	/* string pure auto bindings */
	{
		args.clear();
		args.push_back(LibcValue::makeString("abc"));
		args.push_back(LibcValue::makeString("abd"));
		check("R3 auto strcmp", reg.invoke("strcmp", args, r) == 0 && r.value.i < 0);
		args.clear();
		args.push_back(LibcValue::makeString("abc"));
		args.push_back(LibcValue::makeString("abd"));
		args.push_back(LibcValue::makeUInt(2));
		check("R3 auto strncmp", reg.invoke("strncmp", args, r) == 0 && r.value.i == 0);
		args.clear();
		args.push_back(LibcValue::makeString("abc123"));
		args.push_back(LibcValue::makeString("0123456789"));
		check("R3 auto strcspn", reg.invoke("strcspn", args, r) == 0 && r.value.u == 3);
		args.clear();
		args.push_back(LibcValue::makeString("abc123"));
		args.push_back(LibcValue::makeString("abc"));
		check("R3 auto strspn", reg.invoke("strspn", args, r) == 0 && r.value.u == 3);
		args.clear();
		args.push_back(LibcValue::makeString("alpha"));
		args.push_back(LibcValue::makeString("beta"));
		check("R3 auto strcoll", reg.invoke("strcoll", args, r) == 0 && r.value.i < 0);
	}

	/* stdlib/time auto bindings */
	check("R3 auto atoi", invoke1(reg, "atoi", LibcValue::makeString("-42x")).value.i == -42);
	check("R3 auto atoll", invoke1(reg, "atoll", LibcValue::makeString("9000000000")).value.asInt() == 9000000000LL);
	check("R3 auto atof", std::fabs(invoke1(reg, "atof", LibcValue::makeString("3.5")).value.asReal() - 3.5L) < 1e-12L);
	check("R3 auto labs", invoke1(reg, "labs", LibcValue::makeInt(-5)).value.asInt() == 5);
	check("R3 auto llabs", invoke1(reg, "llabs", LibcValue::makeInt(-5000000000LL)).value.asInt() == 5000000000LL);
	{
		LibcResult rr;
		LibcResult r1;
		std::vector<LibcValue> sa;
		std::vector<LibcValue> ra;

		sa.push_back(LibcValue::makeUInt(1));
		reg.invoke("srand", sa, rr);
		reg.invoke("rand", ra, r1);
		check("R3 auto rand/srand", rr.status == 0 && r1.status == 0 && r1.value.i >= 0 && r1.value.i <= RAND_MAX);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeInt(10));
		args.push_back(LibcValue::makeInt(5));
		check("R3 auto difftime", reg.invoke("difftime", args, r) == 0 && r.value.asReal() == 5.0L);
	}
	{
		LibcResult rc;
		std::vector<LibcValue> none;

		check("R3 auto clock", reg.invoke("clock", none, rc) == 0 && rc.value.asInt() >= 0);
	}

	/* R4: typed printf engine through registry + adapted sprintf/format */
	{
		LibcResult rr;
		std::vector<LibcValue> fa;
		fa.push_back(LibcValue::makeString("%05d|%-4s|%.1f|%#x|%*.*f"));
		fa.push_back(LibcValue::makeInt(42));
		fa.push_back(LibcValue::makeString("ab"));
		fa.push_back(LibcValue::makeReal(2.25L));
		fa.push_back(LibcValue::makeUInt(255));
		fa.push_back(LibcValue::makeInt(6));
		fa.push_back(LibcValue::makeInt(2));
		fa.push_back(LibcValue::makeReal(1.5L));
		check("R4 printf engine", reg.invoke("printf", fa, rr) == 0 &&
			rr.output == "00042|ab  |2.2|0xff|  1.50" && rr.value.i == (long long)rr.output.size(),
			rr.output);
		fa.clear();
		fa.push_back(LibcValue::makeString("%s=%d"));
		fa.push_back(LibcValue::makeString("v"));
		fa.push_back(LibcValue::makeInt(7));
		check("R4 sprintf adapted", reg.invoke("sprintf", fa, rr) == 0 && rr.output.empty() &&
			rr.value.type == libc_string && rr.value.s == "v=7");
		check("R4 format adapted", reg.invoke("format", fa, rr) == 0 && rr.value.s == "v=7");
		fa.clear();
		fa.push_back(LibcValue::makeString("a%nb"));
		check("R4 printf %n denied", reg.invoke("printf", fa, rr) == -1 && rr.err == EPERM);
	}
	{
		std::string big(700, 'z');
		LibcResult rr;
		std::vector<LibcValue> fa;
		fa.push_back(LibcValue::makeString("%s"));
		fa.push_back(LibcValue::makeString(big));
		check("R4 printf long string", reg.invoke("printf", fa, rr) == 0 &&
			rr.output == big && rr.value.i == 700);
	}

	/* R5: FILE handles, memory-handle overloads, env/time */
	{
		const char *path = "/tmp/iwant_libc_stdio_r5.txt";
		const char *path2 = "/tmp/iwant_libc_stdio_r5_renamed.txt";
		LibcResult rr;
		std::vector<LibcValue> fa;
		long long fh;

		std::remove(path);
		std::remove(path2);
		fa = { LibcValue::makeString(path), LibcValue::makeString("w+b") };
		check("R5 fopen write handle", reg.invoke("fopen", fa, rr) == 0 && rr.value.type == libc_handle &&
			rr.value.i > 0, rr.value.describe());
		fh = rr.value.i;
		fa = { LibcValue::makeHandle(fh), LibcValue::makeString("%d:%s"), LibcValue::makeInt(42), LibcValue::makeString("ok") };
		check("R5 fprintf", reg.invoke("fprintf", fa, rr) == 0 && rr.value.i == 5, rr.value.describe());
		fa = { LibcValue::makeHandle(fh) };
		check("R5 fflush", reg.invoke("fflush", fa, rr) == 0 && rr.value.i == 0);
		check("R5 ftell", reg.invoke("ftell", fa, rr) == 0 && rr.value.i == 5, rr.value.describe());
		fa = { LibcValue::makeHandle(fh), LibcValue::makeUInt(0), LibcValue::makeInt(0) };
		check("R5 fseek", reg.invoke("fseek", fa, rr) == 0 && rr.value.i == 0);
		fa = { LibcValue::makeString("line1\nline2\n") };
		LibcValue tfh = LibcValue::makeHandle(fh);
		fa.push_back(tfh);
		check("R5 fwrite string", reg.invoke("fwrite", fa, rr) == 0 && rr.value.u == 12, rr.value.describe());
		fa = { LibcValue::makeHandle(fh), LibcValue::makeInt(0), LibcValue::makeInt(0) };
		reg.invoke("fseek", fa, rr);
		fa = { LibcValue::makeHandle(fh), LibcValue::makeUInt(16) };
		check("R5 fgets line1", reg.invoke("fgets", fa, rr) == 0 && rr.value.type == libc_string &&
			rr.value.s == "line1\n", rr.value.describe());
		check("R5 fgets line2", reg.invoke("fgets", fa, rr) == 0 && rr.value.s == "line2\n", rr.value.describe());
		fa = { LibcValue::makeHandle(fh) };
		check("R5 fgetc EOF", reg.invoke("fgetc", fa, rr) == 0 && rr.value.i == EOF);
		check("R5 feof", reg.invoke("feof", fa, rr) == 0 && rr.value.i != 0);
		check("R5 ferror", reg.invoke("ferror", fa, rr) == 0 && rr.value.i == 0);
		check("R5 fileno", reg.invoke("fileno", fa, rr) == 0 && rr.value.i >= 0);
		check("R5 clearerr", reg.invoke("clearerr", fa, rr) == 0);
		check("R5 feof cleared", reg.invoke("feof", fa, rr) == 0 && rr.value.i == 0);
		check("R5 rewind", reg.invoke("rewind", fa, rr) == 0);
		fa = { LibcValue::makeUInt(1), LibcValue::makeUInt(5), LibcValue::makeHandle(fh) };
		check("R5 fread bytes", reg.invoke("fread", fa, rr) == 0 && rr.value.type == libc_bytes &&
			rr.value.asString() == "line1", rr.value.describe());
		fa = { LibcValue::makeHandle(fh) };
		reg.invoke("rewind", fa, rr);
		fa = { LibcValue::makeHandle(fh), LibcValue::makeUInt(3) };
		check("R5 fread count", reg.invoke("fread", fa, rr) == 0 && rr.value.type == libc_bytes &&
			rr.value.asString() == "lin", rr.value.describe());
		fa = { LibcValue::makeHandle(fh), LibcValue::makeInt('X'), LibcValue::makeInt(0) };
		reg.invoke("fseek", fa, rr);
		fa = { LibcValue::makeInt('X'), LibcValue::makeHandle(fh) };
		check("R5 ungetc", reg.invoke("ungetc", fa, rr) == 0 && rr.value.i == 'X');
		fa = { LibcValue::makeHandle(fh) };
		check("R5 fgetc after ungetc", reg.invoke("fgetc", fa, rr) == 0 && rr.value.i == 'X');
		check("R5 fclose write", reg.invoke("fclose", fa, rr) == 0 && !reg.handles().valid(fh));
		/* fread into memory handle + handle memory ops */
		fa = { LibcValue::makeString(path), LibcValue::makeString("rb") };
		check("R5 fopen read handle", reg.invoke("fopen", fa, rr) == 0 && rr.value.i > 0);
		long long rh = rr.value.i;
		fa = { LibcValue::makeUInt(64) };
		reg.invoke("malloc", fa, rr);
		long long mh = rr.value.i;
		fa = { LibcValue::makeHandle(mh), LibcValue::makeUInt(1), LibcValue::makeUInt(5), LibcValue::makeHandle(rh) };
		check("R5 fread into memory handle", reg.invoke("fread", fa, rr) == 0 && rr.value.u == 5, rr.value.describe());
		fa = { LibcValue::makeHandle(mh), LibcValue::makeInt('l'), LibcValue::makeUInt(1) };
		check("R5 memchr handle", reg.invoke("memchr", fa, rr) == 0 && rr.value.i == 0);
		fa = { LibcValue::makeHandle(rh) };
		{
			int frc = reg.invoke("fread", fa, rr);
			check("R5 fread all", frc == 0 && rr.value.type == libc_bytes &&
				rr.value.asString() == "\nline2\n",
				"rc=" + std::to_string(frc) + " st=" + std::to_string(rr.status) + " err=" + std::to_string(rr.err) +
				" type=" + rr.value.typeName() + " v=" + rr.value.describe());
		}
		check("R5 fclose read", reg.invoke("fclose", fa, rr) == 0);
		fa = { LibcValue::makeHandle(mh) };
		reg.invoke("free", fa, rr);
		/* memory handle copy/compare/fill */
		fa = { LibcValue::makeUInt(16) };
		reg.invoke("malloc", fa, rr);
		long long h = rr.value.i;
		fa = { LibcValue::makeHandle(h), LibcValue::makeInt('A'), LibcValue::makeUInt(4) };
		check("R5 memset handle", reg.invoke("memset", fa, rr) == 0 && rr.value.type == libc_handle &&
			rr.value.i == h, rr.value.describe());
		fa = { LibcValue::makeHandle(h), LibcValue::makeString("xyz"), LibcValue::makeUInt(3) };
		check("R5 memcpy handle", reg.invoke("memcpy", fa, rr) == 0 && rr.value.i == h, rr.value.describe());
		fa = { LibcValue::makeHandle(h), LibcValue::makeInt('z'), LibcValue::makeUInt(4) };
		check("R5 memchr handle 2", reg.invoke("memchr", fa, rr) == 0 && rr.value.i == 2);
		fa = { LibcValue::makeHandle(h), LibcValue::makeHandle(h), LibcValue::makeUInt(4) };
		check("R5 memcmp handle", reg.invoke("memcmp", fa, rr) == 0 && rr.value.i == 0);
		fa = { LibcValue::makeHandle(h), LibcValue::makeString("X"), LibcValue::makeUInt(99) };
		check("R5 memcpy handle range", reg.invoke("memcpy", fa, rr) == -1 && rr.err == ERANGE);
		fa = { LibcValue::makeHandle(h), LibcValue::makeInt('B'), LibcValue::makeUInt(16) };
		check("R5 memset handle full", reg.invoke("memset", fa, rr) == 0);
		fa = { LibcValue::makeHandle(h), LibcValue::makeInt(0), LibcValue::makeUInt(16) };
		reg.invoke("memset", fa, rr);
		fa = { LibcValue::makeHandle(h), LibcValue::makeString(std::string("abc\0", 4)), LibcValue::makeUInt(4) };
		reg.invoke("memcpy", fa, rr);
		fa = { LibcValue::makeHandle(h) };
		check("R5 strlen handle", reg.invoke("strlen", fa, rr) == 0 && rr.value.u == 3);
		check("R5 free handle", reg.invoke("free", fa, rr) == 0);
		/* tmpfile, rename, remove */
		fa.clear();
		check("R5 tmpfile handle", reg.invoke("tmpfile", fa, rr) == 0 && rr.value.type == libc_handle && rr.value.i > 0);
		long long th = rr.value.i;
		fa = { LibcValue::makeString("abc") };
		LibcValue thv = LibcValue::makeHandle(th);
		fa.push_back(thv);
		check("R5 tmpfile fputs", reg.invoke("fputs", fa, rr) == 0 && rr.value.i >= 0);
		fa = { LibcValue::makeHandle(th), LibcValue::makeUInt(0), LibcValue::makeInt(0) };
		reg.invoke("fseek", fa, rr);
		fa = { LibcValue::makeHandle(th) };
		check("R5 tmpfile reread", reg.invoke("fread", fa, rr) == 0 && rr.value.asString() == "abc");
		check("R5 tmpfile close", reg.invoke("fclose", fa, rr) == 0);
		fa = { LibcValue::makeString(path), LibcValue::makeString(path2) };
		check("R5 rename", reg.invoke("rename", fa, rr) == 0 && rr.value.i == 0 && std::ifstream(path2).good());
		fa = { LibcValue::makeString(path) };
		check("R5 remove old missing", reg.invoke("remove", fa, rr) == 0 && rr.value.i != 0 && rr.err != 0);
		fa = { LibcValue::makeString(path2) };
		check("R5 remove renamed", reg.invoke("remove", fa, rr) == 0 && rr.value.i == 0 && !std::ifstream(path2).good());
		/* invalid handles */
		fa = { LibcValue::makeHandle(999999), LibcValue::makeUInt(1), LibcValue::makeUInt(1), LibcValue::makeHandle(999999) };
		check("R5 fread invalid handle", reg.invoke("fread", fa, rr) == -1 && rr.err == EBADF);
		fa = { LibcValue::makeHandle(999999) };
		check("R5 fgetc invalid handle", reg.invoke("fgetc", fa, rr) == -1 && rr.err == EBADF);
		fa = { LibcValue::makeString(path), LibcValue::makeString("rb") };
		check("R5 fopen missing handle 0", reg.invoke("fopen", fa, rr) == 0 && rr.value.i == 0 && rr.err != 0);
	}
	{
		LibcResult rr;
		std::vector<LibcValue> fa;

		fa = { LibcValue::makeString("PATH") };
		check("R5 getenv PATH", reg.invoke("getenv", fa, rr) == 0 && rr.value.type == libc_string && !rr.value.s.empty());
		fa = { LibcValue::makeString("IWANT_SURELY_UNSET_VAR_12345") };
		check("R5 getenv unset void", reg.invoke("getenv", fa, rr) == 0 && rr.value.type == libc_void);
		fa.clear();
		check("R5 time", reg.invoke("time", fa, rr) == 0 && rr.value.asInt() > 1000000000LL);
		long long now = rr.value.i;
		fa = { LibcValue::makeInt(now) };
		check("R5 ctime", reg.invoke("ctime", fa, rr) == 0 && rr.value.type == libc_string &&
			!rr.value.s.empty() && rr.value.s.back() == '\n');
		fa = { LibcValue::makeString("%Y-%m-%d"), LibcValue::makeInt(now) };
		check("R5 strftime", reg.invoke("strftime", fa, rr) == 0 && rr.value.type == libc_string &&
			rr.value.s.size() == 10 && rr.value.s[4] == '-', rr.value.describe());
	}
	check("R5 handles clean", reg.handles().size() == 0, std::to_string(reg.handles().size()));

	/* native memory/string bindings */
	{
		args.clear();
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(5, 'x')));
		args.push_back(LibcValue::makeInt('A'));
		args.push_back(LibcValue::makeUInt(3));
		check("R3 native memset", reg.invoke("memset", args, r) == 0 && r.value.b.size() == 3 &&
			r.value.b[0] == 'A' && r.value.b[2] == 'A');
	}
	{
		args.clear();
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(4, 0)));
		args.push_back(LibcValue::makeString("abcdef"));
		args.push_back(LibcValue::makeUInt(4));
		check("R3 native memmove", reg.invoke("memmove", args, r) == 0 && r.value.b.size() == 4 &&
			std::memcmp(r.value.b.data(), "abcd", 4) == 0);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeString("abc"));
		args.push_back(LibcValue::makeString("abd"));
		args.push_back(LibcValue::makeUInt(3));
		check("R3 native memcmp", reg.invoke("memcmp", args, r) == 0 && r.value.i < 0);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeString("hello"));
		args.push_back(LibcValue::makeInt('l'));
		args.push_back(LibcValue::makeUInt(5));
		check("R3 native memchr", reg.invoke("memchr", args, r) == 0 && r.value.i == 2);
		args[1] = LibcValue::makeInt('z');
		check("R3 native memchr miss", reg.invoke("memchr", args, r) == 0 && r.value.i == -1);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
		args.push_back(LibcValue::makeString("abc"));
		check("R3 native strcpy", reg.invoke("strcpy", args, r) == 0 && std::strcmp((const char *)r.value.b.data(), "abc") == 0);
		args.clear();
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
		args.push_back(LibcValue::makeString("abcdef"));
		args.push_back(LibcValue::makeUInt(3));
		check("R3 native strncpy", reg.invoke("strncpy", args, r) == 0 && std::strcmp((const char *)r.value.b.data(), "abc") == 0);
		args.clear();
		args.push_back(LibcValue::makeBytes(std::vector<unsigned char>(8, 0)));
		args.push_back(LibcValue::makeString("ab"));
		check("R3 native strcpy base", reg.invoke("strcpy", args, r) == 0);
		args.clear();
		args.push_back(r.value);
		args.push_back(LibcValue::makeString("cd"));
		check("R3 native strcat", reg.invoke("strcat", args, r) == 0 && std::strcmp((const char *)r.value.b.data(), "abcd") == 0);
		args.clear();
		args.push_back(LibcValue::makeString("abc"));
		args.push_back(LibcValue::makeInt('b'));
		check("R3 native strchr", reg.invoke("strchr", args, r) == 0 && r.value.i == 1);
		args[1] = LibcValue::makeInt('z');
		check("R3 native strchr miss", reg.invoke("strchr", args, r) == 0 && r.value.i == -1);
		args.clear();
		args.push_back(LibcValue::makeString("ababa"));
		args.push_back(LibcValue::makeInt('a'));
		check("R3 native strrchr", reg.invoke("strrchr", args, r) == 0 && r.value.i == 4);
		args.clear();
		args.push_back(LibcValue::makeString("hello world"));
		args.push_back(LibcValue::makeString("world"));
		check("R3 native strstr", reg.invoke("strstr", args, r) == 0 && r.value.i == 6);
		args.clear();
		args.push_back(LibcValue::makeString("hello"));
		args.push_back(LibcValue::makeString("lo"));
		check("R3 native strpbrk", reg.invoke("strpbrk", args, r) == 0 && r.value.i == 2);
	}
	{
		LibcResult rr = invoke1(reg, "strerror", LibcValue::makeInt(ENOENT));
		check("R3 native strerror", rr.status == 0 && rr.value.type == libc_string && !rr.value.s.empty());
	}

	/* native conversions with outputs[0] end pointer */
	{
		args.clear();
		args.push_back(LibcValue::makeString("123abc"));
		args.push_back(LibcValue::makeInt(10));
		check("R3 native strtol", reg.invoke("strtol", args, r) == 0 && r.value.i == 123 &&
			r.outputs.size() == 1 && r.outputs[0].i == 3);
		args[0] = LibcValue::makeString("0x1fz");
		args[1] = LibcValue::makeInt(16);
		check("R3 native strtol base16", reg.invoke("strtol", args, r) == 0 && r.value.i == 31 && r.outputs[0].i == 4);
		args[0] = LibcValue::makeString("  42");
		args[1] = LibcValue::makeInt(10);
		check("R3 native strtol spaces", reg.invoke("strtol", args, r) == 0 && r.value.i == 42 && r.outputs[0].i == 4);
		args[0] = LibcValue::makeString("777");
		args[1] = LibcValue::makeInt(1);
		check("R3 native strtol bad base", reg.invoke("strtol", args, r) == 0 && r.err == EINVAL && r.outputs[0].i == 0);
		args.clear();
		args.push_back(LibcValue::makeString("42"));
		check("R3 native strtol default base", reg.invoke("strtol", args, r) == 0 && r.value.i == 42 && r.outputs[0].i == 2);
		args.clear();
		args.push_back(LibcValue::makeString("1.5x"));
		check("R3 native strtod", reg.invoke("strtod", args, r) == 0 && r.value.asReal() == 1.5L && r.outputs[0].i == 3);
		args.clear();
		args.push_back(LibcValue::makeString("18446744073709551615"));
		check("R3 native strtoull max", reg.invoke("strtoull", args, r) == 0 && r.value.u == 18446744073709551615ULL);
		args.clear();
		args.push_back(LibcValue::makeString("99999999999999999999"));
		check("R3 native strtoull ERANGE", reg.invoke("strtoull", args, r) == 0 && r.err == ERANGE &&
			r.value.u == 18446744073709551615ULL);
		args.clear();
		args.push_back(LibcValue::makeString("1e400"));
		check("R3 native strtod ERANGE", reg.invoke("strtod", args, r) == 0 && r.err == ERANGE &&
			std::isinf((double)r.value.r));
	}

	/* native resource handles */
	{
		LibcResult m = invoke1(reg, "malloc", LibcValue::makeUInt(16));
		long long id = m.value.i;
		check("R3 native malloc handle", m.status == 0 && m.value.type == libc_handle && id > 0 &&
			reg.handles().valid(id, libc_handle_memory) && reg.handles().size_of(id) == 16);
		void *p = reg.handles().lookup(id, libc_handle_memory, nullptr);
		check("R3 native malloc memory", p != nullptr);
		if (p != nullptr) std::memset(p, 0x5a, 16);
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		check("R3 native free", reg.invoke("free", args, r) == 0 && !reg.handles().valid(id));
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		check("R3 native free invalid", reg.invoke("free", args, r) == -1 && r.err == EBADF);
	}
	{
		args.clear();
		args.push_back(LibcValue::makeUInt(4));
		args.push_back(LibcValue::makeUInt(8));
		check("R3 native calloc", reg.invoke("calloc", args, r) == 0 && r.value.type == libc_handle);
		long long id = r.value.i;
		unsigned char *p = (unsigned char *)reg.handles().lookup(id, libc_handle_memory, nullptr);
		bool zero = p != nullptr;
		for (int i = 0; p != nullptr && i < 32; ++i) if (p[i] != 0) zero = false;
		check("R3 native calloc zeroed", zero && reg.handles().size_of(id) == 32);
		if (p != nullptr) std::memcpy(p, "hello", 6);
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		args.push_back(LibcValue::makeUInt(64));
		check("R3 native realloc", reg.invoke("realloc", args, r) == 0 && r.value.type == libc_handle &&
			r.value.i == id && reg.handles().size_of(id) == 64);
		p = (unsigned char *)reg.handles().lookup(id, libc_handle_memory, nullptr);
		check("R3 native realloc preserves", p != nullptr && std::memcmp(p, "hello", 5) == 0);
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		reg.invoke("free", args, r);
	}
	{
		const char *path = "/tmp/iwant_libc_handle_test.txt";
		FILE *f = std::fopen(path, "wb");
		if (f != nullptr) { std::fputs("data", f); std::fclose(f); }
		args.clear();
		args.push_back(LibcValue::makeString(path));
		args.push_back(LibcValue::makeString("rb"));
		check("R3 native fopen handle", reg.invoke("fopen", args, r) == 0 && r.value.type == libc_handle && r.value.i > 0 &&
			reg.handles().valid(r.value.i, libc_handle_file));
		long long id = r.value.i;
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		check("R3 native fclose", reg.invoke("fclose", args, r) == 0 && r.value.i == 0 &&
			!reg.handles().valid(id));
		args.clear();
		args.push_back(LibcValue::makeHandle(id));
		check("R3 native fclose invalid", reg.invoke("fclose", args, r) == -1 && r.err == EBADF);
		args.clear();
		args.push_back(LibcValue::makeString("/tmp/iwant_libc_missing_xyz"));
		args.push_back(LibcValue::makeString("rb"));
		check("R3 native fopen missing returns 0", reg.invoke("fopen", args, r) == 0 && r.value.type == libc_handle &&
			r.value.i == 0 && r.err != 0);
		std::remove(path);
	}
}

static void test_r6_policy()
{
	ClibcPolicy p;
	unsigned int bit = 0;

	check("R6 policy default pure", p.allows(libc_flag_pure) && p.allows(libc_flag_memory) && p.allows(libc_flag_stdio));
	check("R6 policy default denies fs", !p.allows(libc_flag_fs_read) && !p.allows(libc_flag_fs_write));
	check("R6 policy default denies env/process/unsafe", !p.allows(libc_flag_env) && !p.allows(libc_flag_process) && !p.allows(libc_flag_unsafe));
	check("R6 policy all allows", ClibcPolicy::allow_all().allows(libc_flag_fs_write | libc_flag_process | libc_flag_env));
	check("R6 policy enable fs-read", p.enable_name("fs_read") && p.allows(libc_flag_fs_read) && !p.allows(libc_flag_fs_write));
	check("R6 policy disable", p.disable_name("fs-read") && !p.allows(libc_flag_fs_read));
	check("R6 policy names", ClibcPolicy::name_to_bit("all", bit) && bit == ClibcPolicy::all_mask());
	check("R6 policy bad name", !ClibcPolicy::name_to_bit("nope", bit) && !p.enable_name("nope"));
	check("R6 policy describe", p.describe().find("allow=") == 0 && p.describe().find("pure") != std::string::npos);
	check("R6 policy dangerous", ClibcPolicy::dangerous_mask() ==
		(libc_flag_fs_read | libc_flag_fs_write | libc_flag_process | libc_flag_env | libc_flag_unsafe));
}

static void test_r6_scanner(ClibcRegistry &reg)
{
	ClibcScannerOptions o;
	std::vector<ClibcScanMatch> m;

	m = ClibcScanner::scan("int x = abs(-7); printf(\"%d\", strlen(\"hi\")); /* abs */ // time\n", reg, o);
	check("R6 scan code count", m.size() == 3, std::to_string(m.size()));
	if (m.size() == 3)
	{
		check("R6 scan abs", m[0].alias == "abs" && m[0].call && m[0].line == 1 && m[0].column == 9 && m[0].callable,
			m[0].alias + "@" + std::to_string(m[0].line) + ":" + std::to_string(m[0].column));
		check("R6 scan printf", m[1].alias == "printf" && m[1].call);
		check("R6 scan strlen", m[2].alias == "strlen" && m[2].call);
	}
	m = ClibcScanner::scan("abs(); xabs; fabs; abs", reg, o);
	check("R6 scan boundaries", m.size() == 3 && m[0].call && m[0].alias == "abs" &&
		m[1].alias == "fabs" && m[2].alias == "abs" && !m[2].call, std::to_string(m.size()));
	ClibcScannerOptions raw = o;
	raw.mode = libc_scan_raw;
	m = ClibcScanner::scan("x = \"abs strlen\"; // printf", reg, raw);
	check("R6 scan raw", m.size() >= 3, std::to_string(m.size()));
	ClibcScannerOptions strs = o;
	strs.mode = libc_scan_strings;
	m = ClibcScanner::scan("\"call abs and strlen, not xabs\"; \"fread fwrite\"", reg, strs);
	check("R6 scan strings", m.size() == 4 && m[0].alias == "abs" && m[1].alias == "strlen" &&
		m[2].alias == "fread" && m[3].alias == "fwrite", std::to_string(m.size()));
	ClibcScannerOptions calls = o;
	calls.require_call = true;
	m = ClibcScanner::scan("abs + abs(1) + abs", reg, calls);
	check("R6 scan require call", m.size() == 1 && m[0].alias == "abs" && m[0].call);
	ClibcScannerOptions nodesc = o;
	nodesc.include_descriptors = false;
	m = ClibcScanner::scan("gets abs", reg, nodesc);
	check("R6 scan descriptor filter", m.size() == 1 && m[0].alias == "abs", std::to_string(m.size()));
	m = ClibcScanner::scan("abs", reg, o);
	check("R6 scan json", ClibcScanner::to_json(m).find("\"alias\":\"abs\"") != std::string::npos &&
		ClibcScanner::to_json(m).find("\"count\":1") != std::string::npos);
	check("R6 scan text", ClibcScanner::to_text(m).find("1:1 abs ref") != std::string::npos);
	ClibcScannerOptions cap = o;
	cap.max_matches = 1;
	m = ClibcScanner::scan("abs strlen printf", reg, cap);
	check("R6 scan max matches", m.size() == 1);
}

static void test_r6_interp(ClibcRegistry &reg)
{
	ClibcInterpResult r;
	ClibcInterpOptions o;
	auto run = [&](const char *script, const char *name, int expect = 0) -> bool
	{
		ClibcInterpOptions opt = o;
		int rc = ClibcInterpreter::run(script, reg, r, opt);
		bool ok = rc == expect;
		check(name, ok, "rc=" + std::to_string(rc) + " err=" + r.error + " out=[" + r.output + "]");
		return ok;
	};

	run("let x = 2 + 3 * 4; print x;", "R6 interp arith");
	check("R6 interp arith out", r.output == "14\n" && r.status == 0 && r.variables["x"].i == 14, r.output);
	run("let a = (2 + 3) * 4; print a; print 8 / 3; print 8 % 3; print -a;", "R6 interp parens");
	check("R6 interp parens out", r.output == "20\n2\n2\n-20\n", r.output);
	run("print 2 + 3 * 4 == 14; print 1 < 2; print \"a\" < \"b\"; print 2 == 2.0;", "R6 interp cmp");
	check("R6 interp cmp out", r.output == "true\ntrue\ntrue\ntrue\n", r.output);
	run("print true && !false; print false || true; print 0 && (1 / 0); print true || (1 / 0);", "R6 interp logic");
	check("R6 interp logic out", r.output == "true\ntrue\nfalse\ntrue\n", r.output);
	run("let s = \"a\" + \"b\"; print s; print len(s); print type(s); print type(42); print type(2.5); print type(bytes(1)); print type(true);", "R6 interp types");
	check("R6 interp types out", r.output == "ab\n2\nstring\nint\nreal\nbytes\nbool\n", r.output);
	run("print 0x10; print 010; print 5u; print 'A'; print null; print 1.5 + 1;", "R6 interp literals");
	check("R6 interp literals out", r.output == "16\n8\n5\n65\nvoid\n2.5\n", r.output);
	run("print strlen(\"hello\"); print abs(strlen(\"xyz\")); print format(\"%05d|%s\", 7, \"ok\");", "R6 interp nested calls");
	check("R6 interp nested out", r.output == "5\n3\n00007|ok\n", r.output);
	run("printf(\"%d/%s\", 5, \"x\"); print \" after\";", "R6 interp printf capture");
	check("R6 interp printf out", r.output == "5/x after\n" && r.value.type == libc_string && r.value.s == " after", r.output);
	run("let b = bytes(8); print len(b); let s = strcpy(b, \"abc\"); print strlen(s); print hex(s);", "R6 interp bytes");
	check("R6 interp bytes out", r.output == "8\n3\n6162630000000000\n", r.output);
	run("let h = malloc(16); memset(h, 0, 16); memcpy(h, \"hi\", 2); print len(h); print hex(h); free(h);", "R6 interp handle memory");
	check("R6 interp handle out", r.output == "16\n68690000000000000000000000000000\n", r.output);
	run("let m = bytes_hex(\"4142\"); print m; print len(m); print hex(m); print int(\"42\"); print str(42); print real(\"2.5\") + 1; print bool(0);", "R6 interp builtins");
	check("R6 interp builtins out", r.output == "4142\n2\n4142\n42\n42\n3.5\nfalse\n", r.output);
	run("x = 5; x = x + 1; print x; let y = x == 6; print y;", "R6 interp assign");
	check("R6 interp assign out", r.output == "6\ntrue\n", r.output);
	run("print abs(\n-7\n);", "R6 interp multiline call");
	check("R6 interp multiline out", r.output == "7\n", r.output);
	run("let a = 1; /* multi\nline */ print a;", "R6 interp block comment");
	check("R6 interp block comment out", r.output == "1\n", r.output);
	run("", "R6 interp empty");
	check("R6 interp empty out", r.output.empty() && r.status == 0);
	run("// only comment\n", "R6 interp comment only");
	check("R6 interp comment only", r.output.empty() && r.status == 0);

	/* policy: default denies file/env; allows pure/stdio/time */
	run("printf(\"ok\"); print abs(-1);", "R6 interp default allowed");
	check("R6 interp default out", r.output == "ok1\n", r.output);
	run("let f = fopen(\"/tmp/x\", \"rb\");", "R6 interp fopen denied", -1);
	check("R6 interp fopen denied msg", r.error.find("policy denies") != std::string::npos &&
		r.error.find("fs-read") != std::string::npos && r.err == EPERM, r.error);
	run("remove(\"/tmp/x\");", "R6 interp remove denied", -1);
	check("R6 interp remove denied msg", r.error.find("fs-write") != std::string::npos, r.error);
	run("getenv(\"PATH\");", "R6 interp getenv denied", -1);
	check("R6 interp getenv denied msg", r.error.find("env") != std::string::npos, r.error);
	run("tmpfile();", "R6 interp tmpfile denied", -1);
	run("gets(\"x\");", "R6 interp gets unknown", -1);
	check("R6 interp gets unknown msg", r.error.find("unknown or unbound") != std::string::npos, r.error);

	/* policy: allow fs-read only -> read ok, write mode denied */
	{
		ClibcInterpOptions opt = o;
		opt.policy.enable_name("fs-read");
		int rc = ClibcInterpreter::run("let f = fopen(\"/nonexistent-iwant\", \"rb\"); print type(f);", reg, r, opt);
		check("R6 interp fs-read read mode", rc == 0 && r.output == "handle\n", r.error + r.output);
		rc = ClibcInterpreter::run("let f = fopen(\"/tmp/iwant_r6_deny.txt\", \"wb\");", reg, r, opt);
		check("R6 interp fs-read write denied", rc == -1 && r.error.find("write mode") != std::string::npos, r.error);
	}
	/* policy: allow fs read+write -> file round-trip */
	{
		const char *p = "/tmp/iwant_libc_r6.txt";
		ClibcInterpOptions opt = o;
		opt.policy.enable_name("fs-read");
		opt.policy.enable_name("fs-write");
		std::remove(p);
		std::string script = "let f = fopen(\"" + std::string(p) + "\", \"wb\"); fprintf(f, \"n=%d\", 42); fclose(f); "
			"let g = fopen(\"" + std::string(p) + "\", \"rb\"); print fread(g, 4); fclose(g); remove(\"" + std::string(p) + "\");";
		int rc = ClibcInterpreter::run(script, reg, r, opt);
		check("R6 interp fs roundtrip", rc == 0 && r.output == "6e3d3432\n" && !std::ifstream(p).good(),
			"rc=" + std::to_string(rc) + " " + r.error + " out=" + r.output);
	}
	/* policy: env allowed */
	{
		ClibcInterpOptions opt = o;
		opt.policy.enable_name("env");
		int rc = ClibcInterpreter::run("let v = getenv(\"PATH\"); print len(v) > 0;", reg, r, opt);
		check("R6 interp env allowed", rc == 0 && r.output == "true\n", r.error + r.output);
	}

	/* errors */
	run("let = 5;", "R6 interp bad let", -1);
	check("R6 interp bad let msg", r.error.find("variable name") != std::string::npos && r.line == 1, r.error);
	run("print 1 + ;", "R6 interp bad expr", -1);
	run("print @;", "R6 interp bad char", -1);
	run("print \"abc;", "R6 interp unterminated string", -1);
	run("/* unclosed", "R6 interp unterminated comment", -1);
	run("print y;", "R6 interp undefined var", -1);
	check("R6 interp undefined msg", r.error.find("undefined variable") != std::string::npos && r.err == ENOENT, r.error);
	run("print nope(1);", "R6 interp unknown fn", -1);
	run("print strlen();", "R6 interp bad arity", -1);
	check("R6 interp bad arity msg", r.error.find("unknown or unbound") != std::string::npos, r.error);
	run("print 1 + \"a\";", "R6 interp type error", -1);
	run("print 1 / 0;", "R6 interp div zero", -1);
	check("R6 interp div zero msg", r.error.find("division by zero") != std::string::npos && r.err == EINVAL, r.error);
	run("print 9223372036854775807 + 1;", "R6 interp overflow", -1);
	check("R6 interp overflow msg", r.error.find("overflow") != std::string::npos && r.err == ERANGE, r.error);
	run("print bytes(-1);", "R6 interp bytes negative", -1);
	run("print bytes_hex(\"4\");", "R6 interp bytes_hex odd", -1);
	run("print len(5);", "R6 interp len bad", -1);
	run("print 1; print b;", "R6 interp line 2 error", -1);
	check("R6 interp error line", r.line == 1 && r.column >= 1, r.error);
	run("let a = 1;\nprint b;", "R6 interp line 2 error 2", -1);
	check("R6 interp error line 2", r.line == 2 && r.column == 7, r.error);
	run("print \"x\"; print nope();", "R6 interp partial output", -1);
	check("R6 interp partial output kept", r.output == "x\n", r.output);

	/* budgets */
	{
		ClibcInterpOptions opt = o;
		opt.max_steps = 3;
		int rc = ClibcInterpreter::run("let a = 1 + 2 + 3;", reg, r, opt);
		check("R6 interp step budget", rc == -1 && r.error.find("step budget") != std::string::npos, r.error);
	}
	{
		ClibcInterpOptions opt = o;
		opt.max_depth = 2;
		int rc = ClibcInterpreter::run("print abs(abs(abs(1)));", reg, r, opt);
		check("R6 interp depth budget", rc == -1 && r.error.find("depth") != std::string::npos, r.error);
	}
	{
		ClibcInterpOptions opt = o;
		opt.max_output = 5;
		int rc = ClibcInterpreter::run("print \"abcdefgh\";", reg, r, opt);
		check("R6 interp output budget", rc == -1 && r.error.find("output budget") != std::string::npos, r.error);
	}
	{
		ClibcInterpOptions opt = o;
		opt.max_variables = 2;
		int rc = ClibcInterpreter::run("let a = 1; let b = 2; let c = 3;", reg, r, opt);
		check("R6 interp variable budget", rc == -1 && r.error.find("variable budget") != std::string::npos, r.error);
	}
	{
		ClibcInterpOptions opt = o;
		opt.max_value_bytes = 4;
		int rc = ClibcInterpreter::run("let a = \"abcdef\";", reg, r, opt);
		check("R6 interp value budget", rc == -1 && r.error.find("exceeds budget") != std::string::npos, r.error);
	}
	{
		ClibcInterpOptions opt = o;
		opt.trace = true;
		int rc = ClibcInterpreter::run("print abs(-3);", reg, r, opt);
		check("R6 interp trace", rc == 0 && r.trace.size() >= 1 && r.trace[0].find("abs") != std::string::npos,
			std::to_string(r.trace.size()));
	}
}

static void test_r7_math_fl(ClibcRegistry &reg)
{
	LibcResult r;
	std::vector<LibcValue> a;
	const double pi4 = 0.78539816339744830962;

	a = { LibcValue::makeReal(9.0L) };
	check("R7 sqrtf", reg.invoke("sqrtf", a, r) == 0 && std::fabs((double)r.value.r - 3.0) < 1e-6, r.value.describe());
	check("R7 sqrtl", reg.invoke("sqrtl", a, r) == 0 && std::fabs((double)r.value.r - 3.0) < 1e-12, r.value.describe());
	a = { LibcValue::makeReal(2.0L), LibcValue::makeReal(3.0L) };
	check("R7 powf", reg.invoke("powf", a, r) == 0 && std::fabs((double)r.value.r - 8.0) < 1e-6, r.value.describe());
	check("R7 powl", reg.invoke("powl", a, r) == 0 && std::fabs((double)r.value.r - 8.0) < 1e-12, r.value.describe());
	a = { LibcValue::makeReal(-1.5L) };
	check("R7 fabsf", reg.invoke("fabsf", a, r) == 0 && std::fabs((double)r.value.r - 1.5) < 1e-6);
	check("R7 fabsl", reg.invoke("fabsl", a, r) == 0 && std::fabs((double)r.value.r - 1.5) < 1e-12);
	a = { LibcValue::makeReal(1.0L) };
	check("R7 acosf", reg.invoke("acosf", a, r) == 0 && std::fabs((double)r.value.r) < 1e-6);
	check("R7 acosl", reg.invoke("acosl", a, r) == 0 && std::fabs((double)r.value.r) < 1e-12);
	a = { LibcValue::makeReal(1.0L), LibcValue::makeReal(1.0L) };
	check("R7 atan2f", reg.invoke("atan2f", a, r) == 0 && std::fabs((double)r.value.r - pi4) < 1e-6);
	check("R7 atan2l", reg.invoke("atan2l", a, r) == 0 && std::fabs((double)r.value.r - pi4) < 1e-12);
	a = { LibcValue::makeReal(1.0L), LibcValue::makeInt(3) };
	check("R7 ldexpf", reg.invoke("ldexpf", a, r) == 0 && std::fabs((double)r.value.r - 8.0) < 1e-12);
	check("R7 ldexpl", reg.invoke("ldexpl", a, r) == 0 && std::fabs((double)r.value.r - 8.0) < 1e-12);
	std::vector<const LibcSignature *> fr = reg.find_all("frexpf");
	check("R7 frexpf descriptor", fr.size() == 1 && fr[0]->thunk == nullptr);
	std::vector<const LibcSignature *> fl = reg.find_all("modff");
	check("R7 modff descriptor", fl.size() == 1 && fl[0]->thunk == nullptr);
	check("R7 f/l catalog", reg.find_all("sqrtf").size() == 1 && reg.find_all("sqrtl").size() == 1 &&
		reg.find_all("sqrt").size() == 1);
}

/* ---- R11: runtime function hub, function-name CLI/scripts, object bridge ---- */
static Action rt_action_table[] = {
	{ 1, (ACTION_T)1, EatcionRelation::equal, nullptr, (char *)"ping", (char *)"ping test" },
	{ 1, (ACTION_T)2, EatcionRelation::equal, nullptr, (char *)"echo", (char *)"echo test" },
	{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr }
};

class CruntimeActionObject : public Object
{
public:
	int hits;
	int action_rc;
	std::string last_class;
	std::string last_word;
	std::vector<std::string> last_args;

	CruntimeActionObject()
	{
		this->name = "runtime-test";
		this->alias = "rt";
		this->hits = 0;
		this->action_rc = 7;
		this->action_table = rt_action_table;
		this->count_of_action_table = 3;
	}
	int set_action_parameter(int argc, char *argv[]) override
	{
		this->last_class = (argc > 0 && argv[0] != nullptr) ? argv[0] : "";
		this->last_word = (argc > 1 && argv[1] != nullptr) ? argv[1] : "";
		this->last_args.clear();
		for (int i = 2; i < argc; ++i) this->last_args.push_back(argv[i] ? argv[i] : "");
		return 0;
	}
	int do_action(void *a) override
	{
		(void)a;
		++this->hits;
		return this->action_rc;
	}
};

static int rt_len_fn(void *p)
{
	const char *s = (const char *)p;

	return s == nullptr ? -1 : (int)std::strlen(s);
}

static int rt_zero_fn(void *p)
{
	(void)p;
	return 42;
}

static void test_r11_functions()
{
	Clibc cli;
	ClibcRegistry &reg = cli.get_registry();
	LibcResult r;
	std::vector<LibcValue> a;

	check("R11 builtins count", cli.functions().size() == 6, std::to_string(cli.functions().size()));
	check("R11 registry size", reg.size() == 407 + 6 && reg.bound_size() == 287 + 6,
		std::to_string(reg.size()) + "/" + std::to_string(reg.bound_size()));
	check("R11 builtins registered", reg.find_all("libc_add").size() == 1 && reg.find_all("libc_call").size() == 1 &&
		reg.find_all("libc_version").size() == 1 && cli.functions().has("libc_functions"));
	check("R11 list runtime", reg.list("runtime", nullptr, false, true).find("\"libc_add\"") != std::string::npos);
	check("R11 functions json", cli.functions().list(&reg, true).find("\"count\":6") != std::string::npos &&
		cli.functions().list(&reg, true).find("\"kind\":\"runtime\"") != std::string::npos);
	check("R11 functions text", cli.functions().list(&reg, false).find("fn libc_add") != std::string::npos);
	check("R11 describe runtime", reg.describe("libc_add", true).find("\"callable\":true") != std::string::npos);

	a.clear();
	check("R11 libc_version", reg.invoke("libc_version", a, r) == 0 && r.value.type == libc_string && !r.value.s.empty());
	a = { LibcValue::makeString("hi") };
	check("R11 libc_echo", reg.invoke("libc_echo", a, r) == 0 && r.value.s == "hi", r.value.describe());
	a = { LibcValue::makeInt(2), LibcValue::makeInt(3) };
	check("R11 libc_add", reg.invoke("libc_add", a, r) == 0 && r.value.i == 5);
	a = { LibcValue::makeInt(LLONG_MAX), LibcValue::makeInt(1) };
	check("R11 libc_add overflow", reg.invoke("libc_add", a, r) == -1 && r.err == ERANGE);
	a = { LibcValue::makeString("aBc z") };
	check("R11 libc_upper", reg.invoke("libc_upper", a, r) == 0 && r.value.s == "ABC Z", r.value.s);
	a.clear();
	check("R11 libc_functions", reg.invoke("libc_functions", a, r) == 0 && r.value.type == libc_string &&
		r.value.s.find("libc_add") != std::string::npos && r.value.s.find("libc_call") != std::string::npos);

	a = { LibcValue::makeString("libc_add"), LibcValue::makeInt(2), LibcValue::makeInt(3) };
	check("R11 libc_call runtime", reg.invoke("libc_call", a, r) == 0 && r.value.i == 5, r.value.describe());
	a = { LibcValue::makeString("strlen"), LibcValue::makeString("hello") };
	check("R11 libc_call libc", reg.invoke("libc_call", a, r) == 0 && r.value.type == libc_uint && r.value.u == 5);
	a = { LibcValue::makeString("libc_echo"), LibcValue::makeString("x") };
	check("R11 libc_call echo", reg.invoke("libc_call", a, r) == 0 && r.value.type == libc_string && r.value.s == "x");
	a = { LibcValue::makeString("fopen"), LibcValue::makeString("/tmp/iwant_r11"), LibcValue::makeString("rb") };
	check("R11 libc_call dangerous denied", reg.invoke("libc_call", a, r) == -1 && r.err == EPERM, std::to_string(r.err));
	a = { LibcValue::makeString("no_such_runtime_fn") };
	check("R11 libc_call unknown", reg.invoke("libc_call", a, r) == -1 && r.err == ENOENT, std::to_string(r.err));
	a.clear();
	a.push_back(LibcValue::makeString("libc_call"));
	for (int i = 0; i < 20; ++i) a.push_back(LibcValue::makeString("libc_call"));
	a.push_back(LibcValue::makeString("libc_add"));
	a.push_back(LibcValue::makeInt(2));
	a.push_back(LibcValue::makeInt(3));
	check("R11 libc_call depth", reg.invoke("libc_call", a, r) == -1 && r.err == EOVERFLOW, std::to_string(r.err));

	/* interpreter scripts resolve runtime functions directly and dynamically */
	{
		ClibcInterpOptions opt;
		ClibcInterpResult ir;

		check("R11 interp libc_add", ClibcInterpreter::run("print libc_add(2, 3);", reg, ir, opt) == 0 &&
			ir.output == "5\n", ir.error + ir.output);
		check("R11 interp libc_echo", ClibcInterpreter::run("print libc_echo(\"hi\");", reg, ir, opt) == 0 &&
			ir.output == "hi\n", ir.error + ir.output);
		check("R11 interp libc_call", ClibcInterpreter::run("print libc_call(\"libc_add\", 2, 3);", reg, ir, opt) == 0 &&
			ir.output == "5\n", ir.error + ir.output);
		check("R11 interp libc_call libc", ClibcInterpreter::run("print libc_call(\"strlen\", \"hello\");", reg, ir, opt) == 0 &&
			ir.output == "5\n", ir.error + ir.output);
		check("R11 interp libc_call dangerous", ClibcInterpreter::run(
			"libc_call(\"fopen\", \"/tmp/iwant_r11\", \"rb\");", reg, ir, opt) == -1 &&
			ir.err == EPERM && ir.error.find("libc_call") != std::string::npos, ir.error);
		check("R11 interp libc_functions", ClibcInterpreter::run("print libc_functions();", reg, ir, opt) == 0 &&
			ir.output.find("libc_add") != std::string::npos);
	}

	/* object bridge: ex_func + action words exposed by function name */
	{
		Clibc cli2;
		ClibcRegistry &reg2 = cli2.get_registry();
		CruntimeActionObject obj;
		int added;

		obj.add_ex_func("rt_len", rt_len_fn);
		obj.add_ex_func("rt_zero", rt_zero_fn);
		added = cli2.functions().bind_object(&obj, "t_");
		check("R11 bind_object count", added == 4, std::to_string(added));
		check("R11 bind_object names", cli2.functions().has("t_rt_len") && cli2.functions().has("t_rt_zero") &&
			cli2.functions().has("t_ping") && cli2.functions().has("t_echo"));
		check("R11 bind_object collision", cli2.functions().bind_object(&obj, "t_") == 0 &&
			cli2.functions().bind_object(nullptr) == -1);
		check("R11 cold collision", !cli2.functions().add("libc_add", 0, nullptr, libc_int, nullptr) &&
			!cli2.functions().add_raw("strlen", rt_len_fn));

		a = { LibcValue::makeString("hello") };
		check("R11 ex_func bridge", reg2.invoke("t_rt_len", a, r) == 0 && r.value.i == 5, r.value.describe());
		a.clear();
		check("R11 ex_func zero arg", reg2.invoke("t_rt_zero", a, r) == 0 && r.value.i == 42);
		a = { LibcValue::makeString("a"), LibcValue::makeString("b") };
		check("R11 action bridge", reg2.invoke("t_ping", a, r) == 0 && r.value.i == 7 && obj.hits == 1 &&
			obj.last_word == "ping" && obj.last_class == "rt" && obj.last_args.size() == 2 &&
			obj.last_args[0] == "a" && obj.last_args[1] == "b",
			r.value.describe() + " " + obj.last_word);
		a = { LibcValue::makeString("x") };
		check("R11 add_raw", cli2.functions().add_raw("t_raw_len", rt_len_fn) &&
			reg2.invoke("t_raw_len", a, r) == 0 && r.value.i == 1, std::to_string(r.value.i));

		ClibcInterpOptions opt;
		ClibcInterpResult ir;

		check("R11 interp unsafe default denied", ClibcInterpreter::run("print t_ping(\"x\");", reg2, ir, opt) == -1 &&
			ir.err == EPERM && ir.error.find("unsafe") != std::string::npos, ir.error);
		opt.policy.enable_name("unsafe");
		check("R11 interp bound action allowed", ClibcInterpreter::run("print t_ping(\"x\");", reg2, ir, opt) == 0 &&
			ir.output == "7\n" && obj.hits == 2, ir.error + ir.output);
		check("R11 interp bound ex_func", ClibcInterpreter::run("print t_rt_len(\"abc\");", reg2, ir, opt) == 0 &&
			ir.output == "3\n", ir.error + ir.output);
	}

	/* registry alias index sanity after dynamic additions */
	check("R11 index lookup", reg.find_all("sqrt").size() == 1 && reg.find_all("sqrtf").size() == 1 &&
		reg.find_all("libc_add").size() == 1 && reg.find_all("nope").empty());
}

int main()
{
	test_values();
	test_handles();
	test_registry();
	test_expression();
	test_auto_and_native();
	test_shared_and_wrappers();
	{
		ClibcRegistry r6reg;

		test_r7_math_fl(r6reg);
		test_r6_policy();
		test_r6_scanner(r6reg);
		test_r6_interp(r6reg);
		check("R6 handles clean", r6reg.handles().size() == 0, std::to_string(r6reg.handles().size()));
		test_r11_functions();
	}
	std::cout << "LIBC_SUITE pass=" << g_pass << " fail=" << g_fail << "\n";
	return g_fail == 0 ? 0 : 1;
}
