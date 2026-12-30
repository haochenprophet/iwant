// Error-audit & optimization campaign (O1+): regression tests for defects and
// hardening fixes discovered by static analysis and adversarial review.
#include "tree.h"
#include "tree_db.h"
#include "tree_payload.h"

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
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
	std::printf("TREE_ROBUSTNESS pass=%d fail=%d\n", g_pass, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
