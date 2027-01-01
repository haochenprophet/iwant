//R4 tests: ClibcFormat printf engine + ClibcScan scanf engine.
#include "libc_format.h"
#include "libc_scan.h"

#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static void check(const char *name, bool ok, const std::string &detail = std::string())
{
	if (ok) ++g_pass;
	else
	{
		++g_fail;
		std::printf("FAIL  %s", name);
		if (!detail.empty()) std::printf("  [%s]", detail.c_str());
		std::printf("\n");
	}
}

static std::string fmt_ok(const char *name, const std::string &fmt,
	const std::vector<LibcValue> &args, const std::string &expected)
{
	std::string out;
	int err = 0;
	int n = ClibcFormat::format(fmt, args, out, &err);

	check(name, n == (int)expected.size() && out == expected,
		"n=" + std::to_string(n) + " out=[" + out + "] exp=[" + expected + "] err=" + std::to_string(err));
	return out;
}

static void fmt_err(const char *name, const std::string &fmt, const std::vector<LibcValue> &args,
	int expected_err, const ClibcFormatOptions *opt = nullptr)
{
	std::string out;
	int err = 0;
	int n = opt ? ClibcFormat::format(fmt, args, out, &err, *opt)
		: ClibcFormat::format(fmt, args, out, &err);

	check(name, n == -1 && err == expected_err,
		"n=" + std::to_string(n) + " err=" + std::to_string(err) + " out=[" + out + "]");
}

