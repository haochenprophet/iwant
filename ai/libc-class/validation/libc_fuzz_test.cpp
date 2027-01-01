//R8 deterministic differential fuzz: ClibcFormat vs native snprintf,
//ClibcScan vs native sscanf.  No wrappers needed.
#include "libc_format.h"
#include "libc_scan.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int g_pass = 0;
static int g_fail = 0;

static uint64_t g_state = 0x9e3779b97f4a7c15ULL;

static uint32_t rnd()
{
	g_state ^= g_state << 13;
	g_state ^= g_state >> 7;
	g_state ^= g_state << 17;
	return (uint32_t)(g_state >> 16);
}

static int rnd_int(int lo, int hi)
{
	return lo + (int)(rnd() % (uint32_t)(hi - lo + 1));
}

static void fail(const char *kind, const std::string &detail)
{
	++g_fail;
	if (g_fail <= 10) std::printf("FAIL  %s  [%s]\n", kind, detail.c_str());
}

static void check(const char *kind, bool ok, const std::string &detail)
{
	if (ok) ++g_pass;
	else fail(kind, detail);
}

static std::string random_string()
{
	static const char *alphabet = "abcXYZ 019_-+";
	std::string s;
	int n = rnd_int(0, 12);

	for (int i = 0; i < n; ++i) s.push_back(alphabet[rnd() % (sizeof("abcXYZ 019_-+") - 1)]);
	return s;
}

static void fuzz_format()
{
	char buf[512];

	for (int iter = 0; iter < 2500; ++iter)
	{
		int kind = rnd_int(0, 9);
		std::string flags;
		std::string width = (rnd() % 3 == 0) ? std::to_string(rnd_int(1, 20)) : "";
		std::string prec;
		std::string fmt;
		std::vector<LibcValue> args;
		int n = 0;
		const char *spec_start = "%";

		(void)spec_start;
		if (kind <= 2)
		{
			/* signed int family */
			int conv = kind;
			const char *len = (conv == 0) ? "" : (conv == 1 ? "hh" : "ll");
			if (rnd() % 2) flags.push_back('-');
			if (rnd() % 2) flags.push_back('+');
			if (rnd() % 3 == 0) flags.push_back('0');
			if (rnd() % 3 == 0) prec = "." + std::to_string(rnd_int(0, 8));
			int v = (conv == 1) ? rnd_int(-127, 127) : (conv == 2 ? rnd_int(-1000000, 1000000) : rnd_int(-100000, 100000));
			fmt = "%" + flags + width + prec + len + "d";
			if (conv == 0) n = std::snprintf(buf, sizeof(buf), fmt.c_str(), v);
			else if (conv == 1) n = std::snprintf(buf, sizeof(buf), fmt.c_str(), v);
			else n = std::snprintf(buf, sizeof(buf), fmt.c_str(), (long long)v);
			args.push_back(LibcValue::makeInt(v));
		}
		else if (kind <= 4)
		{
			/* unsigned */
			int conv = kind - 3;
			const char *len = (conv == 1) ? "ll" : "";
			if (rnd() % 2) flags.push_back('-');
			if (rnd() % 3 == 0) flags.push_back('#');
			if (rnd() % 3 == 0) flags.push_back('0');
			unsigned long long v = (unsigned long long)rnd() % (conv == 1 ? 1000000000ULL : 100000ULL);
			char c = conv == 0 ? 'u' : 'x';
			fmt = "%" + flags + width + std::to_string(0) + len + c;
			/* drop bogus ".0" for integers except no precision */
			fmt = "%" + flags + width + len + c;
			if (conv == 0) n = std::snprintf(buf, sizeof(buf), fmt.c_str(), (unsigned int)v);
			else n = std::snprintf(buf, sizeof(buf), fmt.c_str(), (unsigned long long)v);
			args.push_back(LibcValue::makeUInt(v));
		}
		else if (kind <= 6)
		{
			/* floats: double or long double */
			bool ld = (kind == 6);
			const char *len = ld ? "L" : "";
			const char *conv = (rnd() % 3 == 0) ? "e" : ((rnd() % 2) ? "f" : "g");
			if (rnd() % 2) flags.push_back('-');
			if (rnd() % 2) flags.push_back('+');
			if (rnd() % 3 == 0) flags.push_back('0');
			prec = "." + std::to_string(rnd_int(0, 10));
			long double v = (long double)rnd_int(-100000, 100000) / (long double)(1 + rnd() % 1000);
			fmt = "%" + flags + width + prec + len + conv;
			if (ld) n = std::snprintf(buf, sizeof(buf), fmt.c_str(), v);
			else n = std::snprintf(buf, sizeof(buf), fmt.c_str(), (double)v);
			args.push_back(LibcValue::makeReal(v));
		}
		else if (kind == 7)
		{
			std::string s = random_string();
			if (rnd() % 2) flags.push_back('-');
			if (rnd() % 2) prec = "." + std::to_string(rnd_int(0, 8));
			fmt = "%" + flags + width + prec + "s";
			n = std::snprintf(buf, sizeof(buf), fmt.c_str(), s.c_str());
			args.push_back(LibcValue::makeString(s));
		}
		else if (kind == 8)
		{
			int ch = rnd_int(32, 126);
			if (rnd() % 2) flags.push_back('-');
			fmt = "%" + flags + width + "c";
			n = std::snprintf(buf, sizeof(buf), fmt.c_str(), ch);
			args.push_back(LibcValue::makeInt(ch));
		}
		else
		{
			/* dynamic width/precision */
			int w = rnd_int(-12, 12);
			int p = rnd_int(-2, 8);
			int v = rnd_int(-1000, 1000);
			fmt = "%*.*d";
			n = std::snprintf(buf, sizeof(buf), fmt.c_str(), w, p, v);
			args.push_back(LibcValue::makeInt(w));
			args.push_back(LibcValue::makeInt(p));
			args.push_back(LibcValue::makeInt(v));
		}
		std::string out;
		int err = 0;
		int got = ClibcFormat::format(fmt, args, out, &err);
		std::string exp(buf, (size_t)(n < 0 ? 0 : n));
		check("format differential", got == n && out == exp,
			"fmt=[" + fmt + "] got=" + std::to_string(got) + " exp=" + std::to_string(n) + " out=[" + out + "] exp=[" + exp + "] err=" + std::to_string(err));
	}
}

