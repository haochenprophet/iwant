// Error-audit & optimization campaign (O1+): regression tests for defects and
// hardening fixes discovered by static analysis and adversarial review.
#include "tree.h"
#include "tree_db.h"
#include "tree_payload.h"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#if WINDOWS_OS
#include <io.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

using namespace n_tree_db;
using namespace n_tree_payload;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *name)
{
	if (ok)
	{
		++g_pass;
	}
	else
	{
		++g_fail;
		std::printf("FAIL: %s\n", name);
	}
}

static bool write_file(const std::string &path, const std::string &text)
{
	std::FILE *fp = std::fopen(path.c_str(), "wb");

	if (fp == nullptr) return false;
	{
		bool ok = text.empty() || std::fwrite(text.data(), 1, text.size(), fp) == text.size();

		if (std::fclose(fp) != 0) ok = false;
		return ok;
	}
}

static bool read_file(const std::string &path, std::string &out)
{
	std::FILE *fp = std::fopen(path.c_str(), "rb");
	char buf[4096];
	size_t n;

	out.clear();
	if (fp == nullptr) return false;
	while ((n = std::fread(buf, 1, sizeof(buf), fp)) > 0) out.append(buf, n);
	{
		bool ok = std::ferror(fp) == 0;

		if (std::fclose(fp) != 0) ok = false;
		return ok;
	}
}

static bool path_exists(const std::string &path)
{
#if WINDOWS_OS
	return _access(path.c_str(), 0) == 0;
#else
	struct stat st;

	return lstat(path.c_str(), &st) == 0;
#endif
}

static bool is_symlink(const std::string &path)
{
#if WINDOWS_OS
	(void)path;
	return false;
#else
	struct stat st;

	return lstat(path.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
#endif
}

static std::string temp_path_for(const std::string &path, int attempt)
{
	char suffix[64];

#if WINDOWS_OS
	std::snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d",
		(unsigned long long)(unsigned int)_getpid(), attempt);
#else
	std::snprintf(suffix, sizeof(suffix), ".tmp.%llu.%d",
		(unsigned long long)(unsigned int)getpid(), attempt);
#endif
	return path + suffix;
}

static bool make_temp_dir(std::string &dir)
{
#if WINDOWS_OS
	(void)dir;
	return false;
#else
	char tmpl[] = "/tmp/iwant_tree_robust_XXXXXX";
	char *made = mkdtemp(tmpl);

	if (made == nullptr) return false;
	dir = made;
	return true;
#endif
}

static void remove_db_files(const std::string &path)
{
	int i;

	std::remove(path.c_str());
	std::remove((path + ".tmp").c_str());
	for (i = 0; i < 4; ++i) std::remove(temp_path_for(path, i).c_str());
}

struct DupData
{
	int v;
};

static bool dup_equal(const void *a, size_t asize, const void *b, size_t bsize)
{
	const DupData *pa = (const DupData *)a;
	const DupData *pb = (const DupData *)b;

	return asize == sizeof(DupData) && bsize == sizeof(DupData) && pa != nullptr &&
		pb != nullptr && pa->v == pb->v;
}

// Two distinct ops tables sharing the same tag: A has no compare/equal/hash,
// B has only equal. compare(A,B) and compare(B,A) must agree (0 when equal).
static const tree_payload_ops dup_ops_a = {
	"duptag", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr
};
static const tree_payload_ops dup_ops_b = {
	"duptag", nullptr, dup_equal, nullptr, nullptr, nullptr, nullptr, nullptr
};

static tree_payload udata_scalar(UdataType t, long long sval, unsigned long long uval, double dval)
{
	Udata u;

	u = Udata();
	u.type = t;
	u.len = 1;
	switch (t)
	{
		case UdataType::bool_b: u.data.b = (sval != 0); break;
		case UdataType::char_c: u.data.c = (char)sval; break;
		case UdataType::unsigned_char_uc: u.data.uc = (unsigned char)uval; break;
		case UdataType::wchart_wc: u.data.wc = (wchar_t)sval; break;
		case UdataType::short_s: u.data.s = (short)sval; break;
		case UdataType::unsigned_short_us: u.data.us = (unsigned short)uval; break;
		case UdataType::int_i: u.data.i = (int)sval; break;
		case UdataType::unsigned_int_ui: u.data.ui = (unsigned int)uval; break;
		case UdataType::long_l: u.data.l = (long)sval; break;
		case UdataType::unsigned_long_ul: u.data.ul = (unsigned long)uval; break;
		case UdataType::long_long_ll: u.data.ll = sval; break;
		case UdataType::unsigned_long_long_ull: u.data.ull = uval; break;
		case UdataType::float_f: u.data.f = (float)dval; break;
		case UdataType::double_d: u.data.d = dval; break;
		default: break;
	}
	return tree_payload::make_udata(u);
}

static void test_custom_compare_symmetry()
{
	DupData d;

	d.v = 7;
	{
		tree_payload a = tree_payload::make_custom(&d, sizeof(d), &dup_ops_a, false);
		tree_payload b = tree_payload::make_custom(&d, sizeof(d), &dup_ops_b, false);
		int ab = a.compare(b);
		int ba = b.compare(a);
		bool sym = (ab == 0 && ba == 0) || (ab < 0 && ba > 0) || (ab > 0 && ba < 0);

		check(sym && ab == ba, "custom: compare(A,B) symmetric with equal-only ops");
		check((a == b) && (b == a) && a.compare(b) == 0 && b.compare(a) == 0,
			"custom: equal-only ops fallback equality");
	}
}

static void test_numeric_cross_type()
{
	std::vector<tree_payload> vals;
	const long long svals[] = { 0, 1, -1, 2, -2, LLONG_MAX, LLONG_MIN,
		4611686018427387904LL, -4611686018427387904LL };
	const unsigned long long uvals[] = { 0ULL, 1ULL, 2ULL,
		9223372036854775808ULL, 18446744073709551615ULL };
	const double rvals[] = { 0.0, -0.0, 1.0, -1.0, 0.5, -0.5,
		9223372036854775808.0, -9223372036854775808.0,
		18446744073709551616.0, 1e19, 1e300, -1e300,
		std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
		std::numeric_limits<double>::quiet_NaN() };
	size_t i;
	size_t j;

	for (i = 0; i < sizeof(svals) / sizeof(svals[0]); ++i)
	{
		vals.push_back(tree_payload::make_int(svals[i]));
		vals.push_back(udata_scalar(UdataType::long_long_ll, svals[i], 0, 0.0));
	}
	for (i = 0; i < sizeof(uvals) / sizeof(uvals[0]); ++i)
	{
		vals.push_back(tree_payload::make_uint(uvals[i]));
		vals.push_back(udata_scalar(UdataType::unsigned_long_long_ull, 0, uvals[i], 0.0));
		vals.push_back(udata_scalar(UdataType::unsigned_long_ul, 0, uvals[i] & 0xffffffffULL, 0.0));
	}
	for (i = 0; i < sizeof(rvals) / sizeof(rvals[0]); ++i)
	{
		vals.push_back(tree_payload::make_real(rvals[i]));
		vals.push_back(udata_scalar(UdataType::double_d, 0, 0, rvals[i]));
	}
	vals.push_back(tree_payload::make_bool(true));
	vals.push_back(udata_scalar(UdataType::bool_b, 1, 0, 0.0));
	vals.push_back(tree_payload::make_bool(false));
	vals.push_back(udata_scalar(UdataType::bool_b, 0, 0, 0.0));
	vals.push_back(udata_scalar(UdataType::float_f, 0, 0, 1.0));
	vals.push_back(udata_scalar(UdataType::float_f, 0, 0, -0.0));
	vals.push_back(udata_scalar(UdataType::float_f, 0, 0, std::numeric_limits<double>::quiet_NaN()));

	{
		bool sym = true;
		bool eq_hash = true;
		bool eq_hash_rev = true;
		bool order = true;

		for (i = 0; i < vals.size(); ++i)
		{
			for (j = 0; j < vals.size(); ++j)
			{
				int c = vals[i].compare(vals[j]);
				int r = vals[j].compare(vals[i]);
				bool e = (vals[i] == vals[j]);

				if ((c == 0) != e || (c < 0) != (r > 0) || (c > 0) != (r < 0) ||
					(c > 1) || (c < -1)) sym = false;
				if (c == 0 && vals[i].hash() != vals[j].hash()) eq_hash = false;
				if (r == 0 && vals[i].hash() != vals[j].hash()) eq_hash_rev = false;
				if ((c < 0) != (vals[i] < vals[j]) || (c > 0) != (vals[i] > vals[j])) order = false;
			}
		}
		check(sym, "numeric: cross-type compare antisymmetry/equality");
		check(eq_hash && eq_hash_rev, "numeric: cross-type equal -> equal hash");
		check(order, "numeric: relational operators agree with compare");
	}
	// Known canonical numeric equalities across kinds/Udata types.
	{
		tree_payload one = tree_payload::make_int(1);
		tree_payload nan = tree_payload::make_real(std::numeric_limits<double>::quiet_NaN());
		tree_payload nanf = udata_scalar(UdataType::float_f, 0, 0,
			std::numeric_limits<double>::quiet_NaN());
		tree_payload zero = tree_payload::make_int(0);
		tree_payload nzero = tree_payload::make_real(-0.0);

		check(one == tree_payload::make_uint(1) && one == tree_payload::make_real(1.0) &&
			one == udata_scalar(UdataType::bool_b, 1, 0, 0) &&
			one == udata_scalar(UdataType::int_i, 1, 0, 0) &&
			one == udata_scalar(UdataType::double_d, 0, 0, 1.0) &&
			one.hash() == tree_payload::make_real(1.0).hash() &&
			one.hash() == udata_scalar(UdataType::int_i, 1, 0, 0).hash(),
			"numeric: 1 canonical equality across kinds/Udata");
		check(tree_payload::make_int(LLONG_MIN) ==
			tree_payload::make_real(-9223372036854775808.0) &&
			tree_payload::make_int(LLONG_MIN).hash() ==
			tree_payload::make_real(-9223372036854775808.0).hash(),
			"numeric: LLONG_MIN == -2^63 real");
		check(tree_payload::make_uint(9223372036854775808ULL) ==
			tree_payload::make_real(9223372036854775808.0) &&
			tree_payload::make_uint(9223372036854775808ULL).hash() ==
			tree_payload::make_real(9223372036854775808.0).hash(),
			"numeric: 2^63 uint == 2^63 real");
		check(nan == nanf && nan.hash() == nanf.hash(), "numeric: NaN real/float equal hash");
		check(zero == nzero && zero.hash() == nzero.hash() &&
			udata_scalar(UdataType::float_f, 0, 0, -0.0).hash() == zero.hash(),
			"numeric: -0.0 == 0 across kinds");
	}
}

static void test_conversion_boundaries()
{
	long long si = 0;
	unsigned long long su = 0;
	double d = 0.0;

	check(tree_payload::make_int(LLONG_MAX).to_int(si) && si == LLONG_MAX &&
		tree_payload::make_int(LLONG_MAX).to_uint(su) && su == (unsigned long long)LLONG_MAX &&
		tree_payload::make_int(LLONG_MIN).to_int(si) && si == LLONG_MIN &&
		!tree_payload::make_int(LLONG_MIN).to_uint(su), "convert: signed min/max");
	check(tree_payload::make_uint(ULLONG_MAX).to_uint(su) && su == ULLONG_MAX &&
		!tree_payload::make_uint(ULLONG_MAX).to_int(si) &&
		tree_payload::make_uint(ULLONG_MAX).to_real(d) && d > 0.0, "convert: unsigned max");
	check(!tree_payload::make_real(9223372036854775808.0).to_int(si) &&
		tree_payload::make_real(9223372036854775808.0).to_uint(su) &&
		su == 9223372036854775808ULL, "convert: 2^63 real -> uint only");
	check(tree_payload::make_real(-9223372036854775808.0).to_int(si) && si == LLONG_MIN &&
		!tree_payload::make_real(-9223372036854775808.0).to_uint(su), "convert: -2^63 real -> int only");
	check(!tree_payload::make_real(1.5).to_int(si) && !tree_payload::make_real(1.5).to_uint(su) &&
		tree_payload::make_real(1.5).to_real(d) && d == 1.5, "convert: fractional real rejects int/uint");
	check(udata_scalar(UdataType::unsigned_long_long_ull, 0, ULLONG_MAX, 0).to_uint(su) &&
		su == ULLONG_MAX &&
		!udata_scalar(UdataType::unsigned_long_long_ull, 0, ULLONG_MAX, 0).to_int(si),
		"convert: Udata ull max");
	check(udata_scalar(UdataType::long_long_ll, LLONG_MIN, 0, 0).to_int(si) && si == LLONG_MIN &&
		!udata_scalar(UdataType::long_long_ll, LLONG_MIN, 0, 0).to_uint(su),
		"convert: Udata ll min");
	check(udata_scalar(UdataType::bool_b, 1, 0, 0).to_int(si) && si == 1 &&
		udata_scalar(UdataType::bool_b, 1, 0, 0).to_uint(su) && su == 1 &&
		udata_scalar(UdataType::bool_b, 1, 0, 0).to_real(d) && d == 1.0,
		"convert: Udata bool");
	check(!udata_scalar(UdataType::double_d, 0, 0, std::numeric_limits<double>::quiet_NaN()).to_int(si) &&
		!udata_scalar(UdataType::double_d, 0, 0, std::numeric_limits<double>::quiet_NaN()).to_uint(su) &&
		udata_scalar(UdataType::double_d, 0, 0, std::numeric_limits<double>::quiet_NaN()).to_real(d) &&
		d != d, "convert: Udata NaN rejects int/uint");
}

static void test_codec_boundaries()
{
	tree_payload p;
	std::string err;

	check(!tree_payload_codec::decode("i64", "9223372036854775808", p, nullptr, &err),
		"codec: i64 overflow rejected");
	check(!tree_payload_codec::decode("i64", "-9223372036854775809", p, nullptr, &err),
		"codec: i64 underflow rejected");
	check(!tree_payload_codec::decode("u64", "18446744073709551616", p, nullptr, &err),
		"codec: u64 overflow rejected");
	check(!tree_payload_codec::decode("u64", "-1", p, nullptr, &err),
		"codec: u64 negative rejected");
	check(tree_payload_codec::decode("i64", "-9223372036854775808", p, nullptr, &err) &&
		p.as_int() == LLONG_MIN, "codec: i64 min accepted");
	check(tree_payload_codec::decode("u64", "18446744073709551615", p, nullptr, &err) &&
		p.as_uint() == ULLONG_MAX, "codec: u64 max accepted");
	check(!tree_payload_codec::decode("udata.int", "5", p, nullptr, &err) &&
		!tree_payload_codec::decode("udata.int", "1:", p, nullptr, &err) &&
		!tree_payload_codec::decode("udata.int", "1: 5", p, nullptr, &err) &&
		!tree_payload_codec::decode("udata.int", "1:+5", p, nullptr, &err),
		"codec: malformed udata.int rejected");
	check(!tree_payload_codec::decode("udata.none", "1:0", p, nullptr, &err) &&
		!tree_payload_codec::decode("udata.float", "1:3f80000", p, nullptr, &err) &&
		!tree_payload_codec::decode("udata.float", "1:zzzzzzzz", p, nullptr, &err),
		"codec: none/wrong float token rejected");
	check(tree_payload_codec::decode("udata.float", "1:3F800000", p, nullptr, &err) &&
		p.udata_type() == UdataType::float_f && p.udata_len() == 1 &&
		p.as_real() == 1.0, "codec: uppercase float bits + len preserved");
	{
		Udata u;
		tree_payload enc;
		tree_payload dec;
		std::string tag;
		std::string text;
		Udata out;

		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = 5;
		u.len = 7;
		enc = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(enc, tag, text, &err) && tag == "udata.int" &&
			text == "7:5" && tree_payload_codec::decode(tag, text, dec, nullptr, &err) &&
			dec == enc && dec.udata_len() == 7 && dec.get_udata(out) && out.len == 7,
			"codec: Udata len preserved");
	}
	{
		Udata u;
		std::string s("a\0b", 3);
		tree_payload enc;
		tree_payload dec;
		std::string tag;
		std::string text;

		u = Udata();
		u.type = UdataType::std_string_ss;
		u.data.ss = &s;
		u.len = 4;
		enc = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(enc, tag, text, &err) &&
			tree_payload_codec::decode(tag, text, dec, nullptr, &err) &&
			dec == enc && dec.udata_len() == 4, "codec: binary Udata string roundtrip");
		check(tree_payload_codec::decode("udata.string", "9:-", dec, nullptr, &err) &&
			dec.udata_type() == UdataType::std_string_ss && dec.udata_len() == 9,
			"codec: Udata string null token");
		check(tree_payload_codec::decode("udata.string", "9:.", dec, nullptr, &err) &&
			dec.udata_type() == UdataType::std_string_ss && dec.udata_len() == 9,
			"codec: Udata string empty token");
	}
	{
		tree_payload enc = tree_payload::make_bytes("x");
		tree_payload dec;
		std::string tag;
		std::string text;

		check(tree_payload_codec::encode(enc, tag, text, &err) && tag == "bytes" &&
			tree_payload_codec::decode(tag, text, dec, nullptr, &err) && dec == enc,
			"codec: bytes roundtrip");
	}
}

struct ThrowKey
{
	static int countdown;
	int v;
	explicit ThrowKey(int x) : v(x) {}
	ThrowKey(const ThrowKey &o) : v(o.v)
	{
		if (countdown == 0) throw std::runtime_error("key copy");
		if (countdown > 0) --countdown;
	}
	ThrowKey(ThrowKey &&o) noexcept : v(o.v) {}
	ThrowKey &operator = (const ThrowKey &o)
	{
		if (countdown == 0) throw std::runtime_error("key assign");
		if (countdown > 0) --countdown;
		this->v = o.v;
		return *this;
	}
	ThrowKey &operator = (ThrowKey &&o) noexcept
	{
		this->v = o.v;
		return *this;
	}
	bool operator < (const ThrowKey &o) const { return this->v < o.v; }
};

int ThrowKey::countdown = -1;

struct ReverseLess
{
	bool reverse;
	explicit ReverseLess(bool r = false) : reverse(r) {}
	bool operator () (int a, int b) const { return this->reverse ? (a > b) : (a < b); }
};

static int payload_ctx_cmp(const tree_payload &a, const tree_payload &b, void *ctx)
{
	int *bias = (int *)ctx;
	int c = a.compare(b);

	return (bias != nullptr && *bias != 0) ? -c : c;
}

static void test_map_exception_safety()
{
	int i;

	// Copy construction must clean partially-cloned nodes and leave source intact.
	{
		Ctree_map<ThrowKey, int> src;
		int base = ThrowKey::countdown;

		for (i = 5; i >= 1; --i) src.insert(ThrowKey(i), i * 10);
		check(src.size() == 5 && src.validate(), "map exc: source built");
		ThrowKey::countdown = 2;
		{
			bool threw = false;

			try
			{
				Ctree_map<ThrowKey, int> copy(src);

				(void)copy;
			}
			catch (...)
			{
				threw = true;
			}
			check(threw, "map exc: copy ctor propagates throw");
		}
		ThrowKey::countdown = base;
		check(src.size() == 5 && src.validate(), "map exc: source intact after failed copy ctor");
	}
	// Copy assignment must be strong (destination preserved on throw).
	{
		Ctree_map<ThrowKey, int> src;
		Ctree_map<ThrowKey, int> dst;
		std::vector<std::pair<ThrowKey, int> > before;
		std::vector<std::pair<ThrowKey, int> > after;
		int base = ThrowKey::countdown;
		bool threw = false;

		for (i = 1; i <= 6; ++i) src.insert(ThrowKey(i), i);
		dst.insert(ThrowKey(20), 200);
		dst.insert(ThrowKey(10), 100);
		dst.insert(ThrowKey(30), 300);
		dst.inorder(before);
		ThrowKey::countdown = 3;
		try
		{
			dst = src;
		}
		catch (...)
		{
			threw = true;
		}
		ThrowKey::countdown = base;
		dst.inorder(after);
		check(threw, "map exc: copy assignment propagates throw");
		check(dst.size() == 3 && dst.validate() && after.size() == 3 &&
			after[0].first.v == 10 && after[1].first.v == 20 && after[2].first.v == 30 &&
			after[0].second == 100 && after[1].second == 200 && after[2].second == 300,
			"map exc: copy assignment strong guarantee");
		check(src.size() == 6 && src.validate(), "map exc: source intact after failed copy assign");
	}
	// Move assignment/self-move and copy of normal keys.
	{
		Ctree_map<int, int> a;
		Ctree_map<int, int> b;
		Ctree_map<int, int> c;

		for (i = 1; i <= 4; ++i) a.insert(i, i * 2);
		b.insert(99, 1);
		b = std::move(a);
		{
			int v = 0;

			check(a.empty() && b.size() == 4 && b.validate() && b.get(3, v) && v == 6,
				"map exc: move assignment steals nodes");
		}
		{
			Ctree_map<int, int> *bp = &b;

			b = std::move(*bp);
		}
		check(b.size() == 4 && b.validate(), "map exc: self move assignment safe");
		c = b;
		{
			int v = 0;

			check(c.size() == 4 && c.validate() && c.get(4, v) && v == 8,
				"map exc: copy assignment normal");
		}
		c = c;
		check(c.size() == 4 && c.validate(), "map exc: self copy assignment safe");
	}
}