static void test_format()
{
	char ref[512];
	std::vector<LibcValue> a;
	int n;

	/* basic conversions vs native snprintf */
	a = { LibcValue::makeInt(42), LibcValue::makeString("hi"), LibcValue::makeInt('!'), LibcValue::makeReal(2.5L) };
	n = std::snprintf(ref, sizeof(ref), "%d %s %c %.2f %%", 42, "hi", '!', 2.5);
	fmt_ok("fmt basic", "%d %s %c %.2f %%", a, ref);
	{
		std::string one;
		int e = 0;
		check("fmt basic length", ClibcFormat::format("%d", { LibcValue::makeInt(42) }, one, &e) == 2 && one == "42" && e == 0);
	}
	a = { LibcValue::makeInt(7), LibcValue::makeUInt(255), LibcValue::makeInt(-9) };
	n = std::snprintf(ref, sizeof(ref), "%+05d %#x % d", 7, 255u, -9);
	fmt_ok("fmt flags", "%+05d %#x % d", a, ref);
	a = { LibcValue::makeReal(3.14159L), LibcValue::makeReal(2.5L) };
	n = std::snprintf(ref, sizeof(ref), "%08.3f|%-8.2f|%e|%g", 3.14159, 2.5, 3.14159, 0.000123);
	fmt_ok("fmt float flags", "%08.3f|%-8.2f|%e|%g",
		{ LibcValue::makeReal(3.14159L), LibcValue::makeReal(2.5L), LibcValue::makeReal(3.14159L), LibcValue::makeReal(0.000123L) }, ref);
	{
		std::string s(600, 'b');
		std::string out;
		int err = 0;
		n = ClibcFormat::format("%s", { LibcValue::makeString(s) }, out, &err);
		check("W11 no 512 truncation", n == 600 && out == s && err == 0, std::to_string(n));
	}
	{
		std::vector<long long> counts;
		ClibcFormatOptions opt;
		opt.allow_percent_n = true;
		opt.percent_n_counts = &counts;
		std::string out;
		int err = 0;
		n = ClibcFormat::format("ab%ncd%n", {}, out, &err, opt);
		check("fmt percent n allowed", n == 4 && out == "abcd" && counts.size() == 2 && counts[0] == 2 && counts[1] == 4,
			std::to_string(n) + "/" + std::to_string(counts.size()));
	}
	fmt_err("fmt percent n denied", "ab%n", {}, EPERM);
	{
		std::string out;
		int err = 0;
		n = ClibcFormat::format("%hhd", { LibcValue::makeInt(-128) }, out, &err);
		n = ClibcFormat::format("%hhu", { LibcValue::makeInt(-1) }, out, &err);
		check("fmt hh unsigned modulo", n == 3 && out == "255", out);
		n = ClibcFormat::format("%u", { LibcValue::makeInt(-1) }, out, &err);
		check("fmt u negative modulo", n == 10 && out == "4294967295", out);
		n = ClibcFormat::format("%llu", { LibcValue::makeInt(-1) }, out, &err);
		check("fmt llu negative modulo", n == 20 && out == "18446744073709551615", out);
	}
	fmt_err("fmt d range", "%d", { LibcValue::makeInt(9999999999LL) }, ERANGE);
	fmt_err("fmt d real rejected", "%d", { LibcValue::makeReal(1.5L) }, EINVAL);
	fmt_err("fmt f int rejected", "%f", { LibcValue::makeInt(1) }, EINVAL);
	fmt_err("fmt s int rejected", "%s", { LibcValue::makeInt(1) }, EINVAL);
	fmt_err("fmt c string rejected", "%c", { LibcValue::makeString("a") }, EINVAL);
	fmt_err("fmt missing arg", "%d %d", { LibcValue::makeInt(1) }, EINVAL);
	fmt_err("fmt trailing percent", "abc%", {}, EINVAL);
	fmt_err("fmt bad conversion", "%q", { LibcValue::makeInt(1) }, EINVAL);
	fmt_err("fmt bad length", "%Ld", { LibcValue::makeInt(1) }, EINVAL);
	fmt_err("fmt mixing positional", "%1$d %d", { LibcValue::makeInt(1), LibcValue::makeInt(2) }, EINVAL);
	/* length modifiers vs native */
	{
		long lv = -123456L;
		long long llv = -1234567890123LL;
		size_t zv = 12345;
		std::ptrdiff_t tv = -77;
		long double ldv = 1.25L;
		char expected[256];
		std::string out;
		int err = 0;

		std::snprintf(expected, sizeof(expected), "%ld %lld %zu %td %Lf %a", lv, llv, zv, tv, ldv, (double)ldv);
		n = ClibcFormat::format("%ld %lld %zu %td %Lf %a",
			{ LibcValue::makeInt(-123456), LibcValue::makeInt(-1234567890123LL), LibcValue::makeUInt(12345),
			  LibcValue::makeInt(-77), LibcValue::makeReal(1.25L), LibcValue::makeReal(1.25L) }, out, &err);
		check("fmt length modifiers", n == (int)std::strlen(expected) && out == expected,
			out + " vs " + expected);
	}
	/* width/precision * and positional */
	{
		char expected[256];
		std::string out;
		int err = 0;

		std::snprintf(expected, sizeof(expected), "%*.*f", 8, 2, 3.5);
		n = ClibcFormat::format("%*.*f", { LibcValue::makeInt(8), LibcValue::makeInt(2),
			LibcValue::makeReal(3.5L) }, out, &err);
		check("fmt star width/precision", n == (int)std::strlen(expected) && out == expected,
			out + " vs " + expected + " err=" + std::to_string(err));
		std::snprintf(expected, sizeof(expected), "%3$s-%1$d|%1$*2$d", 7, 5, "x");
		n = ClibcFormat::format("%3$s-%1$d|%1$*2$d",
			{ LibcValue::makeInt(7), LibcValue::makeInt(5), LibcValue::makeString("x") }, out, &err);
		check("fmt positional", n == (int)std::strlen(expected) && out == expected,
			out + " vs " + expected + " err=" + std::to_string(err));
	}
	{
		std::string out;
		int err = 0;
		n = ClibcFormat::format("%*d", { LibcValue::makeInt(-5), LibcValue::makeInt(42) }, out, &err);
		check("fmt negative star width", n == 5 && out == "42   ", out);
	}
	{
		std::string out;
		int err = 0;
		n = ClibcFormat::format("%c", { LibcValue::makeInt(0) }, out, &err);
		check("fmt NUL char", n == 1 && out.size() == 1 && out[0] == '\0', std::to_string(out.size()));
	}
	{
		std::string out;
		int err = 0;
		n = ClibcFormat::format("%p", { LibcValue::makeHandle(0x1234) }, out, &err);
		char expected[64];
		std::snprintf(expected, sizeof(expected), "%p", (void *)(uintptr_t)0x1234);
		check("fmt pointer handle", n == (int)std::strlen(expected) && out == expected, out + " vs " + expected);
	}
	fmt_err("fmt output budget", "%s", { LibcValue::makeString(std::string(32, 'x')) }, EOVERFLOW,
		[] { static ClibcFormatOptions o; o.max_output = 8; return &o; }());
	fmt_err("fmt field cap", "%99999999d", { LibcValue::makeInt(1) }, EOVERFLOW,
		[] { static ClibcFormatOptions o; o.max_field = 100; return &o; }());
}

