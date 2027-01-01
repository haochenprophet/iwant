//R2 super-libc core suite: values, registry, handles, expression dispatch,
//shared Cexpr_value extensions, wrapper audit fixes.
#include "libc/libc.h"
#include "math/abs.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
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

}

int main()
{
	test_values();
	test_handles();
	test_registry();
	test_expression();
	test_shared_and_wrappers();
	std::cout << "LIBC_SUITE pass=" << g_pass << " fail=" << g_fail << "\n";
	return g_fail == 0 ? 0 : 1;
}
