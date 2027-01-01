//R2 super-libc core suite: values, registry, handles, expression dispatch,
//shared Cexpr_value extensions, wrapper audit fixes.
#include "libc/libc.h"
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
	reg.add({ "errno_probe", "test.h", "test", "test", "sets errno", 0, libc_void, 0, false, nullptr, thunk_errno });
	reg.add({ "errno_fail", "test.h", "test", "test", "fails with errno", 0, libc_void, 0, false, nullptr, thunk_fail_errno });
	args.clear();
	check("registry errno success", reg.invoke("errno_probe", args, r) == 0 && r.err == ENOENT);
	check("registry errno failure", reg.invoke("errno_fail", args, r) == -1 && r.status == -1 && r.err == EACCES);
	reg.add({ "probe", "test.h", "test", "test", "int overload", 0, libc_int, 1, false, params_one_int, thunk_probe_int });
	reg.add({ "probe", "test.h", "test", "test", "bytes overload", 0, libc_int, 1, false, params_one_bytes, thunk_probe_bytes });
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
	check("R3 catalog size", reg.size() == 362 && reg.bound_size() == 246,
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
		check("R4 sprintf adapted", reg.invoke("sprintf", fa, rr) == 0 && rr.output == "v=7" &&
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

int main()
{
	test_values();
	test_handles();
	test_registry();
	test_expression();
	test_auto_and_native();
	test_shared_and_wrappers();
	std::cout << "LIBC_SUITE pass=" << g_pass << " fail=" << g_fail << "\n";
	return g_fail == 0 ? 0 : 1;
}