static void test_map_iterators_and_ranges()
{
	Ctree_map<int, int> m;
	std::map<int, int> ref;
	const int keys[] = { 5, 1, 9, 3, 7, 2, 8, 4, 6, 0 };
	size_t i;

	for (i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
	{
		m.insert(keys[i], keys[i] * 10);
		ref[keys[i]] = keys[i] * 10;
	}
	check(m.validate() && m.size() == ref.size(), "map iter: built/validate");
	// Forward and reverse iteration (including --end()).
	{
		std::vector<int> fwd;
		std::vector<int> rev;
		std::map<int, int>::const_iterator rit;
		Ctree_map<int, int>::iterator it;
		Ctree_map<int, int>::iterator back;
		Ctree_map<int, int>::const_iterator cit;
		bool ok = true;

		for (it = m.begin(); it != m.end(); ++it) fwd.push_back(it->first);
		check(fwd.size() == ref.size(), "map iter: forward count");
		{
			size_t k = 0;

			for (std::map<int, int>::const_iterator r = ref.begin(); r != ref.end(); ++r, ++k)
			{
				if (k >= fwd.size() || fwd[k] != r->first) ok = false;
			}
		}
		check(ok, "map iter: forward order matches std::map");
		back = m.end();
		--back;
		for (;;)
		{
			rev.push_back(back->first);
			if (back == m.begin()) break;
			--back;
		}
		rit = ref.end();
		ok = true;
		for (i = 0; i < rev.size(); ++i)
		{
			--rit;
			if (rev[i] != rit->first) ok = false;
		}
		check(ok && rit == ref.begin(), "map iter: reverse from --end matches std::map");
		// const conversion and postfix ops.
		cit = m.begin();
		check(cit == m.begin() && cit != m.end() && cit->second == 0, "map iter: iterator->const conversion");
		it = m.begin();
		{
			Ctree_map<int, int>::iterator pre = it++;

			check(pre->first == 0 && it->first == 1, "map iter: postfix ++");
			check((it--)->first == 1 && it->first == 0, "map iter: postfix --");
			++it;
			check(it->first == 1, "map iter: prefix ++");
		}
		check(m.end() == m.end() && m.cbegin() == m.begin() && m.cend() == m.end(),
			"map iter: begin/end/cbegin/cend");
	}
	// Query differential for bounds -2..12.
	for (int lo = -2; lo <= 12; ++lo)
	{
		for (int hi = -2; hi <= 12; ++hi)
		{
			size_t model = 0;
			Ctree_map<int, int>::iterator rfirst;
			Ctree_map<int, int>::iterator rlast;
			bool range_ok = true;

			for (std::map<int, int>::const_iterator r = ref.begin(); r != ref.end(); ++r)
			{
				if (lo <= r->first && r->first <= hi) ++model;
			}
			if (hi < lo)
			{
				rfirst = m.range(lo, hi).first;
				rlast = m.range(lo, hi).second;
				range_ok = (rfirst == rlast);
				check(range_ok, "map range: reversed bounds empty");
				check(m.range_count(lo, hi) == 0, "map range_count: reversed bounds 0");
			}
			else
			{
				rfirst = m.range(lo, hi).first;
				rlast = m.range(lo, hi).second;
				{
					Ctree_map<int, int>::iterator it = rfirst;
					size_t walked = 0;

					while (it != rlast)
					{
						if (it->first < lo || it->first > hi) range_ok = false;
						++it;
						++walked;
					}
					if (walked != model) range_ok = false;
				}
				if (!range_ok) check(false, "map range: iterator walk matches model");
				if (m.range_count(lo, hi) != model) check(false, "map range_count matches model");
			}
		}
	}
	// lower/upper/equal_range/find_it/rank/kth/min/max/floor/ceil/predecessor/successor.
	{
		bool ok = true;

		for (int k = -2; k <= 12; ++k)
		{
			std::map<int, int>::const_iterator lb = ref.lower_bound(k);
			std::map<int, int>::const_iterator ub = ref.upper_bound(k);
			Ctree_map<int, int>::iterator mlb = m.lower_bound(k);
			Ctree_map<int, int>::iterator mub = m.upper_bound(k);
			Ctree_map<int, int>::iterator mf = m.find_it(k);
			size_t rk = 0;
			std::map<int, int>::const_iterator r;

			for (r = ref.begin(); r != ref.end() && r->first < k; ++r) ++rk;
			if (m.rank(k) != rk) ok = false;
			if ((lb == ref.end()) != (mlb == m.end())) ok = false;
			else if (lb != ref.end() && mlb->first != lb->first) ok = false;
			if ((ub == ref.end()) != (mub == m.end())) ok = false;
			else if (ub != ref.end() && mub->first != ub->first) ok = false;
			if ((ref.find(k) == ref.end()) != (mf == m.end())) ok = false;
			else if (mf != m.end() && (mf->first != k || mf->second != ref.find(k)->second)) ok = false;
			{
				std::pair<Ctree_map<int, int>::iterator, Ctree_map<int, int>::iterator> er =
					m.equal_range(k);

				if (er.first != m.lower_bound(k) || er.second != m.upper_bound(k)) ok = false;
			}
		}
		check(ok, "map query: bounds/find/rank differential");
		{
			int key = 0;
			int val = 0;
			int min_k = 0;
			int min_v = 0;
			int max_k = 0;
			int max_v = 0;

			check(m.kth(0, key, val) && key == 0 && val == 0, "map kth(0)");
			check(m.kth(m.size() - 1, key, val) && key == 9 && val == 90, "map kth(last)");
			check(!m.kth(m.size(), key, val), "map kth(out of range)");
			check(m.min(min_k, min_v) && min_k == 0 && min_v == 0 &&
				m.max(max_k, max_v) && max_k == 9 && max_v == 90, "map min/max");
			check(m.floor(5, key, val) && key == 5 && val == 50 &&
				m.ceil(5, key, val) && key == 5 && val == 50 &&
				m.floor(4, key, val) && key == 4 && m.ceil(4, key, val) && key == 4,
				"map floor/ceil exact");
			check(m.predecessor(5, key, val) && key == 4 && val == 40 &&
				m.successor(5, key, val) && key == 6 && val == 60 &&
				!m.predecessor(0, key, val) && !m.successor(9, key, val),
				"map predecessor/successor bounds");
			check(!m.floor(-2, key, val) && !m.ceil(12, key, val), "map floor/ceil miss");
		}
	}
	// Iterator stability and erase by iterator / range.
	{
		Ctree_map<int, int>::iterator keep = m.find_it(3);
		Ctree_map<int, int>::iterator it = m.find_it(5);
		Ctree_map<int, int>::iterator next;

		m.insert(11, 110);
		m.insert(-1, -10);
		m.erase(0);
		check(keep != m.end() && keep->first == 3 && keep->second == 30,
			"map erase: iterator to other node stable");
		next = m.erase(it);
		check(next != m.end() && next->first == 6 && m.find_it(5) == m.end() &&
			m.size() == 10 && m.validate(), "map erase(iterator) returns successor");
		{
			Ctree_map<int, int>::iterator first = m.lower_bound(2);
			Ctree_map<int, int>::iterator last = m.lower_bound(7);
			Ctree_map<int, int>::iterator ret = m.erase(first, last);

			check(ret != m.end() && ret->first == 7, "map erase(range) returns last");
			check(m.find_it(2) == m.end() && m.find_it(3) == m.end() &&
				m.find_it(4) == m.end() && m.find_it(6) == m.end() &&
				m.find_it(7) != m.end() && m.validate(), "map erase(range) removes [first,last)");
		}
		check(m.erase(m.end()) == m.end(), "map erase(end) no-op");
		while (!m.empty())
		{
			Ctree_map<int, int>::iterator b = m.begin();
			Ctree_map<int, int>::iterator n = m.erase(b);

			if (n != m.begin() && !m.empty()) check(false, "map erase(begin) successor");
		}
		check(m.empty() && m.validate() && m.begin() == m.end() && m.range_count(0, 10) == 0,
			"map erase all via iterator");
	}
	// Stateful comparator copy/move/assign/swap preserves ordering and state.
	{
		Ctree_map<int, int, ReverseLess> rm(ReverseLess(true));
		Ctree_map<int, int, ReverseLess> rc;
		Ctree_map<int, int, ReverseLess> rmoved;
		Ctree_map<int, int, ReverseLess> rswap(ReverseLess(false));

		rm.insert(1, 10);
		rm.insert(2, 20);
		rm.insert(3, 30);
		check(rm.validate() && rm.begin()->first == 3 && rm.key_comp().reverse,
			"map cmp: reverse comparator order");
		rc = rm;
		check(rc.validate() && rc.key_comp().reverse && rc.begin()->first == 3 && rc.size() == 3,
			"map cmp: copy assignment preserves comparator state");
		rmoved = std::move(rm);
		check(rm.empty() && rmoved.validate() && rmoved.key_comp().reverse &&
			rmoved.begin()->first == 3, "map cmp: move assignment preserves comparator state");
		rswap.swap(rmoved);
		check(rswap.key_comp().reverse && rswap.begin()->first == 3 &&
			rmoved.empty() && !rmoved.key_comp().reverse,
			"map cmp: swap exchanges comparator and nodes");
		{
			Ctree_map<int, int, ReverseLess> self(ReverseLess(true));

			self.insert(7, 70);
			self.insert(8, 80);
			self = self;
			check(self.size() == 2 && self.begin()->first == 8 && self.key_comp().reverse,
				"map cmp: self copy assignment preserves state");
		}
	}
	// Payload map custom comparator/ctx copy/move/assign/self-assign.
	{
		int bias = 1;
		int bias2 = 1;
		Ctree_payload_map pm(payload_ctx_cmp, &bias);
		Ctree_payload_map copy;
		Ctree_payload_map moved;

		pm.insert(tree_payload::make_int(1), tree_payload::make_string("a"));
		pm.insert(tree_payload::make_int(2), tree_payload::make_string("b"));
		pm.insert(tree_payload::make_int(3), tree_payload::make_string("c"));
		check(pm.key_comparator() == payload_ctx_cmp && pm.key_comparator_ctx() == &bias &&
			pm.validate() && pm.size() == 3, "pmap: custom comparator/ctx set");
		copy = pm;
		check(copy.key_comparator() == payload_ctx_cmp && copy.key_comparator_ctx() == &bias &&
			copy.validate() && copy.size() == 3 &&
			copy.find_value(tree_payload::make_int(2)) != nullptr &&
			*copy.find_value(tree_payload::make_int(2)) == tree_payload::make_string("b"),
			"pmap: copy assignment preserves comparator/ctx/values");
		moved = std::move(pm);
		check(pm.empty() && moved.key_comparator() == payload_ctx_cmp &&
			moved.key_comparator_ctx() == &bias && moved.size() == 3 && moved.validate(),
			"pmap: move assignment preserves comparator/ctx");
		{
			Ctree_payload_map *mp = &moved;

			moved = std::move(*mp);
		}
		check(moved.size() == 3 && moved.validate() && moved.key_comparator() == payload_ctx_cmp,
			"pmap: self move/copy assignment safe");
		{
			Ctree_payload_map c2(payload_ctx_cmp, &bias2);

			c2.insert(tree_payload::make_int(9), tree_payload::make_string("z"));
			check(c2.key_comparator_ctx() == &bias2 && c2.size() == 1, "pmap: second ctx");
		}
	}
}

struct WalkRec
{
	tree_node *node;
	int depth;
	const tree_node *parent;
	size_t index;
};

struct WalkCtx
{
	std::vector<WalkRec> recs;
	int enter_skip_depth;
	int enter_stop_depth;
	int leave_stop_depth;
	int bad_depth;
	int enter_calls;
	int leave_calls;
	bool stop_on_leave;

	WalkCtx() : enter_skip_depth(-1), enter_stop_depth(-1), leave_stop_depth(-1),
		bad_depth(-1), enter_calls(0), leave_calls(0), stop_on_leave(false) {}
};

static int walk_rec_cb(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	WalkCtx *c = (WalkCtx *)vctx;
	WalkRec r;

	r.node = node;
	r.depth = depth;
	r.parent = parent;
	r.index = index;
	c->recs.push_back(r);
	return tree_visit_continue;
}

static int walk_enter_cb(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	WalkCtx *c = (WalkCtx *)vctx;
	WalkRec r;

	r.node = node;
	r.depth = depth;
	r.parent = parent;
	r.index = index;
	c->recs.push_back(r);
	++c->enter_calls;
	if (c->bad_depth == depth) return 77;
	if (c->enter_stop_depth == depth) return tree_visit_stop;
	if (c->enter_skip_depth == depth) return tree_visit_skip;
	return tree_visit_continue;
}

static int walk_leave_cb(void *vctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	WalkCtx *c = (WalkCtx *)vctx;
	WalkRec r;

	r.node = node;
	r.depth = depth;
	r.parent = parent;
	r.index = index;
	c->recs.push_back(r);
	++c->leave_calls;
	if (c->bad_depth == depth) return 77;
	if (c->leave_stop_depth == depth) return tree_visit_stop;
	return tree_visit_continue;
}

static int walk_obj_cb(void *vctx, tree_node *node, Object *object, bool owned, int depth,
	const tree_node *parent, size_t index)
{
	WalkCtx *c = (WalkCtx *)vctx;
	WalkRec r;

	(void)object;
	(void)owned;
	r.node = node;
	r.depth = depth;
	r.parent = parent;
	r.index = index;
	c->recs.push_back(r);
	return tree_visit_continue;
}

static void test_generic_traversal_audit()
{
	Ctree f;
	tree_node *r1 = f.new_root(tree_payload::make_int(1), "r1");
	tree_node *c1 = f.new_child(r1, tree_payload::make_int(2), "c1");
	tree_node *c2 = f.new_child(r1, tree_payload::make_int(3), "c2");
	tree_node *r2 = f.new_root(tree_payload::make_int(4), "r2");
	tree_node *c3 = f.new_child(r2, tree_payload::make_int(5), "c3");
	WalkCtx ctx;
	tree_walk_stats st;

	// Forest inorder root index must be the root's position in the root list.
	Ctree_generic::walk(f, tree_inorder, walk_rec_cb, &ctx, &st);
	check(ctx.recs.size() == 5 && st.visited == 5 && st.entered == 5 &&
		st.max_depth == 1, "walk: forest inorder visited/depth");
	check(ctx.recs.size() == 5 &&
		ctx.recs[0].node == c1 && ctx.recs[1].node == r1 && ctx.recs[2].node == c2 &&
		ctx.recs[3].node == c3 && ctx.recs[4].node == r2,
		"walk: forest inorder node order");
	check(ctx.recs[0].index == 0 && ctx.recs[1].index == 0 && ctx.recs[2].index == 1 &&
		ctx.recs[3].index == 0 && ctx.recs[4].index == 1,
		"walk: forest inorder root index = root position");
	check(ctx.recs[0].parent == r1 && ctx.recs[1].parent == nullptr &&
		ctx.recs[2].parent == r1 && ctx.recs[3].parent == r2 &&
		ctx.recs[4].parent == nullptr, "walk: forest inorder parent links");
	// Other orders also use forest root positions.
	{
		const TreeOrder orders[3] = { tree_preorder, tree_postorder, tree_level_order };
		for (int oi = 0; oi < 3; ++oi)
		{
			WalkCtx oc;
			size_t k;
			bool found_r2 = false;

			Ctree_generic::walk(f, orders[oi], walk_rec_cb, &oc, &st);
			for (k = 0; k < oc.recs.size(); ++k)
			{
				if (oc.recs[k].node == r2)
				{
					found_r2 = true;
					check(oc.recs[k].index == 1 && oc.recs[k].parent == nullptr &&
						oc.recs[k].depth == 0, "walk: forest root index for pre/post/level");
				}
			}
			check(found_r2, "walk: forest root r2 visited in pre/post/level");
		}
	}
	// null callback / unsupported order validation (even for empty/null inputs).
	{
		WalkCtx ec;
		Ctree empty;

		check(Ctree_generic::walk(r1, tree_preorder, (tree_visit_fn)nullptr, &ec, &st) ==
			tree_walk_invalid && st.invalid && st.visited == 0, "walk: null visit invalid");
		check(Ctree_generic::walk(r1, tree_preorder, (tree_visit_fn)nullptr, &ec, &st) ==
			tree_walk_invalid && st.invalid, "walk: null visit invalid (stats)");
		check(Ctree_generic::walk((tree_node *)nullptr, tree_preorder, walk_rec_cb, &ec, &st) ==
			tree_visit_continue && !st.invalid && st.visited == 0 && st.max_depth == -1,
			"walk: null root valid order");
		check(Ctree_generic::walk((tree_node *)nullptr, (TreeOrder)9, walk_rec_cb, &ec, &st) ==
			tree_walk_invalid && st.invalid, "walk: null root bad order invalid");
		check(Ctree_generic::walk(empty, tree_preorder, walk_rec_cb, &ec, &st) ==
			tree_visit_continue && !st.invalid && ec.recs.empty(),
			"walk: empty Ctree valid order");
		check(Ctree_generic::walk(empty, (TreeOrder)9, walk_rec_cb, &ec, &st) ==
			tree_walk_invalid && st.invalid, "walk: empty Ctree bad order invalid");
		{
			std::vector<tree_node *> roots;

			roots.push_back(nullptr);
			check(Ctree_generic::walk_forest(roots, (TreeOrder)9, walk_rec_cb, &ec, &st) ==
				tree_walk_invalid && st.invalid, "walk: null roots bad order invalid");
			check(Ctree_generic::walk_forest(roots, tree_preorder, (tree_visit_fn)nullptr,
				&ec, &st) == tree_walk_invalid && st.invalid, "walk: null roots null visit invalid");
		}
	}
	// walk_objects invalid order/null callback on empty/null inputs.
	{
		Ctree empty;
		WalkCtx oc;

		check(Ctree_generic::walk_objects((tree_node *)nullptr, (TreeOrder)9, walk_obj_cb,
			&oc, &st) == tree_walk_invalid && st.invalid, "walk_objects: null root bad order invalid");
		check(Ctree_generic::walk_objects(empty, (TreeOrder)9, walk_obj_cb, &oc, &st) ==
			tree_walk_invalid && st.invalid, "walk_objects: empty Ctree bad order invalid");
		check(Ctree_generic::walk_objects((tree_node *)nullptr, tree_preorder,
			(tree_object_visit_fn)nullptr, &oc, &st) == tree_walk_invalid && st.invalid,
			"walk_objects: null root null callback invalid");
	}
	// enter/leave null callbacks, skip/stop/invalid and forest aggregation.
	{
		WalkCtx ec;
		Ctree empty;

		check(Ctree_generic::walk_enter_leave(r1, (tree_enter_fn)nullptr, walk_leave_cb, &ec, &st) ==
			tree_walk_invalid && st.invalid && ec.enter_calls == 0 && ec.leave_calls == 0,
			"enter/leave: null enter invalid");
		check(Ctree_generic::walk_enter_leave(r1, walk_enter_cb, (tree_leave_fn)nullptr, &ec, &st) ==
			tree_walk_invalid && st.invalid, "enter/leave: null leave invalid");
		check(Ctree_generic::walk_enter_leave((tree_node *)nullptr, (tree_enter_fn)nullptr,
			(tree_leave_fn)nullptr, &ec, &st) == tree_walk_invalid && st.invalid,
			"enter/leave: null root null callbacks invalid");
		check(Ctree_generic::walk_enter_leave(empty, (tree_enter_fn)nullptr,
			(tree_leave_fn)nullptr, &ec, &st) == tree_walk_invalid && st.invalid,
			"enter/leave: empty Ctree null callbacks invalid");
		check(Ctree_generic::walk_enter_leave((tree_node *)nullptr, walk_enter_cb,
			walk_leave_cb, &ec, &st) == tree_visit_continue && !st.invalid &&
			ec.enter_calls == 0 && ec.leave_calls == 0, "enter/leave: null root valid callbacks");
		check(Ctree_generic::walk_enter_leave(empty, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_visit_continue && !st.invalid && ec.enter_calls == 0,
			"enter/leave: empty Ctree valid callbacks");
	}
	{
		WalkCtx ec;

		check(Ctree_generic::walk_enter_leave(f, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_visit_continue && !st.invalid && st.entered == 5 && st.left == 5 &&
			ec.enter_calls == 5 && ec.leave_calls == 5 && ec.recs.size() == 10,
			"enter/leave: forest counts");
		check(ec.recs.size() == 10 && ec.recs[0].node == r1 && ec.recs[1].node == c1 &&
			ec.recs[2].node == c1 && ec.recs[3].node == c2 && ec.recs[4].node == c2 &&
			ec.recs[5].node == r1 && ec.recs[6].node == r2 && ec.recs[7].node == c3 &&
			ec.recs[8].node == c3 && ec.recs[9].node == r2,
			"enter/leave: forest enter/leave order");
		check(ec.recs[0].index == 0 && ec.recs[1].index == 0 && ec.recs[3].index == 1 &&
			ec.recs[6].index == 0, "enter/leave: forest root/child index");
	}
	{
		WalkCtx ec;

		ec.enter_skip_depth = 0;
		check(Ctree_generic::walk_enter_leave(r1, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_visit_continue && st.skipped == 1 && st.entered == 1 && st.left == 1 &&
			ec.recs.size() == 2 && ec.recs[0].node == r1 && ec.recs[1].node == r1,
			"enter/leave: enter skip still leaves, children skipped");
	}
	{
		WalkCtx ec;

		ec.enter_stop_depth = 0;
		check(Ctree_generic::walk_enter_leave(f, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_visit_stop && st.stopped && st.entered == 1 && st.left == 0 &&
			ec.enter_calls == 1 && ec.leave_calls == 0, "enter/leave: enter stop skips leave");
	}
	{
		WalkCtx ec;

		ec.leave_stop_depth = 1;
		check(Ctree_generic::walk_enter_leave(f, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_visit_stop && st.stopped && ec.leave_calls == 1, "enter/leave: leave stop");
	}
	{
		WalkCtx ec;

		ec.bad_depth = 0;
		check(Ctree_generic::walk_enter_leave(f, walk_enter_cb, walk_leave_cb, &ec, &st) ==
			tree_walk_invalid && st.invalid, "enter/leave: invalid return");
	}
}

static int trait_type_cmp(const tree_node *a, const tree_node *b, void *ctx)
{
	(void)ctx;
	if (a->type < b->type) return -1;
	if (a->type > b->type) return 1;
	return 0;
}

static bool trait_type_eq(const tree_node *a, const tree_node *b, void *ctx)
{
	(void)ctx;
	return a->type == b->type;
}

static unsigned long long trait_type_hash(const tree_node *a, void *ctx)
{
	(void)ctx;
	return tree_payload::hash_combine(0x74797065ULL, (unsigned long long)(unsigned int)a->type);
}

static int trait_reverse_cmp(const tree_node *a, const tree_node *b, void *ctx)
{
	(void)ctx;
	return Ctree_generic::compare_nodes(b, a, nullptr);
}

static tree_payload make_i(int x)
{
	return tree_payload::make_int(x);
}

struct PredAuditCtx
{
	int calls;
	int mod;
	PredAuditCtx(int m = 2) : calls(0), mod(m) {}
};

static bool pred_audit_mod(void *ctx, const tree_node *n)
{
	PredAuditCtx *pc = (PredAuditCtx *)ctx;
	tree_payload v = Ctree_generic::value_of(n);

	pc->calls++;
	return v.is_numeric() && (v.as_int() % pc->mod) == 0;
}

static bool pred_audit_positive(void *ctx, const tree_node *n)
{
	PredAuditCtx *pc = (PredAuditCtx *)ctx;

	pc->calls++;
	return Ctree_generic::value_of(n).as_real() > 0.0;
}

static void test_generic_compare_iso_hash()
{
	// ---- G11 compare/equal/content_hash flags & forest malformed roots ----
	{
		Ctree t;
		tree_node *r = t.new_root(make_i(10), "root");

		t.new_child(r, make_i(20), "a");
		t.new_child(r, make_i(30), "b");
		r->type = 1;
		r->property = 2;
		{
			Ctree c = t;
			bool ok = true;

			for (unsigned fl = 0; fl < 8; ++fl)
			{
				int cmp = 9;
				unsigned long long h1 = 0;
				unsigned long long h2 = 0;

				if (!Ctree_generic::equal(t.root(0), c.root(0), nullptr, fl)) ok = false;
				if (!Ctree_generic::compare(t.root(0), c.root(0), cmp, nullptr, fl) || cmp != 0)
					ok = false;
				if (!Ctree_generic::content_hash(t.root(0), h1, nullptr, fl) ||
					!Ctree_generic::content_hash(c.root(0), h2, nullptr, fl) || h1 != h2)
					ok = false;
			}
			check(ok, "gcmp: equal/compare/content_hash consistent for copies across flags");
		}
		// Value change only.
		{
			Ctree v = t;

			v.root(0)->set_payload(make_i(11));
			check(!Ctree_generic::equal(t.root(0), v.root(0), nullptr, tree_match_values) &&
				Ctree_generic::equal(t.root(0), v.root(0), nullptr, tree_match_labels) &&
				Ctree_generic::equal(t.root(0), v.root(0), nullptr, tree_match_type_property),
				"gcmp: flags select value/label/type_property");
			{
				int cmp = 9;

				check(Ctree_generic::compare(t.root(0), v.root(0), cmp, nullptr,
					tree_match_values) && cmp < 0, "gcmp: value compare order");
			}
		}
		// Label change only; type/property change only.
		{
			Ctree l = t;
			Ctree tp = t;
			int cmp = 9;

			l.root(0)->label = "other";
			tp.root(0)->type = 9;
			check(!Ctree_generic::equal(t.root(0), l.root(0), nullptr, tree_match_labels) &&
				Ctree_generic::equal(t.root(0), l.root(0), nullptr, tree_match_values) &&
				Ctree_generic::equal(t.root(0), l.root(0), nullptr, tree_match_type_property),
				"gcmp: label flag isolation");
			check(!Ctree_generic::equal(t.root(0), tp.root(0), nullptr, tree_match_type_property) &&
				Ctree_generic::equal(t.root(0), tp.root(0), nullptr, tree_match_values),
				"gcmp: type/property flag isolation");
			check(Ctree_generic::compare(t.root(0), l.root(0), cmp, nullptr,
				tree_match_labels) && cmp > 0, "gcmp: label compare order");
		}
		// Child-count ordering happens after metadata and before children.
		{
			Ctree more;
			tree_node *mr = more.new_root(make_i(10), "root");
			int cmp = 0;

			more.new_child(mr, make_i(1), "x");
			more.new_child(mr, make_i(2), "y");
			more.new_child(mr, make_i(3), "z");
			check(Ctree_generic::compare(t.root(0), more.root(0), cmp, nullptr,
				tree_match_default) && cmp < 0, "gcmp: child count ordering");
		}
	}
	// Forest compare: malformed roots anywhere must fail atomically (out unchanged).
	{
		Ctree a;
		Ctree b;
		Ctree bad;
		tree_node *r1 = a.new_root(make_i(1), "a1");
		tree_node *r2 = b.new_root(make_i(2), "b1");
		tree_node *r3 = b.new_root(make_i(3), "b2");
		int out = 7;

		(void)r1;
		(void)r2;
		(void)r3;
		check(Ctree_generic::compare(a, b, out) && out < 0, "gcmp: forest valid count mismatch");
		// Extra malformed root in b.
		{
			Ctree b2 = b;
			tree_node *badroot = b2.root(1);

			badroot->sub_node.push_back((void *)badroot);//self cycle
			out = 7;
			check(!Ctree_generic::compare(a, b2, out) && out == 7,
				"gcmp: forest compare rejects malformed extra root (a<b)");
			out = 7;
			check(!Ctree_generic::compare(b2, a, out) && out == 7,
				"gcmp: forest compare rejects malformed extra root (b>a)");
		}
		// Malformed trailing root after an early difference at root 0.
		{
			Ctree c1;
			Ctree c2;

			c1.new_root(make_i(1), "x");
			c2.new_root(make_i(2), "y");
			{
				tree_node *tr = c2.new_root(make_i(3), "z");

				tr->sub_node.push_back((void *)tr);
			}
			out = 7;
			check(!Ctree_generic::compare(c1, c2, out) && out == 7,
				"gcmp: forest compare validates trailing malformed root before early diff");
		}
		// Identical malformed forests must fail too.
		{
			Ctree x;

			bad.new_root(make_i(1), "m");
			x.new_root(make_i(1), "m");
			{
				tree_node *tr = x.root(0);

				tr->sub_node.push_back((void *)tr);
			}
			out = 7;
			check(!Ctree_generic::compare(x, x, out) && out == 7,
				"gcmp: forest compare rejects malformed identical forest");
		}
	}
	// Null root rules.
	{
		int out = 7;
		Ctree t;

		t.new_root(make_i(1), "n");
		{
			Ctree malformed;
			tree_node *mr = malformed.new_root(make_i(1), "m");

			mr->sub_node.push_back((void *)mr);
			out = 7;
			check(!Ctree_generic::compare((tree_node *)nullptr, malformed.root(0), out) &&
				out == 7, "gcmp: null vs malformed returns false, out unchanged");
			out = 7;
			check(!Ctree_generic::compare(malformed.root(0), (tree_node *)nullptr, out) &&
				out == 7, "gcmp: malformed vs null returns false");
		}
		out = 7;
		check(Ctree_generic::compare((tree_node *)nullptr, (tree_node *)nullptr, out) &&
			out == 0, "gcmp: null vs null 0");
		out = 7;
		check(Ctree_generic::compare((tree_node *)nullptr, t.root(0), out) && out == -1 &&
			Ctree_generic::compare(t.root(0), (tree_node *)nullptr, out) && out == 1,
			"gcmp: null vs non-null order");
	}

	// ---- JSON-free tree predicates: is_bst / is_symmetric / find / predicates ----
	{
		Ctree bst;
		tree_node *r = bst.new_root(make_i(2), "r");

		bst.new_child(r, make_i(1), "l");
		bst.new_child(r, make_i(3), "rr");
		check(Ctree_generic::is_binary_tree(r) && Ctree_generic::is_bst(r, nullptr),
			"gpred: valid BST");
		check(Ctree_generic::is_binary_tree((const tree_node *)nullptr) &&
			Ctree_generic::is_bst((const tree_node *)nullptr, nullptr) &&
			Ctree_generic::is_symmetric((const tree_node *)nullptr, nullptr),
			"gpred: null root true");
		{
			Ctree dup;
			tree_node *dr = dup.new_root(make_i(2), "r");

			dup.new_child(dr, make_i(2), "l");
			check(!Ctree_generic::is_bst(dr, nullptr), "gpred: duplicate key rejects BST");
		}
		{
			Ctree bad;
			tree_node *br = bad.new_root(make_i(2), "r");

			bad.new_child(br, make_i(3), "l");
			bad.new_child(br, make_i(1), "rr");
			check(!Ctree_generic::is_bst(br, nullptr), "gpred: unordered tree rejects BST");
		}
		{
			tree_traits rev;
			Ctree rv;
			tree_node *rr = rv.new_root(make_i(2), "r");

			rv.new_child(rr, make_i(3), "l");
			rv.new_child(rr, make_i(1), "rr");
			rev.compare_node = trait_reverse_cmp;
			check(Ctree_generic::is_bst(rr, &rev) && !Ctree_generic::is_bst(rr, nullptr),
				"gpred: is_bst respects reverse compare trait");
		}
		// shape/malformed rejects
		{
			Ctree three;
			tree_node *tr = three.new_root(make_i(2), "r");

			three.new_child(tr, make_i(1), "a");
			three.new_child(tr, make_i(2), "b");
			three.new_child(tr, make_i(3), "c");
			check(!Ctree_generic::is_binary_tree(tr) && !Ctree_generic::is_bst(tr, nullptr) &&
				!Ctree_generic::is_symmetric(tr, nullptr), "gpred: non-binary rejects");
		}
		{
			tree_node a;
			tree_node b;
			Ctree dummy;
			tree_node root;

			a.value = 1;
			b.value = 1;
			root.value = 2;
			root.sub_node.push_back((void *)&a);
			root.sub_node.push_back((void *)&b);
			check(Ctree_generic::is_symmetric(&root, nullptr), "gpred: simple mirror symmetric");
			check(Ctree_generic::is_binary_tree(&root), "gpred: stack binary accepted");
			(void)dummy;
		}
		// Symmetric values/shapes.
		{
			Ctree sym;
			tree_node *sr = sym.new_root(make_i(1), "r");
			tree_node *sl = sym.new_child(sr, make_i(2), "l");
			tree_node *srr = sym.new_child(sr, make_i(2), "rr");
			tree_node *ll = sym.new_child(sl, make_i(4), "ll");
			tree_node *lr = sym.new_child(sl, make_i(5), "lr");
			tree_node *rl = sym.new_child(srr, make_i(5), "rl");
			tree_node *rr = sym.new_child(srr, make_i(4), "rr");

			(void)lr;
			(void)rl;
			check(Ctree_generic::is_symmetric(sr, nullptr), "gpred: mirror tree symmetric");
			rr->set_payload(make_i(6));
			check(!Ctree_generic::is_symmetric(sr, nullptr), "gpred: value mismatch asymmetric");
			rr->set_payload(make_i(4));
			ll->label = "different-label";
			check(Ctree_generic::is_symmetric(sr, nullptr), "gpred: labels ignored by symmetry");
		}
		// find_value and predicate semantics.
		{
			Ctree f;
			tree_node *fr = f.new_root(make_i(1), "r");
			tree_node *fc = f.new_child(fr, make_i(2), "c");
			tree_node *legacy = f.new_child(fr, 0, "legacy");

			legacy->value = 7;
			check(Ctree_generic::find_value(fr, make_i(2)) == fc, "gpred: find_value payload");
			check(Ctree_generic::find_value(fr, tree_payload::make_uint(2)) == fc,
				"gpred: find_value numeric equivalence");
			check(Ctree_generic::find_value(fr, make_i(7)) == legacy,
				"gpred: find_value legacy value fallback");
			check(Ctree_generic::find_value(fr, make_i(99)) == nullptr &&
				Ctree_generic::find_value((const tree_node *)nullptr, make_i(1)) == nullptr,
				"gpred: find_value miss/null");
			{
				PredAuditCtx pc;

				check(Ctree_generic::find_if(fr, pred_audit_mod, &pc) == fc,
					"gpred: find_if preorder first match");
				pc = PredAuditCtx();
				check(Ctree_generic::count_if(fr, pred_audit_mod, &pc) == 1 &&
					pc.calls == 3, "gpred: count_if counts unique nodes once");
				pc = PredAuditCtx();
				check(Ctree_generic::any(fr, pred_audit_mod, &pc) && pc.calls == 2,
					"gpred: any true and stops early");
				pc = PredAuditCtx();
				check(!Ctree_generic::all(fr, pred_audit_mod, &pc) && pc.calls == 1,
					"gpred: all false and stops early");
				pc = PredAuditCtx();
				check(Ctree_generic::all(fr, pred_audit_positive, &pc) && pc.calls == 3,
					"gpred: all true");
				pc = PredAuditCtx();
				check(Ctree_generic::find_if(fr, (tree_predicate_fn)nullptr, &pc) == nullptr &&
					Ctree_generic::count_if(fr, (tree_predicate_fn)nullptr, &pc) == 0 &&
					!Ctree_generic::any(fr, (tree_predicate_fn)nullptr, &pc) &&
					Ctree_generic::all(fr, (tree_predicate_fn)nullptr, &pc) &&
					Ctree_generic::find_if((const tree_node *)nullptr, pred_audit_mod, &pc) == nullptr,
					"gpred: null predicate/root rules");
			}
			{
				tree_node r;
				tree_node a;
				PredAuditCtx pc;

				r.value = 1;
				a.value = 2;
				r.sub_node.push_back((void *)&a);
				r.sub_node.push_back((void *)&a);//shared child
				check(Ctree_generic::count_if(&r, pred_audit_mod, &pc) == 1 &&
					pc.calls == 2, "gpred: shared child counted once");
				check(Ctree_generic::find_if(&r, pred_audit_mod, &pc) == &a &&
					Ctree_generic::any(&r, pred_audit_mod, &pc) &&
					!Ctree_generic::all(&r, pred_audit_mod, &pc),
					"gpred: shared child predicates");
			}
		}
	}

	// ---- Isomorphism / hashes / traits ----
	{
		Ctree a;
		Ctree b;
		Ctree c;
		tree_node *ar = a.new_root(make_i(1), "root");
		tree_node *br = b.new_root(make_i(1), "root");
		tree_node *cr = c.new_root(make_i(1), "root");
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;

		a.new_child(ar, make_i(2), "c1");
		a.new_child(ar, make_i(3), "c2");
		b.new_child(br, make_i(3), "c2");
		b.new_child(br, make_i(2), "c1");
		c.new_child(cr, make_i(2), "c1");
		c.new_child(cr, make_i(4), "c2");
		check(Ctree_generic::rooted_isomorphic(ar, br) && Ctree_generic::isomorphic(ar, br) &&
			!Ctree_generic::rooted_isomorphic(ar, cr) && !Ctree_generic::isomorphic(ar, cr),
			"giso: child-order iso and value mismatch");
		check(Ctree_generic::rooted_isomorphic(ar, ar) && Ctree_generic::isomorphic(ar, ar) &&
			Ctree_generic::isomorphic(ar, c.root(0)) == false, "giso: overlapping same-tree iso");
		check(Ctree_generic::rooted_iso_hash(ar, h1) && Ctree_generic::rooted_iso_hash(br, h2) &&
			h1 == h2, "giso: rooted_iso_hash child-order independent");
		check(Ctree_generic::canonical_hash(ar, h1) && Ctree_generic::canonical_hash(br, h2) &&
			h1 == h2, "giso: canonical_hash child-order independent");
		check(Ctree_generic::canonical_hash(ar, h1) &&
			Ctree_generic::rooted_iso_hash(ar, h2) && h1 == h2,
			"giso: canonical_hash matches rooted_iso_hash");
		check(Ctree_generic::iso_hash(ar, h1) && Ctree_generic::iso_hash(br, h2) &&
			h1 == h2, "giso: iso_hash sanity");
		// Pure structural flags ignore values/labels.
		{
			Ctree sv;
			tree_node *sr = sv.new_root(make_i(99), "zzz");

			sv.new_child(sr, make_i(88), "yyy");
			sv.new_child(sr, make_i(77), "xxx");
			check(Ctree_generic::isomorphic(ar, sr, nullptr, tree_match_none) &&
				!Ctree_generic::isomorphic(ar, sr, nullptr, tree_match_values),
				"giso: structural-only flags");
		}
		// Unrooted path re-rooted at center: isomorphic but not rooted-isomorphic.
		{
			Ctree p1;
			Ctree p2;
			tree_node *n1 = p1.new_root(make_i(1), "1");
			tree_node *n2 = p1.new_child(n1, make_i(2), "2");
			tree_node *n3 = p1.new_child(n2, make_i(3), "3");
			tree_node *n4 = p1.new_child(n3, make_i(4), "4");

			p1.new_child(n4, make_i(5), "5");
			{
				tree_node *m3 = p2.new_root(make_i(3), "3");
				tree_node *m2 = p2.new_child(m3, make_i(2), "2");
				tree_node *m4 = p2.new_child(m3, make_i(4), "4");

				p2.new_child(m2, make_i(1), "1");
				p2.new_child(m4, make_i(5), "5");
			}
			check(!Ctree_generic::rooted_isomorphic(p1.root(0), p2.root(0)) &&
				Ctree_generic::isomorphic(p1.root(0), p2.root(0)),
				"giso: path re-rooted is unrooted-isomorphic only");
			check(Ctree_generic::iso_hash(p1.root(0), h1) &&
				Ctree_generic::iso_hash(p2.root(0), h2) && h1 == h2,
				"giso: iso_hash invariant under re-rooting");
		}
		// Unrooted star rooted at center vs leaf.
		{
			Ctree s1;
			Ctree s2;
			tree_node *c1n = s1.new_root(make_i(10), "c");
			tree_node *l1 = s2.new_root(make_i(11), "l");
			tree_node *c2n = s2.new_child(l1, make_i(10), "c");

			s1.new_child(c1n, make_i(11), "l");
			s1.new_child(c1n, make_i(12), "m");
			s1.new_child(c1n, make_i(13), "n");
			s2.new_child(c2n, make_i(12), "m");
			s2.new_child(c2n, make_i(13), "n");
			check(Ctree_generic::isomorphic(s1.root(0), s2.root(0)) &&
				!Ctree_generic::rooted_isomorphic(s1.root(0), s2.root(0)),
				"giso: star re-rooted is unrooted-isomorphic only");
		}
		// Negative: node count / flags / malformed / shared / cycle.
		{
			Ctree small;
			Ctree bad;
			tree_node *mr = bad.new_root(make_i(1), "root");

			small.new_root(make_i(1), "root");
			check(!Ctree_generic::isomorphic(ar, small.root(0)), "giso: node count mismatch");
			mr->sub_node.push_back((void *)mr);
			check(!Ctree_generic::isomorphic(mr, mr) && !Ctree_generic::rooted_isomorphic(mr, mr) &&
				!Ctree_generic::canonical_hash(mr, h1), "giso: cycle rejected");
			check(!Ctree_generic::isomorphic((tree_node *)nullptr, ar) &&
				!Ctree_generic::rooted_isomorphic(ar, (tree_node *)nullptr),
				"giso: null rejected");
			check(!Ctree_generic::canonical_hash((tree_node *)nullptr, h1) &&
				!Ctree_generic::iso_hash((tree_node *)nullptr, h1),
				"giso: null hash rejected");
		}
		// Flags: labels/type/property change breaks meta iso but not structural.
		{
			Ctree m = a;

			m.root(0)->label = "changed";
			m.root(0)->type = 5;
			check(!Ctree_generic::rooted_isomorphic(ar, m.root(0), nullptr, tree_match_labels) &&
				!Ctree_generic::rooted_isomorphic(ar, m.root(0), nullptr, tree_match_type_property) &&
				Ctree_generic::rooted_isomorphic(ar, m.root(0), nullptr, tree_match_values) &&
				Ctree_generic::rooted_isomorphic(ar, m.root(0), nullptr, tree_match_none),
				"giso: metadata flags");
		}
		// Traits: compare/equal/hash by node->type; payloads differ but types match.
		{
			Ctree ta;
			Ctree tb;
			tree_node *tar = ta.new_root(make_i(100), "x");
			tree_node *tbr = tb.new_root(make_i(200), "x");
			tree_traits tr;
			unsigned long long th1 = 0;
			unsigned long long th2 = 0;
			int cmp = 9;

			ta.new_child(tar, make_i(300), "y");
			tb.new_child(tbr, make_i(400), "y");
			tar->type = 7;
			tbr->type = 7;
			ta.root(0)->child(0)->type = 8;
			tb.root(0)->child(0)->type = 8;
			tr.compare_node = trait_type_cmp;
			tr.equal_node = trait_type_eq;
			tr.hash_node = trait_type_hash;
			check(!Ctree_generic::equal(ta.root(0), tb.root(0)) &&
				!Ctree_generic::rooted_isomorphic(ta.root(0), tb.root(0)),
				"gtrait: defaults distinguish payloads");
			check(Ctree_generic::equal(ta.root(0), tb.root(0), &tr) &&
				Ctree_generic::compare(ta.root(0), tb.root(0), cmp, &tr) && cmp == 0 &&
				Ctree_generic::rooted_isomorphic(ta.root(0), tb.root(0), &tr) &&
				Ctree_generic::isomorphic(ta.root(0), tb.root(0), &tr) &&
				Ctree_generic::content_hash(ta.root(0), th1, &tr) &&
				Ctree_generic::content_hash(tb.root(0), th2, &tr) && th1 == th2 &&
				Ctree_generic::canonical_hash(ta.root(0), th1, &tr) &&
				Ctree_generic::canonical_hash(tb.root(0), th2, &tr) && th1 == th2 &&
				Ctree_generic::rooted_iso_hash(ta.root(0), th1, &tr) &&
				Ctree_generic::rooted_iso_hash(tb.root(0), th2, &tr) && th1 == th2,
				"gtrait: type-based traits make trees equal/iso/hash-equal");
		}
	}
	// Forest content/canonical hashes: order matters for content, not canonical.
	{
		Ctree f1;
		Ctree f2;
		unsigned long long ch1 = 0;
		unsigned long long ch2 = 0;
		unsigned long long ca1 = 0;
		unsigned long long ca2 = 0;
		unsigned long long em1 = 0;
		unsigned long long em2 = 0;

		f1.new_root(make_i(1), "a");
		f1.new_root(make_i(2), "b");
		f2.new_root(make_i(2), "b");
		f2.new_root(make_i(1), "a");
		check(Ctree_generic::content_hash(f1, ch1) && Ctree_generic::content_hash(f2, ch2) &&
			ch1 != ch2, "gforest: content_hash is root-order sensitive");
		check(Ctree_generic::canonical_hash(f1, ca1) && Ctree_generic::canonical_hash(f2, ca2) &&
			ca1 == ca2, "gforest: canonical_hash is root-order independent");
		{
			Ctree e1;
			Ctree e2;

			check(Ctree_generic::canonical_hash(e1, em1) && Ctree_generic::canonical_hash(e2, em2) &&
				em1 == em2, "gforest: empty forest canonical hash stable");
			check(Ctree_generic::content_hash(e1, ch1) && Ctree_generic::content_hash(e2, ch2) &&
				ch1 == ch2, "gforest: empty forest content hash stable");
		}
		{
			Ctree bad;
			tree_node *br = bad.new_root(make_i(1), "a");
			int out = 7;

			br->sub_node.push_back((void *)br);
			ca1 = 123;
			check(!Ctree_generic::canonical_hash(bad, ca1) && ca1 == 123,
				"gforest: malformed root fails canonical_hash atomically");
			ch1 = 456;
			check(!Ctree_generic::content_hash(bad, ch1) && ch1 == 456,
				"gforest: malformed root fails content_hash atomically");
			check(!Ctree_generic::compare(f1, bad, out) && out == 7,
				"gforest: malformed forest compare atomic");
		}
	}
}

struct FoldAuditCtx
{
	std::vector<size_t> idx;
	int stop_at;
	int bad_at;
	int skip_at;
	FoldAuditCtx() : stop_at(-1), bad_at(-1), skip_at(-1) {}
};

static int fold_audit_cb(void *ctx, const tree_node *node, size_t index)
{
	FoldAuditCtx *fc = (FoldAuditCtx *)ctx;

	(void)node;
	fc->idx.push_back(index);
	if (fc->bad_at >= 0 && index == (size_t)fc->bad_at) return 77;
	if (fc->stop_at >= 0 && index == (size_t)fc->stop_at) return tree_visit_stop;
	if (fc->skip_at >= 0 && index == (size_t)fc->skip_at) return tree_visit_skip;
	return tree_visit_continue;
}

static bool map_identity_cb(void *ctx, const tree_node *node, tree_payload &out)
{
	(void)ctx;
	out = Ctree_generic::value_of(node);
	return true;
}

static bool keep_all_cb(void *ctx, const tree_node *node)
{
	(void)ctx;
	(void)node;
	return true;
}

static bool zip_identity_cb(void *ctx, const tree_payload &a, const tree_payload &b, tree_payload &out)
{
	(void)ctx;
	(void)b;
	out = a;
	return true;
}

struct ZipAuditCtx
{
	int calls;
	ZipAuditCtx() : calls(0) {}
};

static bool zip_audit_cb(void *ctx, const tree_payload &a, const tree_payload &b, tree_payload &out)
{
	ZipAuditCtx *zc = (ZipAuditCtx *)ctx;

	zc->calls++;
	out = tree_payload::make_int(a.as_int() + b.as_int());
	return true;
}

struct TransAuditCtx
{
	int calls;
	int fail_at;
	TransAuditCtx() : calls(0), fail_at(-1) {}
};

static bool trans_audit_cb(void *ctx, const tree_node *node, tree_payload &value)
{
	TransAuditCtx *tc = (TransAuditCtx *)ctx;
	int idx = tc->calls++;

	(void)node;
	if (tc->fail_at >= 0 && idx == tc->fail_at) return false;
	value = tree_payload::make_int(value.as_int() + 10);
	return true;
}

static bool node_data_is(const tree_node *n, UdataType type, long long v)
{
	if (n == nullptr) return false;
	if (n->data.type != type) return false;
	if (type == UdataType::int_i) return n->data.data.i == (int)v;
	if (type == UdataType::long_long_ll) return n->data.data.ll == v;
	return false;
}

static void test_generic_dp_transform_audit()
{
	// ---- Weight aggregates must reject malformed trees atomically ----
	{
		long long out = 123;
		tree_node bad;
		tree_node cyc;
		tree_node ch;
		tree_node shared_root;
		tree_node shared_child;

		bad.value = 5;
		bad.sub_node.push_back((void *)nullptr);
		check(!Ctree_generic::sum_weights(&bad, out) && out == 123 &&
			!Ctree_generic::min_weight(&bad, out) && out == 123 &&
			!Ctree_generic::max_weight(&bad, out) && out == 123,
			"gdp: null child rejects weight aggregates");
		cyc.value = 1;
		ch.value = 2;
		cyc.sub_node.push_back((void *)&ch);
		ch.sub_node.push_back((void *)&cyc);
		check(!Ctree_generic::sum_weights(&cyc, out) && out == 123 &&
			!Ctree_generic::min_weight(&cyc, out) && out == 123 &&
			!Ctree_generic::max_weight(&cyc, out) && out == 123,
			"gdp: cycle rejects weight aggregates");
		shared_root.value = 1;
		shared_child.value = 2;
		shared_root.sub_node.push_back((void *)&shared_child);
		shared_root.sub_node.push_back((void *)&shared_child);
		check(!Ctree_generic::sum_weights(&shared_root, out) && out == 123 &&
			!Ctree_generic::min_weight(&shared_root, out) && out == 123 &&
			!Ctree_generic::max_weight(&shared_root, out) && out == 123,
			"gdp: shared child rejects weight aggregates");
		check(!Ctree_generic::max_path_sum(&bad, out) && out == 123 &&
			!Ctree_generic::max_path_sum(&shared_root, out) && out == 123 &&
			!Ctree_generic::max_path_sum(&cyc, out) && out == 123 &&
			!Ctree_generic::tree_max_independent_set(&bad, out) && out == 123 &&
			!Ctree_generic::tree_max_independent_set(&shared_root, out) && out == 123 &&
			!Ctree_generic::tree_max_independent_set(&cyc, out) && out == 123,
			"gdp: malformed trees reject DP atomically");
	}
	{
		Ctree w;
		tree_node *r = w.new_root(tree_payload::make_int(LLONG_MAX));

		w.new_child(r, make_i(1));
		{
			long long out = 123;
			long long mn = 123;
			long long mx = 123;

			check(Ctree_generic::sum_weights(r, out) && out == LLONG_MIN &&
				Ctree_generic::min_weight(r, mn) && mn == 1 &&
				Ctree_generic::max_weight(r, mx) && mx == LLONG_MAX,
				"gdp: sum wrap and signed min/max");
			check(Ctree_generic::sum_weights((const tree_node *)nullptr, out) && out == 0 &&
				!Ctree_generic::min_weight((const tree_node *)nullptr, out) && out == 0 &&
				!Ctree_generic::max_weight((const tree_node *)nullptr, out) && out == 0,
				"gdp: null root aggregate rules");
		}
	}
	// ---- Paths, fold, DP negative/wrap/boundary ----
	{
		Ctree t;
		tree_node *r = t.new_root(make_i(1), "r");
		tree_node *a = t.new_child(r, make_i(2), "a");
		tree_node *b = t.new_child(r, make_i(3), "b");
		tree_node *x = t.new_child(a, make_i(4), "x");
		tree_node *y = t.new_child(a, make_i(5), "y");
		std::vector<const tree_node *> path;
		long long out = 123;
		FoldAuditCtx fc;

		check(Ctree_generic::path_nodes(r, x, b, path) && path.size() == 4 &&
			path[0] == x && path[1] == a && path[2] == r && path[3] == b,
			"gpath: x->b inclusive order");
		check(Ctree_generic::path_nodes(r, x, y, path) && path.size() == 3 &&
			path[0] == x && path[1] == a && path[2] == y, "gpath: x->y order");
		check(Ctree_generic::path_nodes(r, a, a, path) && path.size() == 1 && path[0] == a,
			"gpath: a==a single node");
		{
			tree_node other;

			other.value = 1;
			check(!Ctree_generic::path_nodes(r, x, &other, path) && path.empty(),
				"gpath: unreachable node rejected");
		}
		check(!Ctree_generic::path_nodes(r, (const tree_node *)nullptr, b, path) && path.empty() &&
			!Ctree_generic::path_nodes((const tree_node *)nullptr, x, b, path) && path.empty(),
			"gpath: null endpoints rejected");
		check(!Ctree_generic::path_nodes(r, x, r, path) || path.size() == 3,
			"gpath: path to root valid");
		check(Ctree_generic::path_sum(r, x, b, out) && out == 10,
			"gpath: path_sum values");
		{
			Ctree ov;
			tree_node *r1 = ov.new_root(tree_payload::make_int(LLONG_MAX));
			tree_node *c1 = ov.new_child(r1, make_i(1));

			check(Ctree_generic::path_sum(r1, r1, c1, out) && out == LLONG_MIN,
				"gpath: path_sum wraps modulo 2^64");
			check(!Ctree_generic::path_sum(r1, c1, (const tree_node *)nullptr, out) &&
				out == LLONG_MIN, "gpath: path_sum failure leaves out");
		}
		{
			Ctree neg;
			tree_node *nr = neg.new_root(make_i(-10));
			tree_node *nc = neg.new_child(nr, make_i(-5));

			check(Ctree_generic::path_min(nr, nr, nc, out) && out == -10 &&
				Ctree_generic::path_max(nr, nr, nc, out) && out == -5,
				"gpath: negative path min/max");
			check(!Ctree_generic::path_min(nr, (const tree_node *)nullptr, nc, out) &&
				out == -5, "gpath: path_min failure leaves out");
			check(Ctree_generic::max_path_sum(nr, out) && out == -5,
				"gdp: max_path_sum negative single/path");
			out = 123;
			check(Ctree_generic::tree_max_independent_set(nr, out) && out == 0,
				"gdp: MIS allows empty set on negative weights");
		}
		// fold: stop counts processed; invalid reports processed; skip continues.
		fc = FoldAuditCtx();
		fc.stop_at = 2;
		{
			size_t count = 99;

			check(Ctree_generic::fold_path(r, x, b, fold_audit_cb, &fc, &count) &&
				count == 3 && fc.idx.size() == 3 && fc.idx[0] == 0 && fc.idx[2] == 2,
				"gpath: fold stop counts processed nodes");
		}
		fc = FoldAuditCtx();
		fc.bad_at = 1;
		{
			size_t count = 99;

			check(!Ctree_generic::fold_path(r, x, b, fold_audit_cb, &fc, &count) &&
				count == 1 && fc.idx.size() == 2, "gpath: fold invalid result reports count");
		}
		fc = FoldAuditCtx();
		fc.skip_at = 1;
		{
			size_t count = 0;

			check(Ctree_generic::fold_path(r, x, b, fold_audit_cb, &fc, &count) &&
				count == 4 && fc.idx.size() == 4, "gpath: fold skip treated as continue");
		}
		{
			size_t count = 99;

			check(!Ctree_generic::fold_path(r, x, b, (tree_path_fn)nullptr, &fc, &count) &&
				count == 0, "gpath: fold null callback");
			check(!Ctree_generic::fold_path(r, x, (const tree_node *)nullptr,
				fold_audit_cb, &fc, &count) && count == 0, "gpath: fold missing path");
		}
		check(Ctree_generic::max_path_sum(r, out) && out == 11,
			"gdp: max_path_sum picks 4+2+5 path");
	}
	// ---- G11 transforms: legacy data copy + zip shape precheck + failure ----
	{
		Ctree src;
		tree_node *r = src.new_root(make_i(1), "r");
		tree_node *a = src.new_child(r, 7, "a");
		tree_node *b = src.new_child(a, make_i(3), "b");
		Ctree dst;

		r->type = 11;
		r->property = -12;
		r->data.type = UdataType::int_i;
		r->data.data.i = 42;
		r->data.len = 1;
		a->data.type = UdataType::long_long_ll;
		a->data.data.ll = 77;
		a->data.len = 1;
		b->data.type = UdataType::int_i;
		b->data.data.i = 99;
		b->data.len = 1;
		// map_values
		check(Ctree_generic::map_values(r, map_identity_cb, nullptr, dst) &&
			dst.size() == 3 && node_data_is(dst.root(0), UdataType::int_i, 42) &&
			node_data_is(dst.root(0)->child(0), UdataType::long_long_ll, 77) &&
			node_data_is(dst.root(0)->child(0)->child(0), UdataType::int_i, 99) &&
			dst.root(0)->type == 11 && dst.root(0)->property == -12 &&
			dst.root(0)->child(0)->value == 7 && dst.root(0)->child(0)->label == "a",
			"gtr: map_values copies legacy data/value/type/property/label");
		// prune_clone
		check(Ctree_generic::prune_clone(r, keep_all_cb, nullptr, dst) == 3 &&
			dst.size() == 3 && node_data_is(dst.root(0), UdataType::int_i, 42) &&
			node_data_is(dst.root(0)->child(0), UdataType::long_long_ll, 77) &&
			node_data_is(dst.root(0)->child(0)->child(0), UdataType::int_i, 99),
			"gtr: prune_clone copies legacy data");
		// zip_values from a identity
		check(Ctree_generic::zip_values(r, r, zip_identity_cb, nullptr, dst) &&
			dst.size() == 3 && node_data_is(dst.root(0), UdataType::int_i, 42) &&
			node_data_is(dst.root(0)->child(0), UdataType::long_long_ll, 77) &&
			node_data_is(dst.root(0)->child(0)->child(0), UdataType::int_i, 99),
			"gtr: zip_values copies legacy data from a");
		// filter_clone consistency
		check(Ctree_generic::filter_clone(r, keep_all_cb, nullptr, dst) == 3 &&
			dst.size() == 3 && node_data_is(dst.root(0), UdataType::int_i, 42) &&
			node_data_is(dst.root(0)->child(0), UdataType::long_long_ll, 77),
			"gtr: filter_clone copies legacy data");
		// zip shape mismatch must not invoke the callback (prechecked).
		{
			Ctree small;
			Ctree big;
			Ctree z;
			ZipAuditCtx zc;

			small.new_root(1, "s");
			big.new_root(1, "s");
			big.new_child(big.root(0), 2, "extra");
			check(!Ctree_generic::zip_values(small.root(0), big.root(0),
				zip_audit_cb, &zc, z) && z.empty() && zc.calls == 0,
				"gtr: zip shape mismatch rejected before callback");
		}
		// zip legacy metadata/data from a, payload from fn.
		{
			Ctree t2;
			Ctree z;
			tree_node *zr = t2.new_root(make_i(10), "b-root");
			tree_node *zc1 = t2.new_child(zr, make_i(20), "b-child");
			ZipAuditCtx zc;

			zr->type = 5;
			zr->property = 6;
			zr->data.type = UdataType::int_i;
			zr->data.data.i = 8;
			zr->data.len = 1;
			zc1->data.type = UdataType::int_i;
			zc1->data.data.i = 9;
			zc1->data.len = 1;
			t2.new_child(zc1, make_i(30), "b-leaf");
			check(Ctree_generic::zip_values(r, t2.root(0), zip_audit_cb, &zc, z) &&
				zc.calls == 3 && z.size() == 3 &&
				z.root(0)->payload == make_i(11) &&
				z.root(0)->label == "r" && z.root(0)->type == 11 &&
				z.root(0)->property == -12 &&
				node_data_is(z.root(0), UdataType::int_i, 42) &&
				z.root(0)->child(0)->payload == make_i(27) &&
				z.root(0)->child(0)->label == "a" &&
				z.root(0)->child(0)->value == 7 &&
				node_data_is(z.root(0)->child(0), UdataType::long_long_ll, 77) &&
				z.root(0)->child(0)->child(0)->payload == make_i(33),
				"gtr: zip uses fn payload + a's legacy fields/data");
		}
	}
	// ---- transform_payloads failure restores current node, earlier stay ----
	{
		Ctree t;
		tree_node *r = t.new_root(make_i(1), "r");
		tree_node *c = t.new_child(r, make_i(2), "c");
		TransAuditCtx tc;
		size_t count = 99;

		tc.fail_at = 1;
		check(!Ctree_generic::transform_payloads(r, trans_audit_cb, &tc, &count) &&
			tc.calls == 2 && count == 1 && r->payload == make_i(11) &&
			c->payload == make_i(2), "gtr: transform failure restores current node only");
		check(!Ctree_generic::transform_payloads(r, (tree_transform_fn)nullptr, &tc, &count) &&
			count == 0, "gtr: transform null callback");
		{
			Ctree empty;

			check(Ctree_generic::transform_payloads(empty, trans_audit_cb, &tc, &count) &&
				count == 0, "gtr: transform empty forest succeeds");
		}
	}
}

static bool codec_trees_equal_all(const Ctree &a, const Ctree &b)
{
	size_t i;

	if (a.root_count() != b.root_count()) return false;
	for (i = 0; i < a.root_count(); ++i)
	{
		if (!Ctree_generic::equal(a.root(i), b.root(i), nullptr, tree_match_all)) return false;
	}
	return true;
}

static void test_codec_limits_and_boundaries()
{
	Ctree out;
	std::string err;
	std::string enc;

	// ---- hard node-limit clamp: max_nodes can lower, not raise, 1,000,000 ----
	check(!Ctree_codec::decode("tree-codec/1\nroots 1000001\n", out, &err, 2000000) &&
		err.find("bad roots") != std::string::npos && out.empty(),
		"codec: v1 roots claim clamped to hard limit");
	err.clear();
	check(!Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 1000001 -\n", out, &err, 2000000) &&
		err.find("invalid child count") != std::string::npos,
		"codec: v1 child claim clamped to hard limit");
	err.clear();
	check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1000001\n", out, &err, 2000000) &&
		err.find("bad roots") != std::string::npos,
		"codec: v2 roots claim clamped to hard limit");
	err.clear();
	check(!Ctree_codec::decode_v2("tree-codec/2\nroots 1\nnode 1 0 0 1000001 - none -\n",
		out, &err, 2000000) && err.find("invalid child count") != std::string::npos,
		"codec: v2 child claim clamped to hard limit");
	err.clear();
	check(!Ctree_codec::decode_auto("tree-codec/2\nroots 1000001\n", out, &err, 2000000) &&
		err.find("bad roots") != std::string::npos,
		"codec: decode_auto clamps max_nodes");
	// max_nodes lowering still works; empty forest succeeds even with 0.
	check(!Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 -\n", out, &err, 0) &&
		out.empty(), "codec: max_nodes=0 rejects a node");
	check(Ctree_codec::decode("tree-codec/1\nroots 0\n", out, &err, 0) && out.empty() &&
		err.empty(), "codec: max_nodes=0 accepts empty forest");
	check(Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 -\n", out, &err, 1) &&
		out.size() == 1, "codec: max_nodes exact 1 accepted");

	// ---- v1 extremes, binary labels, CRLF/tabs/blank lines, canonical output ----
	{
		Ctree t;
		tree_node *r = t.new_root(LLONG_MIN, std::string("\x00\x01\x2d\xff\r\n\t x", 9));
		tree_node *c = t.new_child(r, LLONG_MAX, "-");
		tree_node *g = t.new_child(c, 0, "");
		tree_node *r2 = t.new_root(-1, std::string("\xc3\xa9", 2));

		r->type = INT_MIN;
		r->property = INT_MAX;
		c->type = INT_MAX;
		c->property = INT_MIN;
		t.new_child(g, 42, "leaf");
		(void)r2;
		check(Ctree_codec::encode(t, enc) && enc.find("tree-codec/1\nroots 2\n") == 0,
			"codec: v1 boundary tree encodes");
		check(Ctree_codec::decode(enc, out, &err) && out.size() == 5 &&
			codec_trees_equal_all(t, out), "codec: v1 binary labels/extremes roundtrip");
		{
			std::string enc2;

			check(Ctree_codec::encode(out, enc2) && enc2 == enc, "codec: v1 re-encode canonical");
		}
		{
			Ctree d2;
			std::string crlf;

			for (size_t i = 0; i < enc.size(); ++i)
			{
				if (enc[i] == '\n') crlf += "\r\n";
				else crlf.push_back(enc[i]);
			}
			crlf = "\r\n" + crlf + "\r\n";
			check(Ctree_codec::decode(crlf, d2, &err) && codec_trees_equal_all(t, d2),
				"codec: v1 CRLF + leading/trailing blank lines");
			check(Ctree_codec::decode_auto(crlf, d2, &err) && codec_trees_equal_all(t, d2),
				"codec: decode_auto v1 CRLF");
		}
	}
	// Uppercase hex label, tabs between fields, optional final newline.
	{
		Ctree d;

		check(Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 2D", d, &err) &&
			d.size() == 1 && d.root(0)->label == "-", "codec: uppercase hex label + no final newline");
		check(Ctree_codec::decode("tree-codec/1\nroots 1\nnode\t1\t0\t0\t1\t-\nnode 2 0 0 0 -\n", d, &err) &&
			d.size() == 2 && d.root(0)->sub_node_count() == 1,
			"codec: tab-separated fields accepted");
		check(Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 00\n", d, &err) &&
			d.root(0)->label == std::string("\0", 1), "codec: label 00 NUL preserved");
	}
	// v1 rejection matrix.
	{
		struct BadDoc
		{
			const char *doc;
			const char *what;
		};
		const BadDoc bad[] = {
			{ "", "empty" },
			{ "tree-codec/9\nroots 0\n", "wrong header" },
			{ " tree-codec/1\nroots 0\n", "leading space header" },
			{ "tree-codec/1 \nroots 0\n", "trailing space header" },
			{ "tree-codec/1\nnode 1 0 0 0 -\n", "node before roots" },
			{ "tree-codec/1\nroots 1\nroots 1\n", "duplicate roots line" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 -\nnode 2 0 0 0 -\n", "extra root" },
			{ "tree-codec/1\nroots 2\nnode 1 0 0 0 -\n", "missing root" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 2 -\nnode 2 0 0 0 -\n", "missing child" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0\n", "missing label field" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 - extra\n", "extra field" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 - \n", "trailing space" },
			{ "tree-codec/1\nroots 1\n node 1 0 0 0 -\n", "leading space node" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 - \r x\n", "CR in middle" },
			{ "tree-codec/1\nroots 1\nnode 9223372036854775808 0 0 0 -\n", "value overflow" },
			{ "tree-codec/1\nroots 1\nnode -9223372036854775809 0 0 0 -\n", "value underflow" },
			{ "tree-codec/1\nroots 1\nnode +1 0 0 0 -\n", "leading plus value" },
			{ "tree-codec/1\nroots 1\nnode 1 2147483648 0 0 -\n", "type overflow" },
			{ "tree-codec/1\nroots 1\nnode 1 -2147483649 0 0 -\n", "type underflow" },
			{ "tree-codec/1\nroots 1\nnode 1 0 2147483648 0 -\n", "property overflow" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 0\n", "odd label hex" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 0 zz\n", "nonhex label" },
			{ "tree-codec/1\nroots -1\n", "negative roots" },
			{ "tree-codec/1\nroots +1\n", "plus roots" },
			{ "tree-codec/1\nroots 18446744073709551616\n", "roots overflow" },
			{ "tree-codec/1\nroots 1\nnode 1 0 0 18446744073709551616 -\n", "child count overflow" },
			{ "tree-codec/1\nroots 1\nnode 1\0 0 0 0 -\n", "NUL in numeric field" }
		};
		bool ok = true;
		size_t i;
		size_t slen;

		for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
		{
			std::string doc;

			if (std::string(bad[i].what) == "NUL in numeric field")
			{
				doc = std::string("tree-codec/1\nroots 1\nnode 1", 27);
				doc.push_back('\0');
				doc += " 0 0 0 -\n";
			}
			else
			{
				doc = bad[i].doc;
			}
			slen = doc.size();
			if (Ctree_codec::decode(doc, out, &err) || !out.empty() || err.empty() ||
				out.root_count() != 0)
			{
				ok = false;
				check(false, bad[i].what);
			}
			(void)slen;
		}
		check(ok, "codec: v1 malformed matrix rejected atomically");
	}
	// ---- encode failure cases (v1/v2) ----
	{
		std::string e;
		tree_node a;
		tree_node b;
		tree_node cyc;

		check(!Ctree_codec::encode((const tree_node *)nullptr, e) && e.empty(),
			"codec: v1 null root encode fails");
		check(!Ctree_codec::encode_v2((const tree_node *)nullptr, e) && e.empty(),
			"codec: v2 null root encode fails");
		a.value = 1;
		b.value = 2;
		a.sub_node.push_back((void *)&b);
		b.sub_node.push_back((void *)&a);
		check(!Ctree_codec::encode(&a, e) && e.empty() &&
			!Ctree_codec::encode_v2(&a, e) && e.empty(), "codec: cycle encode fails");
		a.sub_node.clear();
		b.sub_node.clear();
		a.sub_node.push_back((void *)nullptr);
		check(!Ctree_codec::encode(&a, e) && e.empty() &&
			!Ctree_codec::encode_v2(&a, e) && e.empty(), "codec: null child encode fails");
		a.sub_node.clear();
		a.sub_node.push_back((void *)&b);
		a.sub_node.push_back((void *)&b);
		check(!Ctree_codec::encode(&a, e) && e.empty() &&
			!Ctree_codec::encode_v2(&a, e) && e.empty(), "codec: shared child encode fails");
		(void)cyc;
		{
			Ctree big;
			tree_node *r = big.new_root(1, std::string(1048577, 'x'));

			(void)r;
			check(!Ctree_codec::encode(big, e) && e.empty() &&
				!Ctree_codec::encode_v2(big, e) && e.empty(),
				"codec: oversized label encode fails atomically");
		}
		{
			Ctree empty;

			check(Ctree_codec::encode(empty, e) && e == "tree-codec/1\nroots 0\n" &&
				Ctree_codec::encode_v2(empty, e) && e == "tree-codec/2\nroots 0\n",
				"codec: empty forest canonical output");
		}
	}
	// ---- v2 payload boundaries + canonical roundtrip ----
	{
		Ctree t;
		tree_node *r = t.new_root(tree_payload::make_none(), "n");
		Udata u;
		std::string s("a\0b\xff", 4);

		r->value = LLONG_MIN;
		r->type = INT_MIN;
		r->property = INT_MAX;
		t.new_child(r, tree_payload::make_int(LLONG_MIN), "i64min");
		t.new_child(r, tree_payload::make_int(LLONG_MAX), "i64max");
		t.new_child(r, tree_payload::make_uint(ULLONG_MAX), "u64max");
		t.new_child(r, tree_payload::make_real(-0.0), "negzero");
		t.new_child(r, tree_payload::make_real(std::numeric_limits<double>::infinity()), "inf");
		t.new_child(r, tree_payload::make_real(std::numeric_limits<double>::quiet_NaN()), "nan");
		t.new_child(r, tree_payload::make_string(s), "binstr");
		t.new_child(r, tree_payload::make_bytes(""), "emptybytes");
		u = Udata();
		u.type = UdataType::unsigned_long_long_ull;
		u.data.ull = ULLONG_MAX;
		u.len = 3;
		t.new_child(r, tree_payload::make_udata(u), "udata");
		check(Ctree_codec::encode_v2(t, enc) && enc.find("tree-codec/2\nroots 1\n") == 0,
			"codec: v2 boundary tree encodes");
		check(Ctree_codec::decode_v2(enc, out, &err) && out.size() == 10 &&
			codec_trees_equal_all(t, out), "codec: v2 payload boundaries roundtrip");
		{
			std::string enc2;

			check(Ctree_codec::encode_v2(out, enc2) && enc2 == enc, "codec: v2 re-encode canonical");
			check(Ctree_codec::decode_auto(enc, out, &err) && out.size() == 10 &&
				codec_trees_equal_all(t, out), "codec: decode_auto v2 boundary tree");
		}
		{
			Ctree d;
			std::string crlf;

			for (size_t i = 0; i < enc.size(); ++i)
			{
				if (enc[i] == '\n') crlf += "\r\n";
				else crlf.push_back(enc[i]);
			}
			check(Ctree_codec::decode_auto("\r\n" + crlf, d, &err) &&
				codec_trees_equal_all(t, d), "codec: decode_auto v2 CRLF/blank lines");
		}
		check(!Ctree_codec::decode(enc, out, &err) && out.empty() &&
			!Ctree_codec::decode_v2("tree-codec/1\nroots 1\nnode 1 0 0 0 -\n", out, &err),
			"codec: strict v1/v2 cross-rejection");
	}
	// v2 malformed payload/line matrix.
	{
		const char *bad2[] = {
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - none\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - none - extra\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - udata.none -\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - udata.int 1:\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - udata.int 1:+1\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - f64 3ff0000000000000 extra\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - i64 9223372036854775808\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - custom.x 31\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 - none -\r\r\n",
			"tree-codec/2\nroots 1\nnode 1 0 0 0 -\tnone\t- \n"
		};
		bool ok = true;
		size_t i;

		for (i = 0; i < sizeof(bad2) / sizeof(bad2[0]); ++i)
		{
			if (Ctree_codec::decode_v2(bad2[i], out, &err) || !out.empty() ||
				err.empty() || out.root_count() != 0)
			{
				ok = false;
				check(false, "codec: v2 malformed doc accepted");
			}
		}
		check(ok, "codec: v2 malformed payload/line matrix rejected atomically");
	}
}

static std::string db_text_of(const Ctree_db &db)
{
	std::string out;

	if (db.serialize(out)) return out;
	if (db.serialize_v2(out)) return out;
	return std::string("<unserializable>");
}

static void test_db_boundaries_and_indexes()
{
	Ctree_db_node rec;
	std::string err;
	std::string out;

	// ---- deserialize limits / clamp / parent-before-child order ----
	{
		Ctree_db db;

		err = "sentinel";
		check(!db.deserialize("tree-db/1\ncount 1000001\n", &err, 2000000) &&
			err.find("bad count") != std::string::npos && db.empty(),
			"db: hard node limit clamp v1");
		err = "sentinel";
		check(!db.deserialize_v2("tree-db/2\ncount 1000001\n", &err, 2000000) &&
			err.find("bad count") != std::string::npos,
			"db: hard node limit clamp v2");
		err = "sentinel";
		check(!db.deserialize_auto("tree-db/2\ncount 1000001\n", &err, 2000000) &&
			err.find("bad count") != std::string::npos,
			"db: hard node limit clamp auto");
		check(!db.deserialize("tree-db/1\ncount 1\nnode 1 0 0 0 0 -\n", &err, 0) &&
			db.empty(), "db: max_nodes=0 rejects node");
		check(db.deserialize("tree-db/1\ncount 0\n", &err, 0) && db.empty() && err.empty(),
			"db: max_nodes=0 accepts empty");
		check(db.deserialize("tree-db/1\ncount 1\nnode 1 0 0 0 0 -\n", &err, 1) &&
			db.size() == 1 && db.next_id() == 2, "db: max_nodes exact 1");
	}
	// Decoder accepts any parent-before-child order; serialization canonicalizes preorder.
	{
		Ctree_db db;
		std::string doc = "tree-db/1\ncount 4\n"
			"node 1 0 10 0 0 -\n"
			"node 2 0 20 0 0 -\n"
			"node 3 1 30 0 0 -\n"
			"node 4 2 40 0 0 -\n";
		std::vector<long long> v;
		std::string canon;
		Ctree_db again;

		check(db.deserialize(doc, &err) && db.size() == 4 && db.validate() &&
			db.roots(v) && v == std::vector<long long>({ 1, 2 }) &&
			db.children(1, v) && v == std::vector<long long>({ 3 }) &&
			db.children(2, v) && v == std::vector<long long>({ 4 }),
			"db: non-preorder parent-before-child accepted");
		check(db.serialize(canon) && canon.find("node 1 0") != std::string::npos &&
			canon.find("node 3 1") != std::string::npos &&
			canon.find("node 3 1") < canon.find("node 2 0"),
			"db: serialization canonical preorder");
		check(again.deserialize(canon, &err) && again.validate() && again.size() == 4 &&
			again.parent_of(3) == 1 && again.parent_of(4) == 2,
			"db: canonical preorder roundtrip");
	}
	// Non-ascending ids, LLONG_MAX-1 id, next_id reconstruction/limit.
	{
		Ctree_db db;
		std::vector<long long> v;
		std::string doc = "tree-db/1\ncount 3\n"
			"node 10 0 1 0 0 -\n"
			"node 2 0 2 0 0 -\n"
			"node 5 10 3 0 0 -\n";

		check(db.deserialize(doc, &err) && db.validate() && db.root_count() == 2 &&
			db.children(10, v) && v.size() == 1 && v[0] == 5 &&
			db.next_id() == 11, "db: non-ascending ids accepted");
		v.clear();
		check(db.roots(v) && v == std::vector<long long>({ 10, 2 }),
			"db: non-ascending root order preserved");
	}
	{
		Ctree_db db;
		std::string doc = "tree-db/1\ncount 2\n"
			"node 9223372036854775806 0 1 0 0 -\n"
			"node 1 9223372036854775806 2 0 0 -\n";
		std::string canon;

		check(db.deserialize(doc, &err) && db.validate() && db.size() == 2 &&
			db.next_id() == LLONG_MAX && db.parent_of(1) == LLONG_MAX - 1,
			"db: id LLONG_MAX-1 accepted");
		check(db.add_root(3, "after-limit") == -1 && db.size() == 2 &&
			db.next_id() == LLONG_MAX, "db: add rejected when next_id at limit");
		check(db.serialize(canon) && canon.find("9223372036854775806") != std::string::npos,
			"db: max id serializes");
		{
			Ctree_db again;

			check(again.deserialize(canon, &err) && again.validate() &&
				again.next_id() == LLONG_MAX && again.parent_of(1) == LLONG_MAX - 1,
				"db: max id roundtrip");
		}
	}
	{
		Ctree_db db;

		check(!db.deserialize("tree-db/1\ncount 1\nnode 9223372036854775807 0 0 0 0 -\n",
			&err) && db.empty(), "db: id LLONG_MAX rejected");
		check(!db.deserialize("tree-db/1\ncount 1\nnode 1 9223372036854775807 0 0 0 -\n",
			&err) && db.empty(), "db: parent LLONG_MAX rejected");
		check(!db.deserialize("tree-db/1\ncount 1\nnode 1 0 9223372036854775808 0 0 -\n",
			&err) && db.empty(), "db: value overflow rejected");
		check(!db.deserialize("tree-db/1\ncount 1\nnode 1 0 0 2147483648 0 -\n",
			&err) && db.empty(), "db: type overflow rejected");
		check(!db.deserialize("tree-db/1\ncount 1\nnode 1 0 0 0 -2147483649 -\n",
			&err) && db.empty(), "db: property underflow rejected");
	}
	// next_id reconstruction after removing highest id (documented behavior).
	{
		Ctree_db db;
		Ctree_db loaded;
		std::string text;

		db.add_root(1, "a");
		db.add_root(2, "b");
		check(db.remove_node(2) && db.next_id() == 3, "db: next_id advances after remove");
		check(db.serialize(text) && loaded.deserialize(text, &err) &&
			loaded.next_id() == 2, "db: next_id reconstructed as max id + 1");
		check(loaded.add_root(3, "c") == 2 && loaded.size() == 2,
			"db: reconstructed next_id may reuse removed high id");
	}
	// ---- malformed v1 documents keep a non-empty target untouched ----
	{
		Ctree_db target;
		Ctree_db_node trec;

		target.add_root(7, "keep", 1, 2);
		target.add_child(1, 8, "keep-child");
		{
			const char *bad[] = {
				"",
				"tree-db/1\n",
				"tree-db/1\ncount\n",
				"tree-db/1\ncount -1\n",
				"tree-db/1\ncount +1\n",
				"tree-db/1\ncount 18446744073709551616\n",
				"tree-db/1\ncount 1 extra\n",
				"tree-db/1\ncount 1\n",
				"tree-db/1\ncount 0\nnode 1 0 0 0 0 -\n",
				"tree-db/1\ncount 2\nnode 1 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 -\nnode 2 0 0 0 0 -\n",
				"tree-db/1\ncount 2\nnode 1 0 0 0 0 -\nnode 1 0 0 0 0 -\n",
				"tree-db/1\ncount 2\nnode 1 2 0 0 0 -\nnode 2 0 0 0 0 -\n",
				"tree-db/1\ncount 2\nnode 1 0 0 0 0 -\nnode 2 2 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode 0 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode -1 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 - extra\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 zz\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 0\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 -\nnode 2 0 0 0 0 -\n",
				"tree-db/1\ncount 1\n node 1 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 - \n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 - \r x\n",
				"tree-db/1\ncount 1\nnode 1\0 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode +1 0 0 0 0 -\n",
				"tree-db/1\ncount 1\nnode 1 0 0 0 0 - \n",
				"tree-db/2\ncount 0\n"
			};
			bool ok = true;
			size_t i;

			for (i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
			{
				std::string doc;

				if (i == 24)
				{
					doc = std::string("tree-db/1\ncount 1\nnode 1", 24);
					doc.push_back('\0');
					doc += " 0 0 0 0 -\n";
				}
				else
				{
					doc = bad[i];
				}
				err = "sentinel";
				if (target.deserialize(doc, &err) || err.empty() || err == "sentinel" ||
					target.size() != 2 || target.next_id() != 3 ||
					!target.get_node(1, trec) || trec.label != "keep" ||
					target.parent_of(2) != 1 || !target.validate())
				{
					ok = false;
					check(false, "db: malformed v1 atomicity");
				}
			}
			check(ok, "db: malformed v1 matrix atomic");
		}
	}
	// ---- v1/v2 CRLF/blank/tabs, v2 payload boundary roundtrip ----
	{
		Ctree_db db;
		std::string doc = "\r\ntree-db/1\r\n\r\ncount 2\r\n"
			"node 5 0 -9223372036854775808 -2147483648 2147483647 00ff\r\n"
			"node 6 5 9223372036854775807 2147483647 -2147483648 -\r\n\r\n";

		check(db.deserialize(doc, &err) && db.size() == 2 && db.validate() &&
			db.get_node(5, rec) && rec.label == std::string("\0\xff", 2) &&
			rec.value == LLONG_MIN && rec.type == INT_MIN && rec.property == INT_MAX &&
			db.get_node(6, rec) && rec.parent == 5 && rec.value == LLONG_MAX,
			"db: CRLF/blank/binary label/extremes");
		check(db.deserialize("tree-db/1\ncount 1\nnode\t1\t0\t0\t0\t0\t-\n", &err) &&
			db.size() == 1, "db: tab-separated fields accepted");
	}
	{
		Ctree_db db;
		Ctree_db loaded;
		std::string v2;
		std::string v2b;
		Udata u;

		db.add_root(LLONG_MIN, std::string("\0r", 2), INT_MIN, INT_MAX);
		db.add_child(1, tree_payload::make_int(LLONG_MIN), "i64min");
		db.add_child(1, tree_payload::make_int(LLONG_MAX), "i64max");
		db.add_child(1, tree_payload::make_uint(ULLONG_MAX), "u64max");
		db.add_child(1, tree_payload::make_real(-0.0), "negzero");
		db.add_child(1, tree_payload::make_real(std::numeric_limits<double>::infinity()), "inf");
		db.add_child(1, tree_payload::make_real(std::numeric_limits<double>::quiet_NaN()), "nan");
		db.add_child(1, tree_payload::make_string(std::string("a\0b\xff", 4)), "binstr");
		db.add_child(1, tree_payload::make_bytes(""), "emptybytes");
		u = Udata();
		u.type = UdataType::unsigned_long_long_ull;
		u.data.ull = ULLONG_MAX;
		u.len = 3;
		db.add_child(1, tree_payload::make_udata(u), "udata");
		check(db.size() == 10 && db.validate() && !db.serialize(out) && out.empty(),
			"db: payload store refuses v1 serialize");
		check(db.serialize_v2(v2) && v2.find("tree-db/2\ncount 10\n") == 0,
			"db: v2 payload boundary serialize");
		check(loaded.deserialize_v2(v2, &err) && loaded.size() == 10 && loaded.validate() &&
			loaded.serialize_v2(v2b) && v2b == v2, "db: v2 payload boundary roundtrip/reencode");
		check(loaded.get_node(1, rec) && rec.value == LLONG_MIN &&
			rec.label == std::string("\0r", 2) && rec.type == INT_MIN &&
			rec.property == INT_MAX && rec.payload.is_none(), "db: v2 legacy fields");
		{
			Ctree_db auto_loaded;

			check(auto_loaded.deserialize_auto(v2, &err) && auto_loaded.size() == 10 &&
				auto_loaded.serialize_v2(v2b) && v2b == v2, "db: v2 auto boundary");
		}
		{
			Ctree_db target;
			std::string before;
			std::string bad = "tree-db/2\ncount 1\nnode 1 0 0 0 0 - custom.nope 31\n";

			target.add_root(1, "keep");
			before = db_text_of(target);
			err = "sentinel";
			check(!target.deserialize_v2(bad, &err) &&
				err.find("registry") != std::string::npos &&
				db_text_of(target) == before, "db: v2 custom missing registry atomic");
			err = "sentinel";
			check(!target.deserialize_auto(bad, &err) &&
				err.find("registry") != std::string::npos &&
				db_text_of(target) == before, "db: auto v2 custom missing registry atomic");
		}
	}
	// v2 malformed payload/columns matrix.
	{
		Ctree_db target;
		std::string before;

		target.add_root(1, "keep");
		before = db_text_of(target);
		{
			const char *bad2[] = {
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 -\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - none\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - none - extra\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - bogus -\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - i64 x\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - i64 9223372036854775808\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - udata.int 1:+1\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - none -\r\r\n",
				"tree-db/2\ncount 2\nnode 1 0 0 0 0 - none -\n",
				"tree-db/2\ncount 1\nnode 1 0 0 0 0 - none -\nnode 2 0 0 0 0 - none -\n"
			};
			bool ok = true;
			size_t i;

			for (i = 0; i < sizeof(bad2) / sizeof(bad2[0]); ++i)
			{
				err = "sentinel";
				if (target.deserialize_v2(bad2[i], &err) || err.empty() ||
					err == "sentinel" || db_text_of(target) != before)
				{
					ok = false;
					check(false, "db: malformed v2 atomicity");
				}
			}
			check(ok, "db: malformed v2 matrix atomic");
		}
	}
	// ---- mutation/index rebuild, payload preservation, limits ----
	{
		Ctree_db db;
		std::vector<long long> v;
		long long r1 = db.add_root(1, "root", 1, 2);
		long long big = db.add_child(r1, tree_payload::make_int(42), "sub", 3, 4);
		long long root2;
		int i;

		for (i = 0; i < 90; ++i)
		{
			long long id = db.add_child(i == 0 ? big : (long long)(big + i),
				tree_payload::make_int(i % 5), (i % 2) ? "dup" : "leaf", i, -i);

			(void)id;
		}
		root2 = db.add_root(2, "root2");
		db.add_child(root2, tree_payload::make_int(77), "dup");
		check(db.validate() && db.size() == 94, "db: large tree built");
		check(db.find_label("dup", v) >= 2 && std::is_sorted(v.begin(), v.end()),
			"db: duplicate label index sorted");
		check(db.remove_node(big, true) && db.validate() && db.size() == 3 &&
			db.root_count() == 2 && db.find_label("dup", v) == 1 &&
			db.find_value(42, v) == 0 && db.find_value(2, v) == 1,
			"db: large subtree removal rebuilds indexes");
		{
			Ctree_db copy(db);
			Ctree_db assigned;

			assigned = db;
			assigned = assigned;
			check(copy.validate() && assigned.validate() &&
				db_text_of(copy) == db_text_of(db) &&
				db_text_of(assigned) == db_text_of(db), "db: copy/self-assignment");
			check(copy.add_child(1, tree_payload::make_int(9), "copy") > 0 &&
				db.size() == 3 && copy.size() == 4, "db: copy independent");
		}
		// non-rebuild small removal (nodes >4, remove one leaf), move, updates
		{
			Ctree_db small;
			long long r = small.add_root(1, "r");
			long long a = small.add_child(r, 2, "a");
			long long b = small.add_child(r, 3, "b");

			small.add_child(a, 4, "dup");
			small.add_child(a, 4, "dup");
			small.add_child(b, 5, "keep");
			check(small.remove_node(b, true) && small.validate() && small.size() == 4 &&
				small.find_label("keep", v) == 0 && small.find_label("dup", v) == 2,
				"db: small subtree removal cleans duplicate indexes");
			check(small.move_node(a, r) && small.children(r, v) &&
				v.size() == 1 && v[0] == a, "db: move same parent no-op preserves order");
			check(small.remove_node(a, true) && small.validate() && small.size() == 1 &&
				small.find_value(4, v) == 0 && small.get_node(r, rec) &&
				rec.value == 1, "db: recursive removal keeps parent/indexes");
		}
		// add/update limit failures leave next_id and store untouched
		{
			Ctree_db lim;
			long long r = lim.add_root(1, "r");
			std::string before = db_text_of(lim);
			long long nid = lim.next_id();

			check(lim.add_child(999, 1, "x") == -1 && lim.add_root(1, std::string(1048577, 'x')) == -1 &&
				lim.add_node(0, tree_payload::make_int(1), std::string(1048577, 'x')) == -1 &&
				lim.next_id() == nid && db_text_of(lim) == before,
				"db: failed adds keep next_id/store");
			check(!lim.update_node(r, 2, std::string(1048577, 'x'), 0, 0) &&
				!lim.set_label(r, std::string(1048577, 'x')) &&
				lim.get_node(r, rec) && rec.value == 1 && rec.label == "r",
				"db: oversized label updates rejected atomically");
		}
	}
	// ---- payload mutation preservation, move/remove/update/copy ----
	{
		Ctree_db db;
		Ctree_db copy;
		Ctree_db assigned;
		std::vector<long long> v;
		tree_payload got;
		long long r = db.add_root(0, "root");
		long long p = db.add_child(r, tree_payload::make_string("payload"), "p");
		long long q = db.add_child(r, tree_payload::make_string("q"), "q");

		(void)q;
		db.set_payload(p, tree_payload::make_int(123));
		copy = db;
		assigned = db;
		assigned = assigned;
		check(copy.validate() && assigned.validate() &&
			copy.get_payload(p, got) && got == tree_payload::make_int(123) &&
			assigned.get_payload(p, got) && got == tree_payload::make_int(123),
			"db: payload copy/assign/self-assign");
		copy.set_payload(p, tree_payload::make_int(9));
		check(db.get_payload(p, got) && got == tree_payload::make_int(123),
			"db: payload copies independent");
		check(db.move_node(p, 0) && db.validate() && db.parent_of(p) == 0 &&
			db.roots(v) && v.size() == 2 && v[0] == r && v[1] == p &&
			db.get_payload(p, got) && got == tree_payload::make_int(123),
			"db: move preserves payload and appends root");
		check(db.update_node(p, 7, "p2", 8, 9) && db.set_value(p, 8) &&
			db.set_label(p, "p3") && db.get_node(p, rec) && rec.value == 8 &&
			rec.label == "p3" && rec.type == 8 && rec.property == 9 &&
			db.get_payload(p, got) && got == tree_payload::make_int(123),
			"db: legacy updates preserve payload");
		check(db.remove_node(r, true) && db.validate() && db.size() == 1 &&
			db.contains(p) && db.get_payload(p, got) && got == tree_payload::make_int(123),
			"db: subtree removal keeps other root payload");
		check(db.remove_node(p) && db.empty() && db.validate(),
			"db: payload root removal");
	}
	// ---- file persistence boundary/atomicity ----
	{
		const char *path = "/tmp/iwant_tree_robust_db8.dat";
		Ctree_db db;
		Ctree_db loaded;
		Ctree_db_node lrec;

		std::remove(path);
		db.add_root(1, "root", 1, 2);
		db.add_child(1, 2, "child");
		check(db.save_file(path, &err) && err.empty() && loaded.load_file(path, &err) &&
			err.empty() && db_text_of(loaded) == db_text_of(db), "db: save/load v1 roundtrip");
		// overwrite with payload store (v2), then load
		db.set_payload(2, tree_payload::make_string("say"));
		check(db.save_file(path, &err) && err.empty() && loaded.load_file(path, &err) &&
			err.empty() && loaded.get_node(2, lrec) &&
			lrec.payload == tree_payload::make_string("say"), "db: save/load v2 payload");
		// CRLF/blank-line file loads via auto
		{
			std::FILE *fp = std::fopen(path, "wb");
			const char *crlf = "\r\ntree-db/1\r\n\r\ncount 1\r\nnode 1 0 9 0 0 -\r\n\r\n";

			check(fp != nullptr && std::fwrite(crlf, 1, std::strlen(crlf), fp) == std::strlen(crlf),
				"db: write CRLF file");
			if (fp != nullptr) std::fclose(fp);
			check(loaded.load_file(path, &err) && loaded.size() == 1 && loaded.get_node(1, lrec) &&
				lrec.value == 9, "db: load CRLF/blank-line file");
		}
		// corrupt/empty file keeps old store
		{
			std::string before = db_text_of(loaded);
			std::FILE *fp = std::fopen(path, "wb");
			const char *garbage = "not-a-db\n";

			check(fp != nullptr && std::fwrite(garbage, 1, std::strlen(garbage), fp) ==
				std::strlen(garbage), "db: write corrupt file");
			if (fp != nullptr) std::fclose(fp);
			err = "sentinel";
			check(!loaded.load_file(path, &err) && !err.empty() && err != "sentinel" &&
				db_text_of(loaded) == before, "db: corrupt load keeps old store");
			fp = std::fopen(path, "wb");
			if (fp != nullptr) std::fclose(fp);
			err = "sentinel";
			check(!loaded.load_file(path, &err) && !err.empty() && err != "sentinel" &&
				db_text_of(loaded) == before, "db: empty file load keeps old store");
		}
		check(!loaded.load_file("/tmp/iwant_tree_robust_db8_missing.dat", &err) && !err.empty() &&
			!loaded.save_file("", &err) && !err.empty() &&
			!loaded.load_file("", &err) && !err.empty(), "db: file path errors");
		std::remove(path);
	}
}

static void test_ctree_ownership_and_copy_audit()
{
	// ---- normal deep copy/assignment: payloads, data, metadata, forest ----
	{
		Ctree src;
		tree_node *r1 = src.new_root(7, "r1");
		tree_node *c = src.new_child(r1, tree_payload::make_string("hello"), "c");
		tree_node *r2 = src.new_root(11, "r2");

		r1->type = 3;
		r1->property = -4;
		r1->data.type = UdataType::int_i;
		r1->data.data.i = 55;
		r1->data.len = 1;
		c->value = 9;
		c->type = 5;
		c->property = 6;
		(void)r2;
		check(src.size() == 3 && src.root_count() == 2 && src.owned_nodes.size() == 3,
			"own: source built");
		{
			Ctree copy(src);
			Ctree assigned;

			assigned = src;
			assigned = assigned;
			check(copy.root_count() == 2 && copy.size() == 3 &&
				copy.owned_nodes.size() == 3 && copy.root(0) != r1 &&
				copy.root(0)->value == 7 && copy.root(0)->label == "r1" &&
				copy.root(0)->type == 3 && copy.root(0)->property == -4 &&
				copy.root(0)->data.type == UdataType::int_i &&
				copy.root(0)->data.data.i == 55, "own: copy root fields/data");
			check(copy.root(0)->child(0) != nullptr &&
				copy.root(0)->child(0)->parent == copy.root(0) &&
				copy.root(0)->child(0)->payload == tree_payload::make_string("hello") &&
				copy.root(0)->child(0)->value == 9 &&
				copy.root(0)->child(0)->type == 5 &&
				copy.root(0)->child(0)->property == 6, "own: copy child payload/fields/parent");
			check(assigned.size() == 3 && assigned.owned_nodes.size() == 3 &&
				assigned.root(1) != nullptr && assigned.root(1)->value == 11,
				"own: assignment/self-assignment");
			copy.root(0)->value = 99;
			assigned.root(0)->label = "changed";
			check(src.root(0)->value == 7 && src.root(0)->label == "r1",
				"own: copy independent of source");
			copy.clear();
			check(copy.empty() && copy.owned_nodes.empty() &&
				src.size() == 3 && src.root(0)->value == 7,
				"own: copied clear leaves source intact");
		}
		{
			Ctree empty;
			Ctree target;

			target.new_root(1, "old");
			target = empty;
			check(target.empty() && target.owned_nodes.empty(), "own: assignment from empty clears");
			Ctree again(empty);

			check(again.empty() && again.owned_nodes.empty(), "own: copy of empty");
		}
	}
	// ---- copy/assignment of cyclic and shared/DAG external graphs ----
	{
		tree_node a;
		tree_node b;
		Ctree src;

		a.value = 1;
		b.value = 2;
		src += &a;
		//Make a 2-cycle a <-> b while a remains the list root.
		a.sub_node.push_back((void *)&b);
		b.parent = &a;
		b.sub_node.push_back((void *)&a);
		a.parent = &b;
		{
			Ctree copy(src);
			Ctree target;

			target.new_root(100, "old");
			target = src;
			check(copy.root_count() == 1 && copy.size() == 2 && copy.height() == 2 &&
				copy.owned_nodes.size() == 2 && copy.root(0) != &a &&
				copy.root(0)->value == 1 && copy.root(0)->child(0) != nullptr &&
				copy.root(0)->child(0)->value == 2 &&
				copy.root(0)->child(0)->sub_node_count() == 0,
				"own: cyclic graph copy terminates and clones each node once");
			check(target.size() == 2 && target.owned_nodes.size() == 2 &&
				target.root(0)->value == 1, "own: cyclic assignment safe");
			check(a.parent == &b && b.parent == &a &&
				a.sub_node_count() == 1 && b.sub_node_count() == 1,
				"own: source cycle untouched by copy");
		}
		a.sub_node.clear();
		b.sub_node.clear();
		a.parent = nullptr;
		b.parent = nullptr;
	}
	{
		tree_node a;
		tree_node b;
		tree_node c;
		tree_node d;
		Ctree src;

		a.value = 1;
		b.value = 2;
		c.value = 3;
		d.value = 4;
		src += &a;
		a.add_sub_node(&b);
		a.add_sub_node(&c);
		b.add_sub_node(&d);
		//Shared DAG edge c -> d (single parent pointer stays with b; sub_node is shared).
		c.sub_node.push_back((void *)&d);
		{
			Ctree copy(src);

			check(copy.size() == 4 && copy.owned_nodes.size() == 4 &&
				copy.root(0)->sub_node_count() == 2 &&
				copy.root(0)->child(0)->sub_node_count() == 1 &&
				copy.root(0)->child(0)->child(0)->value == 4 &&
				copy.root(0)->child(1)->sub_node_count() == 0,
				"own: shared DAG copy clones first occurrence only");
			check(src.size() == 4 && c.sub_node_count() == 1 && d.parent == &b,
				"own: source DAG untouched");
		}
		c.sub_node.clear();
		b.sub_node.clear();
		a.sub_node.clear();
		d.parent = nullptr;
	}
	{
		tree_node a;
		tree_node b;
		Ctree src;

		a.value = 1;
		b.value = 2;
		a.add_sub_node(&b);
		src += &a;
		src.list.push_back(&a);//duplicate list root
		{
			std::vector<tree_node *> lo = src.level_order();
			Ctree copy(src);

			check(lo.size() == 2 && lo[0] == &a && lo[1] == &b,
				"own: level_order deduplicates duplicate list roots");
			check(copy.root_count() == 1 && copy.size() == 2 &&
				copy.owned_nodes.size() == 2, "own: copy deduplicates duplicate roots");
		}
	}
	// ---- remove_node must not mutate another Ctree's nodes ----
	{
		Ctree a;
		Ctree b;
		tree_node *ar = a.new_root(1, "a");
		tree_node *br = b.new_root(2, "b");
		tree_node *bc = b.new_child(br, 3, "c");

		check(!a.remove_node(bc, true) && !a.remove_node(bc, false) &&
			a.size() == 1 && b.size() == 2 && b.owned_nodes.size() == 2 &&
			bc->parent == br && br->sub_node_count() == 1 && a.owned_nodes.size() == 1,
			"own: foreign remove_node rejected and other tree intact");
		check(b.remove_node(bc, true) && b.size() == 1 && !b.contains(bc) &&
			br->sub_node_count() == 0, "own: owner remove_node still works");
		(void)ar;
	}
	// ---- external/owned/mixed removal rules ----
	{
		tree_node er;
		tree_node ec;
		Ctree e;

		er.value = 1;
		ec.value = 2;
		er += &ec;
		e += &er;
		check(e.remove_node(&ec, true) && er.sub_node_count() == 0 &&
			ec.parent == nullptr && ec.value == 2 && e.size() == 1 &&
			e.owned_nodes.empty(), "own: external child removable, not deleted");
		check(e.remove_node(&er, true) && e.empty() && er.parent == nullptr &&
			e.owned_nodes.empty(), "own: external root removable, not deleted");
	}
	{
		tree_node ext;
		Ctree m;
		tree_node *oc = m.new_child(&ext, 7, "owned");

		check(oc != nullptr && ext.sub_node_count() == 1 && m.owned_nodes.size() == 1 &&
			m.size() == 0, "own: owned child under external parent");
		check(m.remove_node(oc, true) && ext.sub_node_count() == 0 &&
			m.owned_nodes.empty() && m.empty(), "own: owned node removable from external parent");
	}
	{
		tree_node extc;
		Ctree o;
		tree_node *op = o.new_root(1, "p");

		extc.value = 9;
		op->add_sub_node(&extc);
		check(o.remove_node(&extc, true) && op->sub_node_count() == 0 &&
			extc.parent == nullptr && extc.value == 9 && o.size() == 1,
			"own: external child under owned parent detached, not deleted");
	}
	{
		Ctree q;
		tree_node *orph = q.new_node(9, "orphan");

		check(q.size() == 0 && q.owned_nodes.size() == 1 && orph != nullptr,
			"own: new_node orphan tracked");
		check(!q.remove_node(orph, true) && q.owned_nodes.size() == 1,
			"own: orphan remove_node returns false");
		q.clear();
		check(q.owned_nodes.empty(), "own: clear deletes orphan");
	}
	{
		tree_node ec;
		Ctree r;
		tree_node *rr = r.new_root(1, "r");

		ec.value = 5;
		rr->add_sub_node(&ec);
		check(r.remove_root(rr, true) && r.empty() && r.owned_nodes.empty() &&
			ec.parent == nullptr && ec.value == 5,
			"own: remove owned root detaches external child");
	}
	// ---- cross-Ctree mixed ownership clear in both orders ----
	{
		Ctree a;
		Ctree b;
		tree_node *p = a.new_root(1, "p");
		tree_node *c = b.new_child(p, 2, "c");

		(void)c;
		check(p->sub_node_count() == 1 && b.owned_nodes.size() == 1,
			"own: cross-Ctree mixed ownership setup");
		a.clear();
		check(b.owned_nodes.size() == 1 && b.size() == 0,
			"own: clearing parent owner leaves child owner intact");
		b.clear();
		check(b.owned_nodes.empty(), "own: child owner clears after parent owner");
	}
	{
		Ctree a;
		Ctree b;
		tree_node *p = a.new_root(1, "p");
		tree_node *c = b.new_child(p, 2, "c");

		(void)c;
		b.clear();
		check(a.size() == 1 && a.root(0) == p && p->sub_node_count() == 0,
			"own: clearing child owner detaches from parent owner");
		a.clear();
		check(a.empty() && a.owned_nodes.empty(), "own: parent owner clears cleanly");
	}
	// ---- add_root dedupe/reparent, add_sub_node cycle/duplicate guards ----
	{
		Ctree t;
		tree_node *r = t.new_root(1, "r");
		tree_node *c = t.new_child(r, 2, "c");

		t.add_root(c);
		check(c->parent == nullptr && r->sub_node_count() == 0 &&
			t.root_count() == 2 && t.root(0) == r && t.root(1) == c,
			"own: add_root detaches owned child and appends");
		t.add_root(c);
		check(t.root_count() == 2 && t.root(1) == c, "own: add_root duplicate ignored");
		t.add_root(nullptr);
		check(t.root_count() == 2, "own: add_root null ignored");
	}
	{
		tree_node a;
		tree_node b;
		tree_node c;
		tree_node x;

		a.value = 1;
		b.value = 2;
		c.value = 3;
		x.value = 4;
		check(a.add_sub_node(&b) && b.add_sub_node(&c), "own: chain built");
		check(!c.add_sub_node(&a) && c.sub_node_count() == 0 && a.parent == nullptr &&
			b.parent == &a && c.parent == &b, "own: add_sub_node rejects ancestor cycle");
		check(!a.add_sub_node(&b) && a.sub_node_count() == 1, "own: duplicate child rejected");
		check(!a.add_sub_node(&a) && a.sub_node_count() == 1, "own: self child rejected");
		check(!a.add_sub_node((tree_node *)nullptr) && a.sub_node_count() == 1,
			"own: null child rejected");
		check(b.add_sub_node(&x) && x.parent == &b, "own: leaf attached");
		check(a.add_sub_node(&x) && x.parent == &a && b.sub_node_count() == 1 &&
			a.sub_node_count() == 2, "own: reparent detaches from old parent");
	}
	{
		tree_node p;
		tree_node q;
		Ctree dummy;

		p.parent = &q;
		q.parent = &p;
		check(p.root() == &p && p.depth() >= 1 && q.root() == &q,
			"own: root/depth terminate on parent cycle");
		check(p.is_ancestor_of(&q) && q.is_ancestor_of(&p),
			"own: is_ancestor_of cycle-safe");
		p.parent = nullptr;
		q.parent = nullptr;
		(void)dummy;
	}
}

// ---- O12 ordered-tree differential helpers --------------------------------
template <typename Tree>
static bool ordered_tree_model_stress(Tree &tr)
{
	std::set<long long> model;
	unsigned int seed = 0x0dd5eedU;
	long long out = 777;
	size_t n;
	int step;
	int i;

	// Empty tree: every query fails without writing out, validate/height/size agree.
	if (!tr.validate() || !tr.empty() || tr.size() != 0 || tr.height() != 0 ||
		tr.kth(0, out) || out != 777 || tr.min(out) || out != 777 ||
		tr.max(out) || out != 777 || tr.floor(0, out) || out != 777 ||
		tr.ceil(0, out) || out != 777 || tr.predecessor(0, out) || out != 777 ||
		tr.successor(0, out) || out != 777 || tr.rank(0) != 0)
	{
		return false;
	}
	for (step = 0; step < 2600; ++step)
	{
		long long key;

		seed = seed * 1103515245u + 12345u;
		key = (long long)((seed >> 8) % 61) - 30;
		if ((seed >> 16) % 100 < 53)
		{
			if (tr.insert(key) != model.insert(key).second) return false;
		}
		else if (tr.erase(key) != (model.erase(key) != 0)) return false;

		if (step % 13 == 0 || step == 2599)
		{
			std::vector<long long> in;
			std::vector<long long> expected(model.begin(), model.end());

			if (!tr.validate() || tr.size() != model.size()) return false;
			tr.inorder(in);
			if (in != expected) return false;
			if (model.empty())
			{
				if (tr.height() != 0 || tr.min(out) || tr.max(out)) return false;
			}
			else
			{
				if (tr.height() <= 0 || !tr.min(out) || out != *model.begin() ||
					!tr.max(out) || out != *model.rbegin()) return false;
			}
			n = model.size();
			if (!model.empty())
			{
				for (i = 0; i < 3; ++i)
				{
					size_t idx;
					std::set<long long>::const_iterator it;

					seed = seed * 1103515245u + 12345u;
					idx = (size_t)((seed >> 8) % n);
					it = model.begin();
					for (size_t k = 0; k < idx; ++k) ++it;
					if (!tr.kth(idx, out) || out != *it) return false;
				}
				out = 777;
				if (tr.kth(n, out) || out != 777) return false;
			}
		}
		for (i = 0; i < 4; ++i)
		{
			long long k;
			std::set<long long>::const_iterator it;
			std::set<long long>::const_iterator itc;
			bool has_floor = false;
			bool has_ceil = false;
			bool has_pred = false;
			bool has_succ = false;
			long long ef = 0;
			long long ec = 0;
			long long ep = 0;
			long long es = 0;
			size_t less = 0;

			seed = seed * 1103515245u + 12345u;
			k = (long long)((seed >> 8) % 73) - 36;
			for (it = model.begin(); it != model.end() && *it < k; ++it) ++less;
			it = model.lower_bound(k);
			itc = model.upper_bound(k);
			if (it != model.end() && *it == k) { has_floor = true; ef = k; }
			else if (it != model.begin()) { has_floor = true; ef = *std::prev(it); }
			if (it != model.end()) { has_ceil = true; ec = *it; }
			if (it != model.begin()) { has_pred = true; ep = *std::prev(it); }
			if (itc != model.end()) { has_succ = true; es = *itc; }
			if (tr.contains(k) != (model.find(k) != model.end())) return false;
			if (tr.rank(k) != less) return false;
			if (tr.floor(k, out) != has_floor || (has_floor && out != ef)) return false;
			if (tr.ceil(k, out) != has_ceil || (has_ceil && out != ec)) return false;
			if (tr.predecessor(k, out) != has_pred || (has_pred && out != ep)) return false;
			if (tr.successor(k, out) != has_succ || (has_succ && out != es)) return false;
		}
	}
	return true;
}

template <typename Tree>
static bool ordered_tree_copy_check(Tree &src, long long extra_key)
{
	Tree copy(src);
	Tree assigned;
	std::vector<long long> a;
	std::vector<long long> b;
	std::vector<long long> c;
	size_t before;

	if (!src.validate() || !copy.validate() || copy.size() != src.size()) return false;
	if (copy.root == src.root) return false;
	src.inorder(a);
	copy.inorder(b);
	if (a != b) return false;
	assigned = copy;
	if (!assigned.validate() || assigned.root == copy.root) return false;
	assigned.inorder(c);
	if (c != a) return false;
	before = src.size();
	if (!copy.insert(extra_key)) return false;
	(void)before;
	if (src.size() != a.size()) return false;//mutating the copy must not touch src
	copy = copy;//self-assignment
	if (!copy.validate() || copy.size() != a.size() + 1) return false;
	assigned = assigned;
	if (!assigned.validate() || assigned.size() != a.size()) return false;
	return true;
}

template <typename Tree>
static bool ordered_tree_extreme_check(Tree &tr)
{
	long long keys[] = { LLONG_MIN, LLONG_MAX, LLONG_MIN + 1, LLONG_MAX - 1, -1, 0, 1 };
	long long out = 0;
	std::vector<long long> in;
	std::vector<long long> expected;

	for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
	{
		if (!tr.insert(keys[i])) return false;
	}
	expected.push_back(LLONG_MIN);
	expected.push_back(LLONG_MIN + 1);
	expected.push_back(-1);
	expected.push_back(0);
	expected.push_back(1);
	expected.push_back(LLONG_MAX - 1);
	expected.push_back(LLONG_MAX);
	if (!tr.validate() || tr.size() != expected.size()) return false;
	tr.inorder(in);
	if (in != expected) return false;
	if (!tr.min(out) || out != LLONG_MIN || !tr.max(out) || out != LLONG_MAX) return false;
	if (!tr.kth(0, out) || out != LLONG_MIN || !tr.kth(6, out) || out != LLONG_MAX) return false;
	if (tr.rank(LLONG_MIN) != 0 || tr.rank(LLONG_MAX) != 6) return false;
	if (!tr.floor(LLONG_MAX, out) || out != LLONG_MAX || !tr.ceil(LLONG_MIN, out) || out != LLONG_MIN) return false;
	if (!tr.floor(LLONG_MIN, out) || out != LLONG_MIN) return false;
	if (!tr.floor(LLONG_MIN + 1, out) || out != LLONG_MIN + 1) return false;
	out = 777;
	if (tr.predecessor(LLONG_MIN, out) || out != 777) return false;
	out = 777;
	if (tr.successor(LLONG_MAX, out) || out != 777) return false;
	if (!tr.predecessor(LLONG_MAX, out) || out != LLONG_MAX - 1) return false;
	if (!tr.successor(LLONG_MIN, out) || out != LLONG_MIN + 1) return false;
	if (!tr.erase(LLONG_MIN) || !tr.erase(LLONG_MAX) || !tr.validate()) return false;
	if (!tr.erase(LLONG_MIN + 1) || tr.size() != 4 || !tr.validate()) return false;
	if (tr.contains(LLONG_MIN) || tr.contains(LLONG_MAX)) return false;
	return true;
}

static void test_ordered_trees_audit()
{
	long long out = 0;

	// ---- huge min_degree must not overflow 2*degree-1 / 2*degree ----
	{
		Ctree_btree bt(INT_MAX);
		Ctree_btree bt_min(INT_MIN);
		Ctree_bplus bp(INT_MAX);
		Ctree_bplus bp_min(INT_MIN);

		check(bt.min_degree() == INT_MAX / 2 && bt.max_keys() > 0 && bt.max_children() > 0,
			"ordered: btree INT_MAX degree clamp");
		check(bp.min_degree() == INT_MAX / 2 && bp.max_keys() > 0 && bp.max_children() > 0,
			"ordered: bplus INT_MAX degree clamp");
		check(bt_min.min_degree() == 2 && bp_min.min_degree() == 2 && bt_min.max_keys() == 3,
			"ordered: INT_MIN degree clamps to 2");
		check(bt.insert(5) && bt.insert(1) && bt.insert(9) && bt.validate() &&
			bt.size() == 3 && bt.kth(1, out) && out == 5 && bt.rank(9) == 2 &&
			bt.erase(5) && bt.validate() && bt.size() == 2 && !bt.contains(5),
			"ordered: huge-degree btree insert/kth/erase");
		check(bp.insert(5) && bp.insert(1) && bp.insert(9) && bp.validate() &&
			bp.size() == 3 && bp.kth(1, out) && out == 5 && bp.rank(9) == 2 &&
			bp.erase(5) && bp.validate() && bp.size() == 2 && !bp.contains(5),
			"ordered: huge-degree bplus insert/kth/erase");
	}
	// ---- order-stat / query model differential on all seven containers ----
	{
		Ctree_bst bst;
		Ctree_avl avl;
		Ctree_rb rb;
		Ctree_treap treap;
		Ctree_splay splay;
		Ctree_btree bt2(2);
		Ctree_btree bt3(3);
		Ctree_bplus bp2(2);
		Ctree_bplus bp3(3);

		check(ordered_tree_model_stress(bst), "ordered: bst model differential");
		check(ordered_tree_model_stress(avl), "ordered: avl model differential");
		check(ordered_tree_model_stress(rb), "ordered: rb model differential");
		check(ordered_tree_model_stress(treap), "ordered: treap model differential");
		check(ordered_tree_model_stress(splay), "ordered: splay model differential");
		check(ordered_tree_model_stress(bt2), "ordered: btree(2) model differential");
		check(ordered_tree_model_stress(bt3), "ordered: btree(3) model differential");
		check(ordered_tree_model_stress(bp2), "ordered: bplus(2) model differential");
		check(ordered_tree_model_stress(bp3), "ordered: bplus(3) model differential");
		bst.clear();
		avl.clear();
		rb.clear();
		treap.clear();
		splay.clear();
		bt2.clear();
		bt3.clear();
		bp2.clear();
		bp3.clear();
		check(ordered_tree_extreme_check(bst), "ordered: bst LLONG_KEY extremes");
		check(ordered_tree_extreme_check(avl), "ordered: avl LLONG_KEY extremes");
		check(ordered_tree_extreme_check(rb), "ordered: rb LLONG_KEY extremes");
		check(ordered_tree_extreme_check(treap), "ordered: treap LLONG_KEY extremes");
		check(ordered_tree_extreme_check(splay), "ordered: splay LLONG_KEY extremes");
		{
			Ctree_btree x(2);
			Ctree_btree y(3);
			Ctree_bplus z(2);
			Ctree_bplus w(3);

			check(ordered_tree_extreme_check(x), "ordered: btree(2) LLONG_KEY extremes");
			check(ordered_tree_extreme_check(y), "ordered: btree(3) LLONG_KEY extremes");
			check(ordered_tree_extreme_check(z), "ordered: bplus(2) LLONG_KEY extremes");
			check(ordered_tree_extreme_check(w), "ordered: bplus(3) LLONG_KEY extremes");
		}
	}
	// ---- valid deep copies are independent and validate ----
	{
		Ctree_bst bst;
		Ctree_avl avl;
		Ctree_rb rb;
		Ctree_treap treap;
		Ctree_splay splay;
		Ctree_btree bt(2);
		Ctree_bplus bp(2);
		int i;

		for (i = 0; i < 80; ++i)
		{
			long long k = (i * 37) % 101;

			bst.insert(k);
			avl.insert(k);
			rb.insert(k);
			treap.insert(k);
			splay.insert(k);
			bt.insert(k);
			bp.insert(k);
		}
		check(ordered_tree_copy_check(bst, -7), "ordered: bst copy/self-assign independence");
		check(ordered_tree_copy_check(avl, -7), "ordered: avl copy/self-assign independence");
		check(ordered_tree_copy_check(rb, -7), "ordered: rb copy/self-assign independence");
		check(ordered_tree_copy_check(treap, -7), "ordered: treap copy/self-assign independence");
		check(ordered_tree_copy_check(splay, -7), "ordered: splay copy/self-assign independence");
		check(ordered_tree_copy_check(bt, -7), "ordered: btree copy/self-assign independence");
		check(ordered_tree_copy_check(bp, -7), "ordered: bplus copy/self-assign independence");
	}
	// ---- corrupt cyclic/shared public trees: copy and clear terminate safely ----
	{
		Ctree_bst bst;
		Ctree_avl avl;
		Ctree_rb rb;

		bst.insert(1);
		bst.insert(2);
		bst.root->left = bst.root;
		{
			Ctree_bst copy(bst);

			check(copy.validate() && copy.size() == 2 && !bst.validate(),
				"ordered: bst corrupt copy terminates");
		}
		avl.insert(1);
		avl.insert(2);
		avl.root->left = avl.root;
		{
			Ctree_avl copy(avl);

			check(copy.validate() && copy.size() == 2 && !avl.validate(),
				"ordered: avl corrupt copy terminates");
		}
		rb.insert(1);
		rb.insert(2);
		rb.root->left = rb.root;
		{
			Ctree_rb copy(rb);

			check(copy.validate() && copy.size() == 2 && !rb.validate(),
				"ordered: rb corrupt copy terminates");
		}
		bst.clear();
		avl.clear();
		rb.clear();
		check(bst.empty() && avl.empty() && rb.empty(), "ordered: corrupt clears safe");
	}
	{
		Ctree_btree bt(2);
		Ctree_bplus bp(2);
		Ctree_bplus leaf_cycle(2);
		Ctree_treap treap;
		Ctree_splay splay;
		int i;

		for (i = 1; i <= 20; ++i) bt.insert(i);
		if (bt.root != nullptr && !bt.root->leaf && !bt.root->children.empty())
		{
			Ctree_btree::Node *child = bt.root->children[0];

			bt.root->children[0] = bt.root;
			{
				Ctree_btree copy(bt);

				check(copy.size() > 0 && copy.size() < bt.size(), "ordered: btree corrupt copy terminates");
			}
			bt.root->children[0] = child;
			check(bt.validate(), "ordered: btree restored after corrupt copy");
		}
		for (i = 1; i <= 40; ++i) bp.insert(i);
		if (bp.root != nullptr && !bp.root->leaf && !bp.root->children.empty())
		{
			Ctree_bplus::Node *child = bp.root->children[0];

			bp.root->children[0] = bp.root;
			{
				Ctree_bplus copy(bp);

				check(copy.size() > 0 && copy.size() < bp.size(), "ordered: bplus corrupt copy terminates");
			}
			bp.root->children[0] = child;
			check(bp.validate(), "ordered: bplus restored after corrupt copy");
		}
		for (i = 1; i <= 20; ++i) leaf_cycle.insert(i);
		if (leaf_cycle.first_leaf() != nullptr)
		{
			leaf_cycle.first_leaf()->next = leaf_cycle.root;
			{
				Ctree_bplus copy(leaf_cycle);

				check(copy.validate() && copy.size() == 20 && !leaf_cycle.validate(),
					"ordered: bplus leaf-link cycle copy rebuilds links");
			}
		}
		treap.insert(1);
		treap.insert(2);
		if (treap.root->left == nullptr) treap.root->left = treap.root;
		else if (treap.root->right == nullptr) treap.root->right = treap.root;
		{
			Ctree_treap copy(treap);

			check(!treap.validate() && copy.size() == 2, "ordered: treap corrupt copy terminates");
		}
		splay.insert(1);
		splay.insert(2);
		if (splay.root->left == nullptr) splay.root->left = splay.root;
		else if (splay.root->right == nullptr) splay.root->right = splay.root;
		{
			Ctree_splay copy(splay);

			check(!splay.validate() && copy.size() == 2, "ordered: splay corrupt copy terminates");
		}
		bt.clear();
		bp.clear();
		leaf_cycle.clear();
		treap.clear();
		splay.clear();
		check(bt.empty() && bp.empty() && leaf_cycle.empty() && treap.empty() && splay.empty(),
			"ordered: more corrupt clears safe");
	}
	(void)out;
}

static long long audit_wrap_add(long long a, long long b)
{
	return (long long)((unsigned long long)a + (unsigned long long)b);
}

static void test_specialized_structures_audit()
{
	long long out = 0;

	// ---- LCT arithmetic wrapping at LLONG boundaries (previously signed UB) ----
	{
		tree_node a;
		tree_node b;
		Ctree_lct lct;

		a.value = LLONG_MAX;
		b.value = 0;
		check(lct.link(&a, &b) && lct.connected(&a, &b) && lct.size() == 2,
			"spec: lct link");
		check(lct.path_sum(&a, &b, out) && out == LLONG_MAX &&
			lct.path_min(&a, &b, out) && out == 0 &&
			lct.path_max(&a, &b, out) && out == LLONG_MAX,
			"spec: lct path extremes before wrap");
		check(lct.path_add(&a, &b, 1) && lct.value_at(&a, out) && out == LLONG_MIN &&
			lct.value_at(&b, out) && out == 1,
			"spec: lct path_add wraps LLONG_MAX+1");
		check(lct.path_sum(&a, &b, out) && out == audit_wrap_add(LLONG_MIN, 1) &&
			lct.path_min(&a, &b, out) && out == LLONG_MIN &&
			lct.path_max(&a, &b, out) && out == 1,
			"spec: lct path aggregates after wrap");
		check(lct.point_add(&a, -1) && lct.value_at(&a, out) && out == LLONG_MAX &&
			lct.path_sum(&a, &b, out) && out == LLONG_MIN &&
			lct.path_min(&a, &b, out) && out == 1 &&
			lct.path_max(&a, &b, out) && out == LLONG_MAX,
			"spec: lct point_add wraps LLONG_MIN-1");
		check(lct.point_add(&b, LLONG_MAX) && lct.value_at(&b, out) && out == LLONG_MIN &&
			lct.path_sum(&a, &b, out) && out == -1,
			"spec: lct point_add wraps other endpoint");
		check(lct.path_add(&a, &b, LLONG_MIN) &&
			lct.path_sum(&a, &b, out) &&
			out == audit_wrap_add(audit_wrap_add(LLONG_MAX, LLONG_MIN),
				audit_wrap_add(LLONG_MIN, LLONG_MIN)),
			"spec: lct path_add LLONG_MIN wraps");
	}
	// ---- LCT batch wrapping adds then path min/max (stale aggregate refresh) ----
	{
		tree_node n[6];
		long long init[6] = { LLONG_MAX, LLONG_MIN, 0, LLONG_MAX, 1, LLONG_MIN };
		Ctree_lct lct;
		std::vector<long long> model;
		bool ok = true;
		int step;
		int i;
		int j;

		for (i = 0; i < 6; ++i)
		{
			n[i].value = init[i];
			model.push_back(init[i]);
		}
		for (i = 0; i + 1 < 6; ++i)
		{
			if (!lct.link(&n[i], &n[i + 1])) ok = false;
		}
		for (step = 0; step < 40 && ok; ++step)
		{
			int a = step % 6;
			int b = (step * 3 + 1) % 6;
			long long delta = (step % 2) ? LLONG_MAX : LLONG_MIN;

			if (a > b) std::swap(a, b);
			if (!lct.path_add(&n[a], &n[b], delta)) { ok = false; break; }
			for (i = a; i <= b; ++i) model[(size_t)i] = audit_wrap_add(model[(size_t)i], delta);
		}
		for (i = 0; i < 6 && ok; ++i)
		{
			long long got = 0;

			if (!lct.value_at(&n[i], got) || got != model[(size_t)i]) ok = false;
		}
		for (i = 0; i < 6 && ok; ++i)
		{
			for (j = i; j < 6 && ok; ++j)
			{
				long long s = 0;
				long long lo = LLONG_MAX;
				long long hi = LLONG_MIN;
				long long got = 0;
				int k;

				for (k = i; k <= j; ++k)
				{
					s = audit_wrap_add(s, model[(size_t)k]);
					if (model[(size_t)k] < lo) lo = model[(size_t)k];
					if (model[(size_t)k] > hi) hi = model[(size_t)k];
				}
				if (!lct.path_sum(&n[i], &n[j], got) || got != s) ok = false;
				else if (!lct.path_min(&n[i], &n[j], got) || got != lo) ok = false;
				else if (!lct.path_max(&n[i], &n[j], got) || got != hi) ok = false;
			}
		}
		check(ok, "spec: lct batch overflow path min/max refresh");
	}
	// ---- HLD/segment/Fenwick wrap consistency ----
	{
		Ctree h;
		tree_node *root = h.new_root(LLONG_MAX, "r");
		tree_node *child = h.new_child(root, 0, "c");
		Ctree_hld hld(root);

		check(hld.path_sum(root, child, out) && out == LLONG_MAX &&
			hld.path_min(root, child, out) && out == 0 &&
			hld.path_max(root, child, out) && out == LLONG_MAX,
			"spec: hld before wrap");
		check(hld.path_add(root, child, 1) &&
			hld.value_at(root, out) && out == LLONG_MIN &&
			hld.value_at(child, out) && out == 1 &&
			hld.path_sum(root, child, out) && out == audit_wrap_add(LLONG_MIN, 1) &&
			hld.path_min(root, child, out) && out == LLONG_MIN &&
			hld.path_max(root, child, out) && out == 1,
			"spec: hld path_add wraps consistently");
		check(hld.subtree_sum(root, out) && out == audit_wrap_add(LLONG_MIN, 1) &&
			hld.subtree_min(root, out) && out == LLONG_MIN &&
			hld.subtree_max(root, out) && out == 1,
			"spec: hld subtree aggregates after wrap");
	}
	{
		Ctree_segment seg;
		std::vector<long long> vals;

		vals.push_back(LLONG_MAX);
		vals.push_back(0);
		seg.build(vals);
		check(seg.size() == 2 && seg.point_set(1, LLONG_MAX) &&
			seg.range_add(0, 1, 1) &&
			seg.range_sum(0, 1, out) && out == 0 &&
			seg.range_min(0, 1, out) && out == LLONG_MIN &&
			seg.range_max(0, 1, out) && out == LLONG_MIN,
			"spec: segment wrap sum/min/max");
		check(seg.value_at(0, out) && out == LLONG_MIN &&
			seg.point_add(0, 1) && seg.value_at(0, out) && out == LLONG_MIN + 1,
			"spec: segment point_set/point_add wrap");
		{
			Ctree_segment empty;

			empty.build(std::vector<long long>());
			check(empty.empty() && empty.size() == 0 &&
				!empty.point_set(0, 1) && !empty.range_add(0, 0, 1) &&
				!empty.range_sum(0, 0, out) && !empty.value_at(0, out),
				"spec: segment empty boundaries");
		}
	}
	{
		Ctree_fenwick bit;
		std::vector<long long> vals;

		vals.push_back(LLONG_MAX);
		vals.push_back(1);
		bit.build(vals);
		check(bit.prefix_sum(0, out) && out == LLONG_MAX &&
			bit.prefix_sum(1, out) && out == LLONG_MIN &&
			bit.range_sum(0, 1, out) && out == LLONG_MIN &&
			bit.add(1, 1) && bit.range_sum(0, 1, out) && out == LLONG_MIN + 1,
			"spec: fenwick wrap add/prefix/range");
		{
			Ctree_fenwick lb;
			std::vector<long long> zeros;

			zeros.push_back(0);
			zeros.push_back(2);
			zeros.push_back(0);
			zeros.push_back(3);
			lb.build(zeros);
			check(lb.lower_bound(0) == -1 && lb.lower_bound(-5) == -1 &&
				lb.lower_bound(1) == 1 && lb.lower_bound(2) == 1 &&
				lb.lower_bound(3) == 3 && lb.lower_bound(5) == 3 &&
				lb.lower_bound(6) == -1, "spec: fenwick lower_bound boundaries");
			lb.clear();
			check(lb.empty() && lb.lower_bound(1) == -1 &&
				!lb.add(0, 1) && !lb.prefix_sum(0, out), "spec: fenwick empty");
		}
	}
	// ---- randomized overflow differential: segment min/max under lazy adds ----
	{
		static const long long extremes[] = {
			0, 1, -1, 2, -2, 42, -42, LLONG_MAX, LLONG_MIN,
			LLONG_MAX - 1, LLONG_MIN + 1, LLONG_MAX / 2, LLONG_MIN / 2
		};
		const size_t ne = sizeof(extremes) / sizeof(extremes[0]);
		const int n = 12;
		unsigned int seed = 0x51f15eedU;
		Ctree_segment seg;
		std::vector<long long> model;
		bool ok = true;
		int step;
		int i;

		for (i = 0; i < n; ++i)
		{
			seed = seed * 1103515245u + 12345u;
			model.push_back(extremes[(seed >> 8) % ne]);
		}
		seg.build(model);
		for (step = 0; step < 300 && ok; ++step)
		{
			int op;
			int a;
			int b;

			seed = seed * 1103515245u + 12345u;
			op = (int)((seed >> 8) % 5);
			seed = seed * 1103515245u + 12345u;
			a = (int)((seed >> 8) % n);
			seed = seed * 1103515245u + 12345u;
			b = (int)((seed >> 8) % n);
			if (a > b) std::swap(a, b);
			seed = seed * 1103515245u + 12345u;
			{
				long long delta = extremes[(seed >> 8) % ne];

				if (op == 0) ok = ok && seg.point_set(a, delta);
				else if (op == 1) ok = ok && seg.point_add(a, delta);
				else if (op == 2) ok = ok && seg.range_add(a, b, delta);
				else if (op == 3) ok = ok && seg.range_add(a, a, delta);
				else ok = ok && seg.range_add(0, n - 1, delta);
				if (!ok) break;
				if (op == 0) model[(size_t)a] = delta;
				else if (op == 1) model[(size_t)a] = audit_wrap_add(model[(size_t)a], delta);
				else if (op == 2) for (i = a; i <= b; ++i) model[(size_t)i] = audit_wrap_add(model[(size_t)i], delta);
				else if (op == 3) model[(size_t)a] = audit_wrap_add(model[(size_t)a], delta);
				else for (i = 0; i < n; ++i) model[(size_t)i] = audit_wrap_add(model[(size_t)i], delta);
			}
			for (i = 0; i < n; ++i)
			{
				long long v = 0;

				if (!seg.value_at(i, v) || v != model[(size_t)i]) { ok = false; break; }
			}
			for (i = 0; i < n && ok; ++i)
			{
				int j;
				long long s = 0;
				long long lo = LLONG_MAX;
				long long hi = LLONG_MIN;

				for (j = i; j < n; ++j)
				{
					s = audit_wrap_add(s, model[(size_t)j]);
					if (model[(size_t)j] < lo) lo = model[(size_t)j];
					if (model[(size_t)j] > hi) hi = model[(size_t)j];
				}
				{
					long long q = 0;

					if (!seg.range_sum(i, n - 1, q) || q != s) { ok = false; break; }
					if (!seg.range_min(i, n - 1, q) || q != lo) { ok = false; break; }
					if (!seg.range_max(i, n - 1, q) || q != hi) { ok = false; break; }
				}
				(void)j;
			}
		}
		check(ok, "spec: segment randomized overflow differential");
	}
	// ---- randomized overflow differential: HLD path/subtree aggregates ----
	{
		Ctree t;
		tree_node *root = t.new_root(LLONG_MAX, "r");
		tree_node *a = t.new_child(root, 1, "a");
		tree_node *b = t.new_child(a, LLONG_MIN, "b");
		tree_node *c = t.new_child(root, 0, "c");
		Ctree_hld hld(root);
		std::vector<long long> model;
		unsigned int seed = 0x0a11c0deU;
		bool ok = true;
		int step;
		long long deltas[] = { 1, -1, LLONG_MAX, LLONG_MIN, 2, -2 };

		model.push_back(LLONG_MAX);
		model.push_back(1);
		model.push_back(LLONG_MIN);
		model.push_back(0);
		(void)b;
		(void)c;
		for (step = 0; step < 200 && ok; ++step)
		{
			int op;
			int i;
			long long d;
			long long sum = 0;
			long long lo = LLONG_MAX;
			long long hi = LLONG_MIN;
			long long got = 0;

			seed = seed * 1103515245u + 12345u;
			op = (int)((seed >> 8) % 4);
			seed = seed * 1103515245u + 12345u;
			d = deltas[(seed >> 8) % 6];
			if (op == 0) ok = ok && hld.path_add(root, c, d);
			else if (op == 1) ok = ok && hld.subtree_add(a, d);
			else if (op == 2) ok = ok && hld.point_add(b, d);
			else ok = ok && hld.path_add(root, b, d);
			if (!ok) break;
			if (op == 0) { model[0] = audit_wrap_add(model[0], d); model[3] = audit_wrap_add(model[3], d); }
			else if (op == 1) { model[1] = audit_wrap_add(model[1], d); model[2] = audit_wrap_add(model[2], d); }
			else if (op == 2) model[2] = audit_wrap_add(model[2], d);
			else { model[0] = audit_wrap_add(model[0], d); model[1] = audit_wrap_add(model[1], d); model[2] = audit_wrap_add(model[2], d); }
			for (i = 0; i < 4; ++i)
			{
				sum = audit_wrap_add(sum, model[(size_t)i]);
				if (model[(size_t)i] < lo) lo = model[(size_t)i];
				if (model[(size_t)i] > hi) hi = model[(size_t)i];
			}
			if (!hld.path_sum(root, c, got) || got != audit_wrap_add(audit_wrap_add(model[0], model[3]), 0)) ok = false;
			if (!hld.path_min(root, c, got) || got != (model[0] < model[3] ? model[0] : model[3])) ok = false;
			if (!hld.path_max(root, c, got) || got != (model[0] > model[3] ? model[0] : model[3])) ok = false;
			if (!hld.subtree_sum(a, got) || got != audit_wrap_add(model[1], model[2])) ok = false;
			if (!hld.subtree_min(a, got) || got != (model[1] < model[2] ? model[1] : model[2])) ok = false;
			if (!hld.subtree_max(a, got) || got != (model[1] > model[2] ? model[1] : model[2])) ok = false;
			if (!hld.path_sum(root, b, got) || got != audit_wrap_add(audit_wrap_add(model[0], model[1]), model[2])) ok = false;
		}
		check(ok, "spec: hld randomized overflow differential");
	}
	// ---- legacy Ctree_algo overflow wrapping and cyclic equal termination ----
	{
		Ctree over;
		tree_node *root = over.new_root(LLONG_MAX, "r");

		over.new_child(root, 1, "c");
		check(Ctree_algo::max_path_sum(root) == 1,
			"spec: legacy max_path_sum wraps at LLONG_MAX");
		check(Ctree_generic::max_path_sum(root, out) && out == 1,
			"spec: generic max_path_sum agrees on wrap");
	}
	{
		tree_node r;
		tree_node c1;
		tree_node c2;
		Ctree dummy;

		r.value = LLONG_MAX;
		c1.value = LLONG_MAX;
		c2.value = LLONG_MAX;
		r.add_sub_node(&c1);
		r.add_sub_node(&c2);
		check(Ctree_algo::tree_max_independent_set(&r) == LLONG_MAX,
			"spec: legacy MIS wraps at LLONG_MAX");
		check(Ctree_generic::tree_max_independent_set(&r, out) && out == LLONG_MAX,
			"spec: generic MIS agrees on wrap");
		(void)dummy;
	}
	{
		tree_node x;
		tree_node y;

		x.value = 5;
		y.value = 5;
		x.sub_node.push_back((void *)&y);
		y.parent = &x;
		y.sub_node.push_back((void *)&x);
		x.parent = &y;
		check(Ctree_algo::equal(&x, &y), "spec: legacy equal terminates on cycles");
		check(Ctree_algo::equal(&x, &x), "spec: legacy equal self cycle");
		y.value = 6;
		check(!Ctree_algo::equal(&x, &y), "spec: legacy equal detects cycle value diff");
		y.value = 5;
		{
			tree_node leaf;

			leaf.value = 5;
			check(!Ctree_algo::equal(&x, &leaf), "spec: legacy equal cycle vs leaf false");
		}
		x.sub_node.clear();
		y.sub_node.clear();
		x.parent = nullptr;
		y.parent = nullptr;
	}
	// ---- malformed input and boundary audit across indexed structures ----
	{
		tree_node root;
		tree_node child;
		tree_node a;
		tree_node b;

		root.value = 1;
		child.value = 2;
		a.value = 3;
		b.value = 4;
		root.sub_node.push_back((void *)&child);
		child.sub_node.push_back((void *)&root);//cycle
		{
			Ctree_lca lca;
			Ctree_hld hld;
			Ctree_rmq rmq;
			Ctree_centroid cen;

			check(!lca.build(&root) && lca.empty() && lca.max_depth() == -1,
				"spec: lca rejects cycle and clears");
			check(!hld.build(&root) && hld.empty() && hld.max_depth() == -1,
				"spec: hld rejects cycle and clears");
			check(!rmq.build(&root) && rmq.empty() && rmq.max_depth() == -1 &&
				rmq.euler_size() == 0, "spec: rmq rejects cycle and clears");
			check(!cen.build(&root) && cen.empty() && cen.marked_count() == 0,
				"spec: centroid rejects cycle and clears");
		}
		child.sub_node.clear();
		root.sub_node.clear();
		a.sub_node.push_back((void *)&b);
		b.sub_node.push_back((void *)&a);
		{
			Ctree_lca lca;
			Ctree_hld hld;
			Ctree_rmq rmq;
			Ctree_centroid cen;
			Ctree_lct lct;
			unsigned long long hout = 0;

			check(!lca.build(&a) && !hld.build(&a) && !rmq.build(&a) && !cen.build(&a),
				"spec: two-node cycle rejected by indexes");
			check(!Ctree_iso::rooted_isomorphic(&a, &b) &&
				!Ctree_iso::isomorphic(&a, &b) &&
				!Ctree_iso::rooted_hash(&a, hout) && !Ctree_iso::hash(&a, hout),
				"spec: legacy iso rejects cycles");
			check(lct.link(&a, &b) && lct.connected(&a, &b) &&
				!lct.link(&a, &b), "spec: lct rejects already-connected link");
		}
		a.sub_node.clear();
		b.sub_node.clear();
	}
	{
		Ctree t;
		tree_node *r = t.new_root(1, "r");
		tree_node *c = t.new_child(r, 2, "c");
		tree_node *g = t.new_child(c, 3, "g");
		Ctree_lca lca(r);
		Ctree_hld hld(r);
		Ctree_rmq rmq(r);
		std::vector<tree_node *> euler;
		tree_node *unrelated = nullptr;

		check(lca.size() == 3 && lca.max_depth() == 2 && lca.depth(g) == 2 &&
			lca.lca(g, c) == c && lca.distance(g, r) == 2 &&
			lca.kth_ancestor(g, 2) == r && lca.kth_ancestor(g, 3) == nullptr &&
			lca.node_at_depth(g, -1) == nullptr && lca.node_at_depth(g, 3) == nullptr &&
			lca.path_kth(r, g, 1) == c && lca.path_kth(r, g, 2) == g &&
			lca.path_kth(r, g, 3) == nullptr && lca.on_path(c, r, g) &&
			!lca.on_path(r, c, g), "spec: lca boundary queries");
		check(hld.size() == 3 && hld.lca(g, c) == c && hld.distance(g, r) == 2 &&
			hld.kth_ancestor(g, 2) == r && hld.kth_ancestor(g, 3) == nullptr &&
			hld.kth_on_path(r, g, 2) == g && hld.kth_on_path(r, g, 3) == nullptr &&
			hld.subtree_size(c) == 2 && hld.on_path(c, r, g) &&
			!hld.on_path(r, c, g) && hld.path_nodes(r, g, euler) && euler.size() == 3 &&
			euler[0] == r && euler[1] == c && euler[2] == g,
			"spec: hld boundary queries/path nodes");
		check(rmq.size() == 3 && rmq.euler_size() == 5 && rmq.max_depth() == 2 &&
			rmq.lca(g, c) == c && rmq.distance(g, r) == 2 &&
			rmq.euler(euler) && euler.size() == 5 && euler[0] == r && euler[1] == c &&
			euler[2] == g && euler[3] == c && euler[4] == r,
			"spec: rmq euler/depth/lca");
		{
			Ctree_centroid cen(r);
			int dist = -99;

			check(cen.size() == 3 && cen.max_centroid_depth() >= 0 &&
				!cen.nearest_marked(g, dist) && dist == -99 &&
				cen.centroid_ancestors(g, euler) && !euler.empty() &&
				!cen.mark(unrelated) && !cen.mark(nullptr) &&
				cen.mark(g) && cen.mark(g) && cen.marked_count() == 1 &&
				cen.nearest_marked(g, dist) && dist == 0,
				"spec: centroid marks/nearest");
			cen.reset_marks();
			check(cen.marked_count() == 0 && !cen.nearest_marked(g, dist),
				"spec: centroid reset marks");
		}
	}
	{
		Ctree_segment seg;
		Ctree_union_find uf;
		Ctree_heap heap;
		Ctree_leftist left;
		Ctree_skew skew;
		Ctree_trie trie;

		check(!uf.init(-1) && uf.count() == 0 && uf.find(0) == -1 &&
			!uf.unite(0, 0) && uf.component_size(0) == -1,
			"spec: union-find negative init/invalid ops");
		check(uf.init(0) && uf.count() == 0 && uf.find(0) == -1 &&
			uf.init(3) && uf.count() == 3 && uf.unite(0, 2) && uf.unite(0, 2) == false &&
			uf.connected(0, 2) && !uf.connected(0, 1) &&
			uf.component_size(2) == 2 && uf.component_size(1) == 1 &&
			!uf.unite(-1, 0) && !uf.connected(0, 3), "spec: union-find boundaries");
		check(heap.empty() && !heap.top(out) && !heap.pop(out) &&
			Ctree_heap::heap_sort(std::vector<long long>()).empty(), "spec: heap empty");
		out = 123;
		check(left.empty() && !left.top(out) && out == 123 && !left.pop(out) &&
			out == 123 && left.merge(left) && left.validate(),
			"spec: leftist empty/self merge");
		out = 123;
		check(skew.empty() && !skew.top(out) && out == 123 && !skew.pop(out) &&
			out == 123 && skew.merge(skew) && skew.validate(),
			"spec: skew empty/self merge");
		check(trie.insert("") && trie.count() == 1 && trie.contains("") &&
			trie.starts_with("") && trie.erase("") && trie.count() == 0 &&
			trie.node_count() == 1 && trie.insert(std::string("a\0b", 3)) &&
			trie.starts_with(std::string("a\0", 2)) && trie.erase(std::string("a\0b", 3)) &&
			trie.node_count() == 1, "spec: trie empty/NUL words/prune");
		check(seg.empty() && !seg.point_set(0, 0) && !seg.range_sum(0, 0, out),
			"spec: segment empty");
	}
}

static void test_map_corrupt_copy_audit()
{
	typedef Ctree_map<long long, long long> Map;

	//Corrupt shared/cyclic public roots: copy/assignment/clear must terminate and
	//release each node once (O16 map hardening; validate still reports corrupt).
	{
		Map src;
		Map copy;
		Map assigned;

		src.insert(1, 10);
		src.insert(2, 20);
		src.root->left = src.root;//self-cycle at root
		copy = Map(src);
		assigned = src;
		check(copy.validate() && copy.size() == 2 && !src.validate(),
			"map: corrupt cycle copy terminates");
		check(assigned.validate() && assigned.size() == 2,
			"map: corrupt cycle assignment terminates");
		check(copy.find(2) != nullptr && *copy.find(2) == 20 &&
			copy.find(1) != nullptr && *copy.find(1) == 10,
			"map: corrupt cycle copy keeps visible nodes");
		src.clear();
		copy.clear();
		assigned.clear();
		check(src.empty() && copy.empty() && assigned.empty(),
			"map: corrupt clears safe");
	}
	{
		Map src;
		Map copy;

		src.insert(0, 10);
		src.insert(-1, 20);
		src.root->right = src.root->left;//shared child on the correct side (DAG)
		copy = Map(src);
		check(copy.validate() && copy.size() == 2 && copy.find(-1) != nullptr &&
			*copy.find(-1) == 20 && copy.find(0) != nullptr &&
			*copy.find(0) == 10 && !src.validate(),
			"map: corrupt shared-child copy dedupes");
		src.clear();
		copy.clear();
		check(src.empty() && copy.empty(), "map: corrupt shared clear safe");
	}
}

static void test_o13_numeric_text_edges()
{
	//DB manual decimal parse/format round-trips LLONG/INT extremes and rejects
	//oversized or non-canonical fields exactly like the previous strtoll path.
	{
		Ctree_db db;
		long long id1;
		long long id2;
		long long id3;
		std::string text;
		std::string err;
		Ctree_db back;
		Ctree_db_node rec;

		id1 = db.add_root(LLONG_MIN, "\xff", INT_MIN, INT_MAX);
		id2 = db.add_child(id1, LLONG_MAX, "", 0, 0);
		id3 = db.add_child(id1, 0, "-", 1, -1);
		check(id1 == 1 && id2 == 2 && id3 == 3 && db.serialize(text),
			"o13: db extreme serialize");
		check(text.find("-9223372036854775808 -2147483648 2147483647 ff\n") != std::string::npos &&
			text.find(" 9223372036854775807 0 0 -\n") != std::string::npos &&
			text.find(" 0 1 -1 2d\n") != std::string::npos,
			"o13: db extreme text format");
		check(back.deserialize(text, &err) && back.size() == 3 &&
			back.get_node(id1, rec) && rec.value == LLONG_MIN &&
			rec.type == INT_MIN && rec.property == INT_MAX && rec.label == "\xff",
			"o13: db extreme roundtrip root");
		check(back.get_node(id2, rec) && rec.value == LLONG_MAX && rec.label.empty() &&
			back.get_node(id3, rec) && rec.value == 0 && rec.label == "-",
			"o13: db extreme roundtrip children");
	}
	{
		const char *bad_values[] = {
			"9223372036854775808", "-9223372036854775809", "+1", "-", "1x",
			"0x10", "1e3", "--1", "999999999999999999999"
		};
		bool all_bad = true;
		Ctree_db db;

		for (size_t i = 0; i < sizeof(bad_values) / sizeof(bad_values[0]); ++i)
		{
			std::string doc = "tree-db/1\ncount 1\nnode 1 0 ";
			std::string err;

			doc += bad_values[i];
			doc += " 0 0 6e\n";
			if (db.deserialize(doc, &err) || !db.empty() || err.empty()) all_bad = false;
		}
		check(all_bad, "o13: db rejects malformed/overflow signed values");
		{
			Ctree_db lead;
			Ctree_db_node rec;
			std::string err;

			check(lead.deserialize("tree-db/1\r\ncount 0001\r\nnode 1 0 007 0 0 6E\r\n", &err) &&
				lead.size() == 1 && lead.get_node(1, rec) && rec.value == 7 &&
				rec.label == "n", "o13: db CRLF/leading-zero/uppercase-hex accepted");
		}
		{
			Ctree_db tmp;
			std::string err;

			check(!tmp.deserialize("tree-db/1\ncount 1\nnode 1 0 1 2147483648 0 6e\n", &err) &&
				tmp.empty(), "o13: db rejects type int overflow");
			check(!tmp.deserialize("tree-db/1\ncount 1\nnode 1 0 1 0 0 6\n", &err) &&
				!tmp.deserialize("tree-db/1\ncount 1\nnode 1 0 1 0 0 zz\n", &err),
				"o13: db rejects odd/non-hex labels");
		}
	}
	//Codec manual decimal parse/format mirror the same edges.
	{
		Ctree tree;
		tree_node *root = tree.new_root(LLONG_MIN, "");
		tree_node *child = tree.new_child(root, LLONG_MAX, "\xff");
		std::string enc;
		std::string err;
		Ctree out;

		root->type = INT_MIN;
		root->property = INT_MAX;
		child->type = 1;
		child->property = -1;
		check(Ctree_codec::encode(tree, enc) &&
			enc.find("node -9223372036854775808 -2147483648 2147483647 1 -\n") != std::string::npos &&
			enc.find("node 9223372036854775807 1 -1 0 ff\n") != std::string::npos,
			"o13: codec extreme text format");
		check(Ctree_codec::decode(enc, out, &err) && out.size() == 2 &&
			out.root(0) != nullptr && out.root(0)->value == LLONG_MIN &&
			out.root(0)->type == INT_MIN && out.root(0)->property == INT_MAX &&
			out.root(0)->child(0) != nullptr &&
			out.root(0)->child(0)->value == LLONG_MAX &&
			out.root(0)->child(0)->label == "\xff", "o13: codec extreme roundtrip");
	}
	{
		const char *bad_values[] = {
			"9223372036854775808", "-9223372036854775809", "+1", "-", "1x",
			"0x10", "1e3", "--1", "999999999999999999999"
		};
		bool all_bad = true;
		Ctree out;

		for (size_t i = 0; i < sizeof(bad_values) / sizeof(bad_values[0]); ++i)
		{
			std::string doc = "tree-codec/1\nroots 1\nnode ";
			std::string err;

			doc += bad_values[i];
			doc += " 0 0 0 -\n";
			if (Ctree_codec::decode(doc, out, &err) || !out.empty() || err.empty()) all_bad = false;
		}
		check(all_bad, "o13: codec rejects malformed/overflow signed values");
		{
			Ctree lead;
			std::string err;

			check(Ctree_codec::decode("tree-codec/1\r\nroots 01\r\nnode 0007 0 0 0 6E\r\n", lead, &err) &&
				lead.size() == 1 && lead.root(0) != nullptr &&
				lead.root(0)->value == 7 && lead.root(0)->label == "n",
				"o13: codec CRLF/leading-zero/uppercase-hex accepted");
		}
		{
			Ctree tmp;
			std::string err;

			check(!Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 2147483648 0 0 -\n", tmp, &err) &&
				tmp.empty(), "o13: codec rejects type int overflow");
			check(!Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 6\n", tmp, &err) &&
				!Ctree_codec::decode("tree-codec/1\nroots 1\nnode 1 0 0 0 zz\n", tmp, &err),
				"o13: codec rejects odd/non-hex labels");
		}
	}
}

static void test_db_atomic_temp()
{
	std::string dir;

	if (!make_temp_dir(dir))
	{
		std::printf("robustness: cannot create temp dir (skipping fs tests)\n");
		return;
	}
	{
		const std::string path = dir + "/db.dat";
		const std::string victim = dir + "/victim.dat";
		const std::string legacy_tmp = path + ".tmp";
		const std::string cand0 = temp_path_for(path, 0);
		const std::string cand1 = temp_path_for(path, 1);
		Ctree_db db;
		long long r = db.add_root(7, "root");
		std::string err = "sentinel";
		std::string got;

		db.add_child(r, 8, "child");
		remove_db_files(path);
		std::remove(victim.c_str());
		check(write_file(victim, "victim-data"), "db temp: write victim");
		// Legacy "<path>.tmp" symlink must never be followed or clobbered.
		check(symlink(victim.c_str(), legacy_tmp.c_str()) == 0, "db temp: symlink legacy tmp");
		check(db.save_file(path, &err) && err.empty(), "db temp: save with legacy symlink");
		check(read_file(victim, got) && got == "victim-data", "db temp: legacy symlink victim intact");
		check(is_symlink(legacy_tmp), "db temp: legacy symlink not clobbered");
		{
			Ctree_db loaded;

			check(loaded.load_file(path, &err) && loaded.size() == 2,
				"db temp: roundtrip with legacy symlink");
		}
		remove_db_files(path);
		std::remove(victim.c_str());
		std::remove(legacy_tmp.c_str());

		// A pre-existing candidate name (or symlink) must be skipped via O_EXCL.
		check(write_file(victim, "victim2"), "db temp: write victim2");
		check(symlink(victim.c_str(), cand0.c_str()) == 0, "db temp: symlink candidate0");
		check(db.save_file(path, &err) && err.empty(), "db temp: save skips EEXIST candidate");
		check(read_file(victim, got) && got == "victim2", "db temp: candidate victim intact");
		check(is_symlink(cand0), "db temp: candidate symlink not clobbered");
		check(!path_exists(cand1), "db temp: renamed temp cleaned");
		{
			Ctree_db loaded;

			check(loaded.load_file(path, &err) && loaded.size() == 2,
				"db temp: roundtrip after EEXIST skip");
		}
		remove_db_files(path);
		std::remove(victim.c_str());
		std::remove(cand0.c_str());

		// A legacy regular "<path>.tmp" file is left untouched as well.
		check(write_file(legacy_tmp, "legacy-file"), "db temp: write legacy regular tmp");
		check(db.save_file(path, &err) && err.empty(), "db temp: save with legacy regular tmp");
		check(read_file(legacy_tmp, got) && got == "legacy-file", "db temp: legacy regular tmp intact");
		remove_db_files(path);
		std::remove(legacy_tmp.c_str());

		// Error path: missing directory fails cleanly and leaves no temp.
		err = "sentinel";
		check(!db.save_file(dir + "/missing_dir/db.dat", &err) && !err.empty(),
			"db temp: missing directory fails with error");
		check(!path_exists(temp_path_for(dir + "/missing_dir/db.dat", 0)),
			"db temp: missing directory leaves no temp");
		// Normal save leaves no temp candidates behind.
		check(db.save_file(path, &err) && err.empty(), "db temp: normal save");
		check(!path_exists(temp_path_for(path, 0)) && !path_exists(path + ".tmp"),
			"db temp: normal save leaves no temp files");
		remove_db_files(path);
	}
	rmdir(dir.c_str());
}

static void test_float_udata_codec()
{
	float vals[4];

	vals[0] = 1.0f;
	vals[1] = -0.0f;
	vals[2] = std::numeric_limits<float>::infinity();
	vals[3] = std::numeric_limits<float>::quiet_NaN();
	for (int i = 0; i < 4; ++i)
	{
		Udata u;
		tree_payload p;
		tree_payload dec;
		std::string tag;
		std::string text;
		std::string err;

		u = Udata();
		u.type = UdataType::float_f;
		u.data.f = vals[i];
		u.len = 1;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text, &err) && tag == "udata.float",
			"float udata: encode");
		check(tree_payload_codec::decode(tag, text, dec, nullptr, &err) && dec == p,
			"float udata: decode roundtrip");
	}
	{
		const char *tokens[5] = { "1:00000000", "1:80000000", "1:3f800000", "1:7f800000", "1:7fc00000" };
		for (int i = 0; i < 5; ++i)
		{
			tree_payload p;
			std::string err;

			check(tree_payload_codec::decode("udata.float", tokens[i], p, nullptr, &err) &&
				p.is_udata() && p.udata_type() == UdataType::float_f,
				"float udata: known token bits");
		}
	}
}

static void test_codec_header_strictness()
{
	Ctree tree;
	std::string text;

	tree.new_root(tree_payload::make_int(1), "n");
	Ctree_codec::encode_v2(tree, text);
	{
		std::string doubled = "tree-codec/2\n" + text;
		Ctree out;
		std::string err;

		check(!Ctree_codec::decode_v2(doubled, out, &err) && out.empty() && !err.empty(),
			"codec: duplicated header rejected atomically");
	}
	{
		Ctree out;
		std::string err;

		check(Ctree_codec::decode_v2("tree-codec/2\r\nroots 0\r\n", out, &err) &&
			out.empty(), "codec: CRLF v2 empty forest accepted");
	}
}

int main()
{
	test_db_atomic_temp();
	test_float_udata_codec();
	test_codec_header_strictness();
	test_custom_compare_symmetry();
	test_numeric_cross_type();
	test_conversion_boundaries();
	test_codec_boundaries();
	test_map_exception_safety();
	test_map_iterators_and_ranges();
	test_generic_traversal_audit();
	test_generic_compare_iso_hash();
	test_generic_dp_transform_audit();
	test_codec_limits_and_boundaries();
	test_db_boundaries_and_indexes();
	test_ctree_ownership_and_copy_audit();
	test_specialized_structures_audit();
	test_ordered_trees_audit();
	test_o13_numeric_text_edges();
	test_map_corrupt_copy_audit();
	std::printf("TREE_ROBUSTNESS pass=%d fail=%d\n", g_pass, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