static void fuzz_scan()
{
	for (int iter = 0; iter < 1200; ++iter)
	{
		int kind = rnd_int(0, 6);
		std::string input;
		std::string fmt;
		int assigned = 0;
		std::vector<LibcValue> expected;
		int consumed = 0;

		if (kind == 0)
		{
			int a = rnd_int(-100000, 100000);
			int b = rnd_int(-100000, 100000);
			input = std::to_string(a) + " " + std::to_string(b);
			fmt = "%d %d";
			int na = 0;
			int nb = 0;
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%d %d%n", &na, &nb, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeInt(na));
			if (assigned >= 2) expected.push_back(LibcValue::makeInt(nb));
		}
		else if (kind == 1)
		{
			unsigned int a = rnd() % 100000;
			unsigned int b = rnd() % 65536;
			char hx[32];
			std::snprintf(hx, sizeof(hx), "%x", b);
			input = std::to_string(a) + " " + hx;
			fmt = "%u %x";
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%u %x%n", &a, &b, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeUInt(a));
			if (assigned >= 2) expected.push_back(LibcValue::makeUInt(b));
		}
		else if (kind == 2)
		{
			double x = (double)rnd_int(-10000, 10000) / 100.0;
			input = std::to_string(x);
			fmt = "%lf";
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%lf%n", &x, &pos);
			consumed = pos;
			if (assigned == 1) expected.push_back(LibcValue::makeReal((long double)x));
		}
		else if (kind == 3)
		{
			std::string word = "abc" + std::to_string(rnd() % 1000);
			input = word + " 42";
			fmt = "%s %d";
			char w[64] = { 0 };
			int v = 0;
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%s %d%n", w, &v, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeString(w));
			if (assigned >= 2) expected.push_back(LibcValue::makeInt(v));
		}
		else if (kind == 4)
		{
			std::string word;

			for (int i = 0; i < 3; ++i) word.push_back((char)('a' + rnd() % 26));
			input = word + " 7";
			fmt = "%3s %d";
			char w[16] = { 0 };
			int v = 0;
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%3s %d%n", w, &v, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeString(w));
			if (assigned >= 2) expected.push_back(LibcValue::makeInt(v));
		}
		else if (kind == 5)
		{
			std::string word;
			int n = rnd_int(1, 8);

			for (int i = 0; i < n; ++i) word.push_back((char)('a' + rnd() % 26));
			int v = rnd_int(0, 999);
			input = word + std::to_string(v);
			fmt = "%[a-z]%d";
			char w[32] = { 0 };
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%[a-z]%d%n", w, &v, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeString(w));
			if (assigned >= 2) expected.push_back(LibcValue::makeInt(v));
		}
		else
		{
			int a = rnd_int(0, 999);
			int b = rnd_int(0, 999);
			input = std::to_string(a) + "," + std::to_string(b);
			fmt = "%d,%d";
			int pos = 0;
			assigned = std::sscanf(input.c_str(), "%d,%d%n", &a, &b, &pos);
			consumed = pos;
			if (assigned >= 1) expected.push_back(LibcValue::makeInt(a));
			if (assigned >= 2) expected.push_back(LibcValue::makeInt(b));
		}
		ClibcScanResult r;
		int err = 0;
		int got = ClibcScan::scan(input, fmt, r, &err);
		bool ok = (got == assigned && r.assigned == assigned && (int)r.values.size() == assigned &&
			(int)r.consumed == consumed);
		if (ok)
		{
			for (int i = 0; i < assigned; ++i)
			{
				const LibcValue &a = r.values[i];
				const LibcValue &b = expected[i];

				if (a.type != b.type) { ok = false; break; }
				if (a.type == libc_int && a.i != b.i) { ok = false; break; }
				if (a.type == libc_uint && a.u != b.u) { ok = false; break; }
				if (a.type == libc_real && std::fabs((double)(a.r - b.r)) > 1e-9) { ok = false; break; }
				if (a.type == libc_string && a.s != b.s) { ok = false; break; }
			}
		}
		check("scan differential", ok, "fmt=[" + fmt + "] in=[" + input + "] got=" + std::to_string(got) +
			" exp=" + std::to_string(assigned) + " consumed=" + std::to_string(r.consumed) + "/" + std::to_string(consumed));
	}
}

int main()
{
	fuzz_format();
	fuzz_scan();
	std::printf("LIBC_FUZZ pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