static void test_scan()
{
	ClibcScanResult r;
	int err = 0;
	int n;

	n = ClibcScan::scan("12 -34", "%d %d", r, &err);
	check("scan ints", n == 2 && r.assigned == 2 && r.values.size() == 2 &&
		r.values[0].i == 12 && r.values[1].i == -34 && r.consumed == 6 && !r.eof,
		std::to_string(n) + "/" + std::to_string(r.consumed));
	n = ClibcScan::scan("abc", "%d", r, &err);
	check("scan matching failure", n == 0 && r.assigned == 0 && !r.eof, std::to_string(n));
	n = ClibcScan::scan("", "%d", r, &err);
	check("scan empty eof", n == 0 && r.assigned == 0 && r.eof, std::to_string(n));
	n = ClibcScan::scan("  42", "%d", r, &err);
	check("scan leading ws", n == 1 && r.values[0].i == 42, std::to_string(n));
	n = ClibcScan::scan("1", "%d %d", r, &err);
	check("scan partial eof", n == 1 && r.assigned == 1 && r.eof, std::to_string(n));
	n = ClibcScan::scan("42 ff 17", "%u %x %o", r, &err);
	check("scan unsigned/hex/octal", n == 3 && r.values[0].u == 42 && r.values[1].u == 255 && r.values[2].u == 15);
	n = ClibcScan::scan("0x1e", "%i", r, &err);
	check("scan %i hex", n == 1 && r.values[0].i == 30);
	n = ClibcScan::scan("010", "%i", r, &err);
	check("scan %i octal", n == 1 && r.values[0].i == 8);
	n = ClibcScan::scan("helloZ", "%5s %c", r, &err);
	check("scan width s/c", n == 2 && r.values[0].s == "hello" && r.values[1].s == "Z", r.values[0].s);
	n = ClibcScan::scan("abcdef", "%3s", r, &err);
	check("scan %3s", n == 1 && r.values[0].s == "abc" && r.consumed == 3);
	n = ClibcScan::scan("7 8", "%*d %d", r, &err);
	check("scan suppression", n == 1 && r.values.size() == 1 && r.values[0].i == 8);
	n = ClibcScan::scan("abc123", "%[a-z]%[0-9]", r, &err);
	check("scan scanset", n == 2 && r.values[0].s == "abc" && r.values[1].s == "123");
	n = ClibcScan::scan("hello", "%[^,]", r, &err);
	check("scan negated scanset", n == 1 && r.values[0].s == "hello");
	n = ClibcScan::scan("a]b", "%[]a]", r, &err);
	check("scan scanset ]", n == 1 && r.values[0].s == "a]");
	n = ClibcScan::scan("abcd", "%2c", r, &err);
	check("scan %2c", n == 1 && r.values[0].s == "ab" && r.consumed == 2);
	n = ClibcScan::scan("1.5 2.5 3.5", "%f %lf %Lf", r, &err);
	check("scan floats", n == 3 && std::fabs((double)r.values[0].r - 1.5) < 1e-6 &&
		std::fabs((double)r.values[1].r - 2.5) < 1e-12 && std::fabs((double)r.values[2].r - 3.5) < 1e-12);
	n = ClibcScan::scan("12 34", "%d%n %d", r, &err);
	check("scan %n", n == 2 && r.counts.size() == 1 && r.counts[0] == 2 && r.values[1].i == 34);
	n = ClibcScan::scan("0x10", "%p", r, &err);
	check("scan %p", n == 1 && r.values[0].type == libc_uint && r.values[0].u == 0x10);
	n = ClibcScan::scan("a 12", "a%d", r, &err);
	check("scan literal", n == 1 && r.values[0].i == 12);
	n = ClibcScan::scan("b12", "a%d", r, &err);
	check("scan literal mismatch", n == 0 && !r.eof, std::to_string(n));
	n = ClibcScan::scan("12,rest", "%d,%s", r, &err);
	check("scan literal comma", n == 2 && r.values[1].s == "rest");
	n = ClibcScan::scan("100%", "%d%%", r, &err);
	check("scan percent literal", n == 1 && r.values[0].i == 100);
	n = ClibcScan::scan("999", "%hhd", r, &err);
	check("scan range erange", n == -1 && err == ERANGE, std::to_string(n) + "/" + std::to_string(err));
	n = ClibcScan::scan("1", "%q", r, &err);
	check("scan bad conv", n == -1 && err == EINVAL);
	n = ClibcScan::scan("1", "%[abc", r, &err);
	check("scan unterminated scanset", n == -1 && err == EINVAL);
	n = ClibcScan::scan("123456", "%3d", r, &err);
	check("scan numeric width", n == 1 && r.values[0].i == 123 && r.consumed == 3);
}

int main()
{
	test_format();
	test_scan();
	std::printf("LIBC_FORMAT_SCAN pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
