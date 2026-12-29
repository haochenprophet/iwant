// Generic payload validation (round G1+).
// Build with the minimal Object stub (see payload_check.py) and all src/tree/*.cpp.
#include "tree_payload.h"
#include "tree.h"

#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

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

static const tree_payload &self(const tree_payload &p)
{
	return p;
}

// ---- custom test type: Point ------------------------------------------------
struct Point
{
	int x;
	int y;
};

static int g_point_compare_calls = 0;
static int g_point_equal_calls = 0;
static int g_point_hash_calls = 0;
static int g_point_clone_calls = 0;
static int g_point_destroy_calls = 0;
static int g_point_text_calls = 0;
static bool g_point_clone_fail = false;

static int point_compare(const void *a, size_t asize, const void *b, size_t bsize)
{
	const Point *pa = (const Point *)a;
	const Point *pb = (const Point *)b;

	++g_point_compare_calls;
	if (asize != sizeof(Point) || bsize != sizeof(Point)) return 0;
	if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
	return (pa->y < pb->y) ? -1 : ((pa->y > pb->y) ? 1 : 0);
}

static bool point_equal(const void *a, size_t asize, const void *b, size_t bsize)
{
	const Point *pa = (const Point *)a;
	const Point *pb = (const Point *)b;

	++g_point_equal_calls;
	return asize == sizeof(Point) && bsize == sizeof(Point) &&
		pa->x == pb->x && pa->y == pb->y;
}

static unsigned long long point_hash(const void *a, size_t asize)
{
	const Point *p = (const Point *)a;

	++g_point_hash_calls;
	if (asize != sizeof(Point) || p == nullptr) return 0;
	return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x,
		(unsigned long long)(unsigned int)p->y);
}

static bool point_to_text(const void *a, size_t asize, std::string &out)
{
	const Point *p = (const Point *)a;
	char buf[64];
	int n;

	++g_point_text_calls;
	if (asize != sizeof(Point) || p == nullptr) return false;
	n = std::snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
	if (n <= 0) return false;
	out.assign(buf, (size_t)n);
	return true;
}

static bool point_from_text(const std::string &text, void **out, size_t &out_size)
{
	int x = 0;
	int y = 0;

	if (std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2) return false;
	{
		Point *p = new Point();
		p->x = x;
		p->y = y;
		*out = p;
		out_size = sizeof(Point);
	}
	return true;
}

static void *point_clone(const void *a, size_t asize)
{
	const Point *p = (const Point *)a;

	++g_point_clone_calls;
	if (g_point_clone_fail || asize != sizeof(Point) || p == nullptr) return nullptr;
	{
		Point *copy = new Point();
		copy->x = p->x;
		copy->y = p->y;
		return copy;
	}
}

static void point_destroy(void *a, size_t asize)
{
	++g_point_destroy_calls;
	(void)asize;
	delete (Point *)a;
}

static const tree_payload_ops point_ops = {
	"point",
	point_compare,
	point_equal,
	point_hash,
	point_to_text,
	point_from_text,
	point_clone,
	point_destroy
};

static const tree_payload_ops point_no_hash_ops = {
	"point_nohash",
	point_compare,
	point_equal,
	nullptr,
	point_to_text,
	point_from_text,
	point_clone,
	point_destroy
};

static const tree_payload_ops point_no_clone_ops = {
	"point_noclone",
	point_compare,
	point_equal,
	point_hash,
	point_to_text,
	point_from_text,
	nullptr,
	point_destroy
};

static const tree_payload_ops point_no_text_ops = {
	"point_notext",
	point_compare,
	point_equal,
	point_hash,
	nullptr,
	nullptr,
	point_clone,
	point_destroy
};

// ---- custom type without tag / invalid tag ----------------------------------
static const tree_payload_ops bad_tag_ops = {
	"bad:tag",
	nullptr,
	nullptr,
	nullptr,
	nullptr,
	nullptr,
	nullptr,
	nullptr
};

static void test_none_and_scalars()
{
	tree_payload none = tree_payload::make_none();

	check(none.kind() == TreePayloadKind::none && none.is_none(), "none kind");
	check(none.type_tag() == "none", "none tag");
	check(none.format() == "none", "none format");
	check(none.compare(tree_payload()) == 0, "none compare");
	check(none.hash() == tree_payload::make_none().hash(), "none hash stable");
	check(!none.is_numeric() && !none.is_udata() && !none.is_owned(), "none flags");
	check(none.udata_view() == nullptr && none.pointer() == nullptr, "none views");
	check(none.string_value().empty() && none.bytes_value().empty(), "none strings");

	{
		tree_payload b0 = tree_payload::make_bool(false);
		tree_payload b1 = tree_payload::make_bool(true);
		tree_payload i0 = tree_payload::make_int(0);
		tree_payload i1 = tree_payload::make_int(1);
		tree_payload u1 = tree_payload::make_uint(1);
		tree_payload r1 = tree_payload::make_real(1.0);
		tree_payload r0 = tree_payload::make_real(-0.0);
		long long iv = 0;
		unsigned long long uv = 0;
		double rv = 0.0;

		check(b0.kind() == TreePayloadKind::boolean && !b0.bool_value(), "bool false");
		check(b1.bool_value() && b1.is_numeric(), "bool true");
		check(b0.type_tag() == "bool" && b1.format() == "bool(true)", "bool tags/format");
		check(b0 < b1 && b0.compare(b1) == -1 && b1.compare(b0) == 1, "bool order");
		check(b0 == i0 && b1 == i1 && i1 == u1 && u1 == r1 && i1 == r1, "numeric cross equality");
		check(b1.hash() == i1.hash() && i1.hash() == u1.hash() && u1.hash() == r1.hash(),
			"numeric cross hash");
		check(b0.hash() == i0.hash() && i0.hash() == r0.hash(), "zero/-0 hash equal");
		check(i0 != b1 && i0.compare(b1) == -1, "numeric inequality");
		check(i1.to_int(iv) && iv == 1 && u1.to_uint(uv) && uv == 1 && r1.to_real(rv) && rv == 1.0,
			"numeric conversions");
		check(b0.type_tag() == "bool" && i0.type_tag() == "i64" && u1.type_tag() == "u64" && r1.type_tag() == "f64",
			"numeric tags");
		check(i0.format() == "int(0)" && u1.format() == "uint(1)", "int/uint format");
	}
	{
		tree_payload pos = tree_payload::make_real(1.5);
		tree_payload neg = tree_payload::make_real(-2.5);
		long long iv = 99;
		unsigned long long uv = 99;

		check(!pos.to_int(iv) && iv == 99, "fractional real to_int rejected");
		check(!neg.to_int(iv), "negative fractional to_int rejected");
		check(!neg.to_uint(uv), "negative real to_uint rejected");
		check(pos.as_int() == 1 && neg.as_int() == -2, "lenient as_int truncates");
		{
			double rv2 = 0.0;
			check(pos.to_real(rv2) && rv2 == 1.5, "real to_real");
		}
		check(pos.compare(tree_payload::make_real(1.0)) > 0 && pos < tree_payload::make_real(2.0),
			"fractional order");
		check(pos.hash() != tree_payload::make_real(1.0).hash(), "fractional hash differs");
	}
	{
		tree_payload nan = tree_payload::make_real(std::nan(""));
		tree_payload inf = tree_payload::make_real(HUGE_VAL);
		tree_payload ninf = tree_payload::make_real(-HUGE_VAL);

		check(nan.equal(nan) && nan.compare(nan) == 0, "NaN self equal");
		check(nan.hash() == tree_payload::make_real(std::nan("")).hash(), "NaN hash canonical");
		check(nan < ninf && ninf < tree_payload::make_int(0) && tree_payload::make_int(0) < inf,
			"NaN/-inf/0/+inf order");
		check(inf > tree_payload::make_uint(0), "inf > uint");
		{
			long long nv = 7;
			check(!nan.to_int(nv) && nv == 7 && !inf.to_int(nv) && nv == 7, "non-finite to_int rejected");
		}
	}
	{
		tree_payload lo = tree_payload::make_int(LLONG_MIN);
		tree_payload hi = tree_payload::make_int(LLONG_MAX);
		tree_payload umax = tree_payload::make_uint(ULLONG_MAX);
		tree_payload umax_s = tree_payload::make_uint((unsigned long long)LLONG_MAX);
		tree_payload real_hi = tree_payload::make_real(9223372036854775808.0);
		tree_payload real_u = tree_payload::make_uint(9223372036854775808ULL);
		long long iv = 0;
		unsigned long long uv = 0;

		check(lo < tree_payload::make_int(0) && hi == umax_s && hi < umax,
			"int boundaries order");
		check(tree_payload::make_int(-1) < tree_payload::make_uint(0) &&
			tree_payload::make_uint(0) < tree_payload::make_uint(1), "signed/unsigned boundary order");
		check(umax_s < umax, "uint max order");
		check(real_hi == real_u && real_hi.hash() == real_u.hash(), "double 2^63 == uint 2^63 + hash");
		check(umax.to_uint(uv) && uv == ULLONG_MAX && !umax.to_int(iv), "ULLONG_MAX conversions");
		check(!tree_payload::make_uint(9223372036854775808ULL).to_int(iv), "uint > LLONG_MAX to_int rejected");
		check(hi.to_int(iv) && iv == LLONG_MAX && lo.to_int(iv) && iv == LLONG_MIN, "LLONG bounds to_int");
		check(tree_payload::make_int(-1).as_uint() == 0, "negative as_uint lenient 0");
	}
	{
		tree_payload p = tree_payload::make_int(7);
		tree_payload q;
		Udata u;

		check(p.get_udata(u) && u.type == UdataType::long_long_ll && u.data.ll == 7, "int -> Udata");
		check(tree_payload::make_uint(9).get_udata(u) && u.type == UdataType::unsigned_long_long_ull && u.data.ull == 9,
			"uint -> Udata");
		check(tree_payload::make_real(2.5).get_udata(u) && u.type == UdataType::double_d && u.data.d == 2.5,
			"real -> Udata");
		check(tree_payload::make_bool(true).get_udata(u) && u.type == UdataType::bool_b && u.data.b,
			"bool -> Udata");
		check(tree_payload::make_string("hi").get_udata(u) && u.type == UdataType::std_string_ss &&
			u.data.ss != nullptr && *u.data.ss == "hi", "string -> Udata");
		check(tree_payload::make_bytes("ab").get_udata(u) && u.type == UdataType::buffer &&
			u.len == 2 && u.data.buffer.end != nullptr, "bytes -> Udata");
		q = p;
		check(q == p && q.hash() == p.hash(), "copy assignment");
	}
}

static void test_strings_bytes_wstring()
{
	{
		tree_payload empty = tree_payload::make_string("");
		tree_payload a = tree_payload::make_string("abc");
		tree_payload b = tree_payload::make_string(std::string("a\0b", 3));
		tree_payload c = tree_payload::make_string((const char *)nullptr);
		tree_payload s = tree_payload::make_string("abc");
		tree_payload copy = s;

		check(empty.kind() == TreePayloadKind::string && empty.string_value().empty(), "empty string");
		check(a.type_tag() == "string" && a.format() == "string[3]:616263", "string tag/format");
		check(b.string_value().size() == 3 && b.string_value()[1] == '\0', "string embedded NUL");
		check(c.string_value().empty() && c == empty, "null char* -> empty string");
		check(a != empty && empty < a && a < tree_payload::make_string("abd"), "string order");
		check(copy == s && copy.hash() == s.hash(), "string copy");
		check(tree_payload::make_bytes("abc") != a, "string != bytes");
		check(a < tree_payload::make_bytes("abc"), "string family before bytes family");
	}
	{
		tree_payload e = tree_payload::make_bytes((const void *)nullptr, 0);
		tree_payload a = tree_payload::make_bytes("ab\0c", 4);
		tree_payload b = tree_payload::make_bytes(std::string("ab\0c", 4));
		tree_payload bad = tree_payload::make_bytes((const void *)nullptr, 3);
		tree_payload copy = b;

		check(e.kind() == TreePayloadKind::bytes && e.bytes_value().empty(), "empty bytes");
		check(a == b && a.hash() == b.hash() && a.bytes_value().size() == 4, "bytes binary copy");
		check(copy == b && copy.hash() == b.hash(), "bytes copy");
		check(bad.is_none(), "null data with size -> none");
		check(a.compare(tree_payload::make_bytes("ab\0d", 4)) < 0, "bytes order embedded NUL");
		check(tree_payload::make_bytes("a") < tree_payload::make_bytes("aa"), "bytes length order");
	}
	{
		std::wstring w = L"hi";
		w.push_back((wchar_t)0x4e2d);
		tree_payload a = tree_payload::make_wstring(w);
		tree_payload b = a;
		tree_payload c = tree_payload::make_wstring(L"hz");

		check(a.kind() == TreePayloadKind::wstring && a.wstring_value() == w, "wstring value");
		check(a == b && a.hash() == b.hash() && a != c, "wstring copy/compare");
		check(tree_payload::make_wstring(L"a") < tree_payload::make_wstring(L"b"), "wstring order");
		check(a.type_tag() == "wstring", "wstring tag");
	}
}

static void test_custom()
{
	tree_payload none;
	bool ok = false;
	Point p1;
	Point p2;
	Point p3;

	p1.x = 1; p1.y = 2;
	p2.x = 1; p2.y = 2;
	p3.x = 2; p3.y = 0;

	check(tree_payload::make_custom(&p1, sizeof(Point), nullptr, false, &ok).is_none() && !ok,
		"custom null ops rejected");
	check(tree_payload::make_custom(&p1, sizeof(Point), &bad_tag_ops, false, &ok).is_none() && !ok,
		"custom invalid tag rejected");
	check(tree_payload::make_custom(&p1, sizeof(Point), &point_no_clone_ops, true, &ok).is_none() && !ok,
		"owned custom requires clone");
	g_point_destroy_calls = 0;

	{
		tree_payload borrowed = tree_payload::make_custom(&p1, sizeof(Point), &point_ops, false, &ok);
		tree_payload copy = borrowed;
		tree_payload other = tree_payload::make_custom(&p2, sizeof(Point), &point_ops, false, &ok);
		tree_payload third = tree_payload::make_custom(&p3, sizeof(Point), &point_ops, false, &ok);

		check(ok && borrowed.kind() == TreePayloadKind::custom, "borrowed custom kind");
		check(borrowed.custom_data() == &p1 && borrowed.custom_size() == sizeof(Point), "custom views");
		check(borrowed.ops() == &point_ops && borrowed.type_tag() == "custom.point", "custom tag");
		check(!borrowed.is_owned() && borrowed.is_numeric() == false, "custom flags");
		check(borrowed == other && borrowed != third, "custom equal/compare");
		check(borrowed < third && third > borrowed, "custom order");
		check(borrowed.hash() == other.hash() && borrowed.hash() != third.hash(), "custom hash");
		check(g_point_compare_calls > 0 && g_point_hash_calls > 0, "custom callbacks used");
		check(copy == borrowed && copy.custom_data() == &p1, "borrowed copy shares pointer");
		check(copy.pointer() == nullptr && copy.object() == nullptr && copy.udata_view() == nullptr,
			"custom other views null");
		check(borrowed.format().find("custom(point") != std::string::npos, "custom format");
	}
	{
		Point *heap1 = new Point();
		Point *heap2;
		int saves_clone = g_point_clone_calls;
		int saves_destroy = g_point_destroy_calls;

		heap1->x = 7;
		heap1->y = -3;
		tree_payload owned = tree_payload::make_custom(heap1, sizeof(Point), &point_ops, true, &ok);
		check(ok && owned.is_owned() && owned.custom_data() == heap1, "owned custom creation");
		{
			tree_payload copy = owned;
			heap2 = (Point *)copy.custom_data();
			check(copy == owned && copy.hash() == owned.hash(), "owned custom copy equality");
			check(heap2 != heap1 && heap2 != nullptr && heap2->x == 7 && heap2->y == -3, "owned custom deep clone");
			check(g_point_clone_calls == saves_clone + 1, "owned clone callback count");
		}
		check(g_point_destroy_calls == saves_destroy + 1, "owned copy destroyed once");
		{
			tree_payload moved = std::move(owned);
			check(owned.is_none() && moved.is_owned() && moved.custom_data() == heap1, "owned move");
			check(g_point_destroy_calls == saves_destroy + 1, "move did not destroy");
		}
		check(g_point_destroy_calls == saves_destroy + 2, "moved payload destroyed once");
	}
	{
		// owned custom destroy creates exactly one; owner manual free not applicable (destroy used)
	}
	{
		Point *heap = new Point();
		heap->x = 4;
		heap->y = 5;
		g_point_clone_fail = true;
		{
			tree_payload owned = tree_payload::make_custom(heap, sizeof(Point), &point_ops, true, &ok);
			check(ok && !owned.is_none(), "owned custom for clone-fail test");
			{
				tree_payload copy = owned;
				check(copy.is_none(), "clone failure -> empty copy");
			}
			// owned still valid; its destroy runs at scope end
		}
		g_point_clone_fail = false;
	}
	{
		tree_payload a = tree_payload::make_int(3);
		tree_payload b = tree_payload::make_custom(&p1, sizeof(Point), &point_no_hash_ops, false, &ok);
		tree_payload b2 = b;

		check(a < b, "numeric family before custom");
		check(b == b2 && b.hash() == b2.hash(), "custom no-hash pointer fallback hash");
	}
	{
		tree_payload_registry reg;
		check(reg.add(&point_ops) && reg.size() == 1, "registry add");
		check(!reg.add(&point_ops), "registry duplicate rejected");
		check(!reg.add(&bad_tag_ops), "registry bad tag rejected");
		check(!reg.add(nullptr), "registry null rejected");
		check(reg.find("point") == &point_ops && reg.find("missing") == nullptr && reg.find(nullptr) == nullptr,
			"registry find");
		reg.clear();
		check(reg.size() == 0, "registry clear");
	}
}

static void test_udata()
{
	Udata u;

	check(tree_payload::make_udata(Udata()).is_none(), "Udata none -> payload none");
	check(udata_type_valid(UdataType::buffer) && !udata_type_valid((UdataType)999), "udata type valid");
	check(std::string(udata_type_name(UdataType::std_string_ss)) == "string", "udata type name");
	{
		UdataType t;
		check(udata_type_from_name("int", t) && t == UdataType::int_i, "udata type from name");
		check(!udata_type_from_name("bogus", t), "udata type from name rejected");
	}
	{
		// scalar round trips for all numeric Udata types
		u = Udata();
		u.type = UdataType::bool_b;
		u.data.b = true;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p.kind() == TreePayloadKind::udata && p.type_tag() == "udata.bool", "udata bool tag");
			check(p.is_numeric() && p == tree_payload::make_bool(true), "udata bool numeric equal");
			check(p.hash() == tree_payload::make_int(1).hash(), "udata bool hash canonical");
			check(p.get_udata(out) && out.type == UdataType::bool_b && out.data.b, "udata bool roundtrip");
			check(p.udata_view() != nullptr && p.udata_view()->type == UdataType::bool_b, "udata view");
		}
		u = Udata();
		u.type = UdataType::char_c;
		u.data.c = (char)-5;
		{
			tree_payload p = tree_payload::make_udata(u);
			long long v = 0;
			check(p.type_tag() == "udata.char" && p.to_int(v) && v == -5, "udata char value");
		}
		u = Udata();
		u.type = UdataType::unsigned_char_uc;
		u.data.uc = 250;
		{
			tree_payload p = tree_payload::make_udata(u);
			unsigned long long v = 0;
			check(p.to_uint(v) && v == 250, "udata uchar value");
		}
		u = Udata();
		u.type = UdataType::wchart_wc;
		u.data.wc = (wchar_t)0x4e2d;
		{
			tree_payload p = tree_payload::make_udata(u);
			long long v = 0;
			check(p.type_tag() == "udata.wchar" && p.to_int(v) && v == 0x4e2d, "udata wchar value");
		}
		u = Udata();
		u.type = UdataType::short_s;
		u.data.s = (short)-32000;
		check(tree_payload::make_udata(u) == tree_payload::make_int(-32000), "udata short equal int");
		u = Udata();
		u.type = UdataType::unsigned_short_us;
		u.data.us = 65000;
		check(tree_payload::make_udata(u) == tree_payload::make_uint(65000), "udata ushort equal uint");
		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = -123456789;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p == tree_payload::make_int(-123456789), "udata int equal");
			check(p.get_udata(out) && out.type == UdataType::int_i && out.data.i == -123456789, "udata int roundtrip");
		}
		u = Udata();
		u.type = UdataType::unsigned_int_ui;
		u.data.ui = 4000000000U;
		check(tree_payload::make_udata(u) == tree_payload::make_uint(4000000000ULL), "udata uint equal");
		u = Udata();
		u.type = UdataType::long_l;
		u.data.l = -42L;
		{
			tree_payload p = tree_payload::make_udata(u);
			long long v = 0;
			Udata out;
			check(p.to_int(v) && v == -42 && p.get_udata(out) && out.type == UdataType::long_l && out.data.l == -42L,
				"udata long roundtrip");
		}
		u = Udata();
		u.type = UdataType::unsigned_long_ul;
		u.data.ul = 123UL;
		check(tree_payload::make_udata(u) == tree_payload::make_uint(123), "udata ulong equal");
		u = Udata();
		u.type = UdataType::long_long_ll;
		u.data.ll = LLONG_MIN;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p == tree_payload::make_int(LLONG_MIN), "udata llong equal");
			check(p.get_udata(out) && out.type == UdataType::long_long_ll && out.data.ll == LLONG_MIN,
				"udata llong roundtrip");
		}
		u = Udata();
		u.type = UdataType::unsigned_long_long_ull;
		u.data.ull = ULLONG_MAX;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p == tree_payload::make_uint(ULLONG_MAX), "udata ullong equal");
			check(p.get_udata(out) && out.type == UdataType::unsigned_long_long_ull && out.data.ull == ULLONG_MAX,
				"udata ullong roundtrip");
		}
		u = Udata();
		u.type = UdataType::float_f;
		u.data.f = 1.5f;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p == tree_payload::make_real(1.5), "udata float equal");
			check(p.get_udata(out) && out.type == UdataType::float_f && out.data.f == 1.5f, "udata float roundtrip");
		}
		u = Udata();
		u.type = UdataType::double_d;
		u.data.d = -2.25;
		{
			tree_payload p = tree_payload::make_udata(u);
			Udata out;
			check(p == tree_payload::make_real(-2.25) && p.hash() == tree_payload::make_real(-2.25).hash(),
				"udata double equal/hash");
			check(p.get_udata(out) && out.type == UdataType::double_d && out.data.d == -2.25,
				"udata double roundtrip");
		}
	}
	{
		// strings: deep copy, null vs empty, ordering and cross-kind equality
		std::string src = "hello";
		Udata su;
		Udata out;
		tree_payload p;
		tree_payload empty;
		Udata eu;
		std::string es;

		su.type = UdataType::std_string_ss;
		su.data.ss = &src;
		su.len = 7;
		p = tree_payload::make_udata(su);
		src = "CHANGED";
		check(p.kind() == TreePayloadKind::udata && p.type_tag() == "udata.string", "udata string tag");
		check(p == tree_payload::make_string("hello"), "udata string deep copy + cross-kind equal");
		check(p.hash() == tree_payload::make_string("hello").hash(), "udata string hash cross-kind");
		check(p.get_udata(out) && out.type == UdataType::std_string_ss && out.data.ss != nullptr &&
			*out.data.ss == "hello" && out.data.ss != &src, "udata string roundtrip copies");
		check(out.len == 7, "udata string len preserved");

		eu.type = UdataType::std_string_ss;
		eu.data.ss = nullptr;
		empty = tree_payload::make_udata(eu);
		check(empty.is_udata() && empty.type_tag() == "udata.string", "udata null string tag");
		check(empty != tree_payload::make_string(""), "null string != empty string");
		check(empty < tree_payload::make_string(""), "null string sorts first");
		check(empty.format() == "udata.string(null)", "null string format");
		check(empty.get_udata(out) && out.type == UdataType::std_string_ss && out.data.ss == nullptr,
			"null string roundtrip");
		es = "";
		su.data.ss = &es;
		su.len = 1;
		check(tree_payload::make_udata(su) == tree_payload::make_string(""), "non-null empty string equals empty");
	}
	{
		// wstring
		std::wstring src = L"wide";
		Udata wu;
		Udata out;
		tree_payload p;

		wu.type = UdataType::std_wstring_sws;
		wu.data.sws = &src;
		p = tree_payload::make_udata(wu);
		src = L"X";
		check(p == tree_payload::make_wstring(L"wide"), "udata wstring deep copy/equal");
		check(p.hash() == tree_payload::make_wstring(L"wide").hash(), "udata wstring hash");
		check(p.get_udata(out) && out.type == UdataType::std_wstring_sws && out.data.sws != nullptr &&
			*out.data.sws == L"wide", "udata wstring roundtrip");
		wu.data.sws = nullptr;
		check(tree_payload::make_udata(wu) < tree_payload::make_wstring(L""), "null wstring sorts first");
	}
	{
		// buffer
		char raw[3] = { 'a', '\0', 'b' };
		Udata bu;
		Udata out;
		tree_payload p;

		bu.type = UdataType::buffer;
		bu.data.buffer.start = raw;
		bu.data.buffer.end = raw + 3;
		bu.len = 3;
		p = tree_payload::make_udata(bu);
		raw[0] = 'Z';
		check(p == tree_payload::make_bytes(std::string("a\0b", 3)), "udata buffer deep copy/equal");
		check(p.hash() == tree_payload::make_bytes(std::string("a\0b", 3)).hash(), "udata buffer hash");
		check(p.get_udata(out) && out.type == UdataType::buffer && out.data.buffer.start != nullptr &&
			(out.data.buffer.end != nullptr) && (size_t)((const char *)out.data.buffer.end - (const char *)out.data.buffer.start) == 3 &&
			out.data.buffer.start != (void *)raw, "udata buffer roundtrip copy");
		bu.data.buffer.start = nullptr;
		bu.data.buffer.end = nullptr;
		check(tree_payload::make_udata(bu) < tree_payload::make_bytes(""), "null buffer sorts first");
		check(tree_payload::make_udata(bu) != tree_payload::make_bytes(""), "null buffer != empty bytes");
		bu.data.buffer.start = raw + 2;
		bu.data.buffer.end = raw;
		check(tree_payload::make_udata(bu).format() == "udata.buffer(null)", "malformed buffer -> null");
	}
	{
		// pointer kinds: void*, typed arrays, null, cross-kind pointer equality
		int arr1[3] = { 1, 2, 3 };
		int arr2[3] = { 1, 2, 4 };
		int arr3[2] = { 1, 2 };
		Udata pu;
		Udata out;
		int local = 5;

		pu = Udata();
		pu.type = UdataType::void_p;
		pu.data.p = &local;
		{
			tree_payload p = tree_payload::make_udata(pu);
			Udata vp;
			check(p.kind() == TreePayloadKind::udata && p.type_tag() == "udata.voidp", "udata void_p tag");
			check(p == tree_payload::make_pointer(&local), "udata void_p equals pointer");
			check(p.hash() == tree_payload::make_pointer(&local).hash(), "udata void_p hash");
			check(p.get_udata(vp) && vp.type == UdataType::void_p && vp.data.p == &local, "udata void_p roundtrip");
		}
		pu.data.p = nullptr;
		check(tree_payload::make_udata(pu) == tree_payload::make_pointer(nullptr), "null void_p equals null pointer");
		check(tree_payload::make_udata(pu) < tree_payload::make_pointer(&local), "null pointer sorts first");
		check(tree_payload::make_pointer(&local) < tree_payload::make_object((Object *)&local), "pointer family before object");

		pu = Udata();
		pu.type = UdataType::int_ip;
		pu.data.ip = arr1;
		pu.len = 3;
		{
			tree_payload a = tree_payload::make_udata(pu);
			tree_payload copy = a;
			Udata b = pu;
			Udata c = pu;
			Udata d = pu;
			tree_payload pb;
			tree_payload pc;
			tree_payload pd;

			b.data.ip = arr2;
			c.data.ip = arr1;
			c.len = 2;
			d.data.ip = arr3;
			d.len = 2;
			pb = tree_payload::make_udata(b);
			pc = tree_payload::make_udata(c);
			pd = tree_payload::make_udata(d);
			check(a.kind() == TreePayloadKind::udata && a.type_tag() == "udata.intp", "udata intp tag");
			check(a == copy && a.hash() == copy.hash(), "typed array copy/equal/hash");
			check(a != pb && a < pb, "typed array content compare");
			check(pc < a, "typed array length compare");
			check(pc == pd, "typed array prefix equal length");
			check(a.hash() != pb.hash(), "typed array different hash");
			check(a.format().find("udata.intp(") != std::string::npos &&
				a.format().find("len=3") != std::string::npos, "typed array format");
			arr1[0] = 99;
			check(a == copy && copy.hash() == a.hash(), "typed array borrowed pointer sees source change");
			arr1[0] = 1;
			check(a.get_udata(out) && out.type == UdataType::int_ip && out.data.ip == arr1 && out.len == 3,
				"typed array roundtrip borrowed");
		}
		pu = Udata();
		pu.type = UdataType::char_cp;
		pu.data.cp = (char *)"abc";
		pu.len = 3;
		{
			tree_payload cs = tree_payload::make_udata(pu);
			Udata cu = pu;
			cu.data.cp = (char *)"abd";
			tree_payload cd = tree_payload::make_udata(cu);
			check(cs != cd && cs < cd, "char array compare");
			cu.data.cp = nullptr;
			check(tree_payload::make_udata(cu) < cs, "null char array sorts first");
		}
		pu = Udata();
		pu.type = UdataType::double_dp;
		pu.data.dp = nullptr;
		pu.len = 0;
		{
			double vals[2] = { 1.0, 2.0 };
			Udata dv;
			tree_payload pn = tree_payload::make_udata(pu);
			tree_payload pv;

			dv = Udata();
			dv.type = UdataType::double_dp;
			dv.data.dp = vals;
			dv.len = 2;
			pv = tree_payload::make_udata(dv);
			check(pn < pv && pv == tree_payload::make_udata(dv), "double array null/content");
		}
		pu = Udata();
		pu.type = (UdataType)999;
		check(tree_payload::make_udata(pu).is_none(), "invalid Udata type -> none");
	}
	{
		// native -> Udata kinds and get_udata roundtrips
		Udata u;
		tree_payload p = tree_payload::make_string("abc");

		check(p.get_udata(u) && u.type == UdataType::std_string_ss && u.data.ss == &p.string_value() &&
			*u.data.ss == "abc", "native string Udata view");
	}
}

static void test_lifecycle_and_order()
{
	{
		tree_payload a = tree_payload::make_string("x");
		tree_payload b;

		b = a;
		check(b == a, "assignment");
		b = b;
		check(b == a, "self assignment");
		a.clear();
		check(a.is_none() && b == tree_payload::make_string("x"), "copy independent after clear");
		a = tree_payload::make_int(5);
		b = std::move(a);
		check(a.is_none() && b == tree_payload::make_int(5), "move assignment");
		{
			tree_payload c = b;
			c.swap(b);
			check(c == tree_payload::make_int(5) && b == tree_payload::make_int(5), "swap equal values");
		}
		{
			tree_payload x = tree_payload::make_string("left");
			tree_payload y = tree_payload::make_int(9);
			x.swap(y);
			check(x == tree_payload::make_int(9) && y == tree_payload::make_string("left"), "swap mixed kinds");
		}
	}
	{
		// canonical total order: antisymmetry, transitivity, hash consistency
		tree_payload values[24];
		size_t n = 0;
		Udata su;
		std::string sv = "s";
		Udata eu;
		Udata bu;
		char raw[1] = { 'x' };

		values[n++] = tree_payload::make_none();
		values[n++] = tree_payload::make_bool(false);
		values[n++] = tree_payload::make_int(-1);
		values[n++] = tree_payload::make_int(0);
		values[n++] = tree_payload::make_uint(1);
		values[n++] = tree_payload::make_real(1.0);
		values[n++] = tree_payload::make_real(1.5);
		values[n++] = tree_payload::make_string("");
		values[n++] = tree_payload::make_string("a");
		values[n++] = tree_payload::make_bytes("a");
		values[n++] = tree_payload::make_wstring(L"a");
		values[n++] = tree_payload::make_pointer((void *)&values[0]);
		values[n++] = tree_payload::make_object((Object *)&sv);
		su = Udata();
		su.type = UdataType::std_string_ss;
		su.data.ss = &sv;
		values[n++] = tree_payload::make_udata(su);
		eu = Udata();
		eu.type = UdataType::std_string_ss;
		eu.data.ss = nullptr;
		values[n++] = tree_payload::make_udata(eu);
		bu = Udata();
		bu.type = UdataType::buffer;
		bu.data.buffer.start = raw;
		bu.data.buffer.end = raw + 1;
		values[n++] = tree_payload::make_udata(bu);
		check(n <= 24, "order vector capacity");

		{
			size_t i;
			size_t j;
			bool ok = true;

			for (i = 0; i < n; ++i)
			{
				for (j = 0; j < n; ++j)
				{
					int c = values[i].compare(values[j]);

					if ((c == 0) != (values[i] == values[j])) ok = false;
					if (c != -values[j].compare(values[i])) ok = false;
					if (values[i].compare(values[j]) == 0 && values[i].hash() != values[j].hash()) ok = false;
				}
			}
			check(ok, "order antisymmetry/equality/hash consistency");
			ok = true;
			for (i = 0; i < n && ok; ++i)
			{
				for (j = 0; j < n && ok; ++j)
				{
					size_t k;
					for (k = 0; k < n; ++k)
					{
						if (values[i] <= values[j] && values[j] <= values[k] && values[i] > values[k])
						{
							ok = false;
							break;
						}
					}
				}
			}
			check(ok, "order transitivity");
		}
		check(tree_payload::make_none() < tree_payload::make_int(-100), "none before numeric");
		check(tree_payload::make_real(2.0) < tree_payload::make_string(""), "numeric before string");
		check(tree_payload::make_string("") < tree_payload::make_wstring(L""), "string before wstring");
		check(tree_payload::make_wstring(L"") < tree_payload::make_bytes(""), "wstring before bytes");
	}
	{
		// self views and hash helpers
		tree_payload s = tree_payload::make_string("abc");
		const tree_payload &r = self(s);

		check(r.string_value() == "abc", "const ref view");
		check(tree_payload::hash_bytes("abc", 3) == tree_payload::hash_bytes("abc", 3), "hash_bytes stable");
		check(tree_payload::hash_bytes("abc", 3) != tree_payload::hash_bytes("abd", 3), "hash_bytes differs");
		check(tree_payload::hash_bytes(nullptr, 0) == tree_payload::hash_bytes("", 0), "hash empty");
		check(tree_payload::hash_combine(1, 2) != tree_payload::hash_combine(2, 1), "hash_combine order");
	}
	{
		// Object payload basics
		Object obj;
		tree_payload p = tree_payload::make_object(&obj);
		tree_payload q = tree_payload::make_object(&obj);

		check(p.kind() == TreePayloadKind::object && p.object() == &obj, "object payload");
		check(p == q && p.hash() == q.hash(), "object equality/hash");
		check(p != tree_payload::make_object(nullptr), "object null inequality");
		check(tree_payload::make_object(nullptr) < p, "null object sorts first");
		check(p.format().find("object(") == 0, "object format");
		check(p.udata_view() == nullptr && p.custom_data() == nullptr, "object other views");
	}
}


static void test_node_payload()
{
	{
		tree_node n;
		tree_node legacy(7, "legacy", 3, -4);
		Udata out;

		check(!n.has_payload() && n.get_payload().is_none(), "node default payload none");
		check(n.user_data() == nullptr && n.object_data() == nullptr, "node default data views");
		check(legacy.value == 7 && legacy.label == "legacy" && legacy.type == 3 && legacy.property == -4,
			"node legacy constructor");
		check(!legacy.has_payload(), "legacy node payload none");
		check(legacy.get_udata(out) && out.type == UdataType::none, "node none get_udata");

		check(n.set_payload(tree_payload::make_string("abc")), "node set_payload string");
		check(n.has_payload() && n.payload.kind() == TreePayloadKind::string &&
			n.payload.string_value() == "abc", "node payload string value");
		check(n.get_payload().equal(tree_payload::make_string("abc")), "node get_payload");
		check(n.user_data() == (void *)n.payload.string_value().data(), "node string address view");
		{
			tree_payload moved = tree_payload::make_string("moved");

			check(n.set_payload(std::move(moved)) && moved.is_none(), "node move payload");
			check(n.payload == tree_payload::make_string("moved"), "node moved payload value");
		}
		{
			int local = 9;

			check(n.set_user_data(&local), "node set_user_data borrowed pointer");
			check(n.payload.kind() == TreePayloadKind::pointer && n.user_data() == &local, "node borrowed pointer view");
			check(!n.set_user_data(&local, nullptr, 0, true), "node owned raw pointer rejected");
			check(n.payload == tree_payload::make_pointer(&local), "rejected set_user_data keeps previous payload");
		}
		{
			Udata u;
			std::string src = "udata-node";
			Udata buffer;
			char raw[3] = { 'a', 'b', 'c' };

			u = Udata();
			u.type = UdataType::int_i;
			u.data.i = -9;
			check(n.set_udata(u) && n.payload.kind() == TreePayloadKind::udata &&
				n.payload == tree_payload::make_int(-9), "node set_udata int");
			check(n.get_udata(out) && out.type == UdataType::int_i && out.data.i == -9, "node get_udata int");
			check(n.user_data() == nullptr, "node numeric user_data null");

			u = Udata();
			u.type = UdataType::std_string_ss;
			u.data.ss = &src;
			u.len = 11;
			check(n.set_udata(u), "node set_udata string");
			src = "changed";
			check(n.payload == tree_payload::make_string("udata-node"), "node Udata string deep copy");
			check(n.user_data() == (void *)n.payload.udata_view()->data.ss, "node Udata string address view");
			check(n.get_udata(out) && out.type == UdataType::std_string_ss &&
				out.data.ss != nullptr && *out.data.ss == "udata-node", "node Udata string roundtrip");

			buffer = Udata();
			buffer.type = UdataType::buffer;
			buffer.data.buffer.start = raw;
			buffer.data.buffer.end = raw + 3;
			buffer.len = 3;
			check(n.set_udata(buffer), "node set_udata buffer");
			raw[0] = 'Z';
			check(n.payload == tree_payload::make_bytes("abc"), "node Udata buffer deep copy");
			check(n.get_udata(out) && out.type == UdataType::buffer &&
				(size_t)((const char *)out.data.buffer.end - (const char *)out.data.buffer.start) == 3,
				"node Udata buffer roundtrip");

			u = Udata();
			u.type = (UdataType)999;
			check(!n.set_udata(u) && !n.has_payload(), "node invalid Udata clears payload");
		}
		{
			Object obj;

			check(n.set_object_data(&obj) && n.object_data() == &obj &&
				n.payload.kind() == TreePayloadKind::object, "node object payload");
			check(n.user_data() == (void *)&obj, "node object address view");
		}
		{
			Point pt;

			pt.x = 3;
			pt.y = 4;
			check(n.set_user_data(&pt, &point_ops, sizeof(Point), false), "node borrowed custom");
			check(n.payload.kind() == TreePayloadKind::custom && n.payload.custom_data() == &pt &&
				n.user_data() == (void *)&pt, "node custom views");
			check(n.payload == tree_payload::make_custom(&pt, sizeof(Point), &point_ops, false),
				"node custom equality");
			check(n.get_udata(out) && out.type == UdataType::void_p && out.data.p == &pt, "node custom Udata view");
		}
		{
			Point *hp = new Point();
			Point *bad = new Point();

			hp->x = 8;
			hp->y = 9;
			bad->x = 0;
			bad->y = 0;
			check(n.set_user_data(hp, &point_ops, sizeof(Point), true), "node owned custom");
			check(n.payload.is_owned() && n.payload.custom_data() == hp, "node owned custom stored");
			check(!n.set_user_data(bad, &point_no_clone_ops, sizeof(Point), true),
				"node owned custom without clone rejected");
			delete bad;
			g_point_destroy_calls = 0;
			n.clear_payload();
			check(!n.has_payload() && g_point_destroy_calls == 1 && !n.payload.is_owned(), "node clear destroys owned custom");
		}
	}
	{
		// payload constructors, node copy and destructor lifecycle
		tree_payload p = tree_payload::make_string("ctor");
		tree_node a(p);
		tree_node b(p, "lab", 2, -3);
		tree_node c(tree_payload::make_int(5), "lab2");
		Point *hp = new Point();
		tree_node owner;
		int clones;
		int destroys;

		check(a.payload == p && a.value == 0 && a.label.empty() && a.type == 0 && a.property == 0,
			"node payload ctor default");
		check(b.payload == p && b.label == "lab" && b.type == 2 && b.property == -3, "node payload ctor typed");
		check(c.payload == tree_payload::make_int(5) && c.label == "lab2", "node payload int ctor");
		{
			tree_payload rv = tree_payload::make_string("rvalue");
			tree_node rnode(std::move(rv), "rv");

			check(rv.is_none() && rnode.payload == tree_payload::make_string("rvalue") &&
				rnode.label == "rv", "node payload rvalue ctor moves");
		}
		hp->x = 1;
		hp->y = 2;
		check(owner.set_user_data(hp, &point_ops, sizeof(Point), true), "node owner setup");
		clones = g_point_clone_calls;
		destroys = g_point_destroy_calls;
		{
			tree_node copy = owner;

			check(copy.payload == owner.payload && copy.payload.custom_data() != hp, "node copy deep-clones payload");
			check(g_point_clone_calls == clones + 1, "node copy clone count");
		}
		check(g_point_destroy_calls == destroys + 1, "node copy destruction count");
		owner.clear_payload();
		check(g_point_destroy_calls == destroys + 2, "node owner destruction count");
		{
			tree_node *heap = new tree_node();

			heap->set_user_data(new Point(), &point_ops, sizeof(Point), true);
			delete heap;
			check(g_point_destroy_calls == destroys + 3, "node destructor destroys owned payload");
		}
	}
	{
		// Ctree constructors / clone / clear / external nodes
		Ctree c;
		tree_node *r;
		tree_node *ch;
		tree_node *custom_root;
		tree_node *legacy_root;
		Point *hp = new Point();
		Udata bu;
		char raw[4] = { 'x', 'y', 'z', 'w' };

		hp->x = 11;
		hp->y = 22;
		{
			tree_payload rv = tree_payload::make_string("root");

			r = c.new_root(std::move(rv), "R");
			check(rv.is_none(), "Ctree new_root payload rvalue moves");
		}
		check(r != nullptr && r->payload == tree_payload::make_string("root") &&
			r->label == "R" && c.root_count() == 1 && c.owned_nodes.size() == 1, "Ctree new_root payload");
		{
			tree_payload rv = tree_payload::make_bytes("child-bytes");

			ch = c.new_child(r, std::move(rv), "C");
			check(rv.is_none(), "Ctree new_child payload rvalue moves");
		}
		check(ch != nullptr && ch->payload == tree_payload::make_bytes("child-bytes") &&
			ch->parent == r && r->children().size() == 1 && c.owned_nodes.size() == 2, "Ctree new_child payload");
		custom_root = c.new_node(0, "custom");
		custom_root->set_payload(tree_payload::make_custom(hp, sizeof(Point), &point_ops, true));
		c.add_root(custom_root);
		check(custom_root->payload.is_owned() && custom_root->payload.custom_data() == hp, "Ctree owned custom node");
		legacy_root = c.new_root(77, "legacy");
		legacy_root->type = 5;
		legacy_root->property = -6;
		legacy_root->data.data.ll = 123;
		check(legacy_root->value == 77 && legacy_root->payload.is_none() && c.root_count() == 3,
			"Ctree legacy root alongside payloads");
		bu = Udata();
		bu.type = UdataType::buffer;
		bu.data.buffer.start = raw;
		bu.data.buffer.end = raw + 4;
		bu.len = 4;
		ch->set_udata(bu);
		raw[0] = 'Q';

		g_point_clone_calls = 0;
		g_point_destroy_calls = 0;
		{
			Ctree copy = c;

			check(copy.root_count() == 3 && copy.owned_nodes.size() == 4, "Ctree copy structure");
			check(copy.root(0) != r && copy.root(0)->payload == tree_payload::make_string("root") &&
				copy.root(0)->label == "R", "Ctree copy root payload");
			check(copy.root(0)->child(0) != nullptr &&
				copy.root(0)->child(0)->payload == tree_payload::make_bytes("xyzw"),
				"Ctree copy Udata buffer payload deep copy");
			check(copy.root(1) != nullptr && copy.root(1)->payload.is_owned() &&
				copy.root(1)->payload.custom_data() != hp &&
				copy.root(1)->payload == custom_root->payload, "Ctree copy owned custom deep clone");
			check(g_point_clone_calls == 1, "Ctree clone custom count");
			check(copy.root(2) != nullptr && copy.root(2)->value == 77 && copy.root(2)->label == "legacy" &&
				copy.root(2)->type == 5 && copy.root(2)->property == -6 &&
				copy.root(2)->data.data.ll == 123 && copy.root(2)->payload.is_none(),
				"Ctree copy legacy fields + data");
			c.root(0)->set_payload(tree_payload::make_string("changed"));
			check(copy.root(0)->payload == tree_payload::make_string("root"), "Ctree copy payload independent");
			{
				Udata out;
				tree_payload big = tree_payload::make_bytes(std::string(4, 'A'));

				check(copy.root(0)->child(0)->get_udata(out) && out.type == UdataType::buffer &&
					(size_t)((const char *)out.data.buffer.end - (const char *)out.data.buffer.start) == 4,
					"Ctree copy Udata get_udata");
				check(big.bytes_value() == std::string(4, 'A'), "unused bytes sanity");
			}
			{
				Udata out;
				check(copy.root(1)->get_udata(out) && out.type == UdataType::void_p &&
					out.data.p == copy.root(1)->payload.custom_data(), "Ctree copy custom Udata view");
			}
			copy.clear();
			check(g_point_destroy_calls == 1 && copy.owned_nodes.empty() && copy.root_count() == 0,
				"Ctree copy clear destroys cloned custom");
		}
		c.remove_root(custom_root, true);
		check(g_point_destroy_calls == 2 && c.owned_nodes.size() == 3, "Ctree remove_root destroys payload");
		{
			tree_node external(tree_payload::make_string("external"), "E");

			c.add_root(&external);
			check(c.root_count() == 3, "Ctree external payload root added");
			c.clear();
			check(external.has_payload() && external.payload == tree_payload::make_string("external"),
				"external node payload survives Ctree clear");
		}
		check(g_point_destroy_calls == 2 && c.owned_nodes.empty() && c.root_count() == 0,
			"Ctree clear leaves external payload and destroys owned");
	}
	{
		// clone failure yields an empty payload on the copy, original intact
		Ctree c;
		tree_node *r;
		Point *hp = new Point();

		hp->x = 4;
		hp->y = 5;
		r = c.new_root(0, "cf");
		r->set_payload(tree_payload::make_custom(hp, sizeof(Point), &point_ops, true));
		g_point_clone_fail = true;
		g_point_destroy_calls = 0;
		{
			Ctree copy = c;

			check(copy.root_count() == 1 && copy.root(0)->payload.is_none(), "Ctree clone failure -> empty payload");
			check(copy.root(0)->label == "cf", "Ctree clone keeps legacy fields on payload clone failure");
		}
		g_point_clone_fail = false;
		check(g_point_destroy_calls == 0 && r->payload.is_owned() && r->payload.custom_data() == hp,
			"original survives clone failure");
		c.clear();
		check(g_point_destroy_calls == 1, "original custom destroyed after clone failure test");
	}
}


static bool codec_roundtrip(const tree_payload &p, const tree_payload_registry *reg, const char *name)
{
	std::string tag;
	std::string text;
	std::string err;
	tree_payload out;

	if (!tree_payload_codec::encode(p, tag, text, &err))
	{
		std::printf("FAIL: %s encode: %s\n", name, err.c_str());
		++g_fail;
		return false;
	}
	if (tag != p.type_tag())
	{
		std::printf("FAIL: %s tag mismatch %s vs %s\n", name, tag.c_str(), p.type_tag().c_str());
		++g_fail;
		return false;
	}
	if (!tree_payload_codec::decode(tag, text, out, reg, &err))
	{
		std::printf("FAIL: %s decode: %s\n", name, err.c_str());
		++g_fail;
		return false;
	}
	if (!(out == p) || out.hash() != p.hash() || out.type_tag() != p.type_tag())
	{
		std::printf("FAIL: %s roundtrip mismatch: %s vs %s\n", name, out.format().c_str(), p.format().c_str());
		++g_fail;
		return false;
	}
	++g_pass;
	return true;
}

static void test_payload_codec()
{
	tree_payload_registry reg;
	std::string tag;
	std::string text;
	std::string err;
	tree_payload out;

	check(reg.add(&point_ops), "codec registry add point");
	check(reg.add(&point_no_clone_ops), "codec registry add point no clone");
	check(reg.add(&point_no_text_ops), "codec registry add point no text");

	// native values
	codec_roundtrip(tree_payload::make_none(), nullptr, "codec none");
	codec_roundtrip(tree_payload::make_bool(false), nullptr, "codec bool false");
	codec_roundtrip(tree_payload::make_bool(true), nullptr, "codec bool true");
	codec_roundtrip(tree_payload::make_int(0), nullptr, "codec int 0");
	codec_roundtrip(tree_payload::make_int(-1), nullptr, "codec int -1");
	codec_roundtrip(tree_payload::make_int(LLONG_MIN), nullptr, "codec int min");
	codec_roundtrip(tree_payload::make_int(LLONG_MAX), nullptr, "codec int max");
	codec_roundtrip(tree_payload::make_uint(ULLONG_MAX), nullptr, "codec uint max");
	codec_roundtrip(tree_payload::make_real(1.5), nullptr, "codec real 1.5");
	codec_roundtrip(tree_payload::make_real(-0.0), nullptr, "codec real -0");
	codec_roundtrip(tree_payload::make_real(HUGE_VAL), nullptr, "codec real inf");
	codec_roundtrip(tree_payload::make_real(-HUGE_VAL), nullptr, "codec real -inf");
	codec_roundtrip(tree_payload::make_real(std::nan("")), nullptr, "codec real nan");
	codec_roundtrip(tree_payload::make_string(""), nullptr, "codec string empty");
	codec_roundtrip(tree_payload::make_string(std::string("a\0b\n", 4)), nullptr, "codec string binary");
	codec_roundtrip(tree_payload::make_bytes(""), nullptr, "codec bytes empty");
	codec_roundtrip(tree_payload::make_bytes(std::string("\xff\0\x01", 3)), nullptr, "codec bytes binary");
	check(tree_payload_codec::encode(tree_payload::make_string(""), tag, text) && tag == "string" && text == "-",
		"codec string empty token");
	check(tree_payload_codec::encode(tree_payload::make_bytes(std::string("ab", 2)), tag, text) &&
		tag == "bytes" && text == "6162", "codec bytes hex token");
	check(tree_payload_codec::encode(tree_payload::make_int(-5), tag, text) && tag == "i64" && text == "-5",
		"codec int token");
	check(tree_payload_codec::encode(tree_payload::make_real(1.0), tag, text) && tag == "f64" && text.size() == 16,
		"codec real token length");
	check(tree_payload_codec::encode(tree_payload::make_none(), tag, text) && tag == "none" && text == "-",
		"codec none token");

	// custom payloads require to_text/from_text/clone/destroy + registry
	{
		Point p;
		tree_payload cp;
		tree_payload cyc;

		p.x = -7;
		p.y = 42;
		cp = tree_payload::make_custom(&p, sizeof(Point), &point_ops, false);
		check(tree_payload_codec::encode(cp, tag, text) && tag == "custom.point" && text == "2d372c3432",
			"codec custom text hex");
		check(tree_payload_codec::decode(tag, text, cyc, &reg, &err) && cyc.kind() == TreePayloadKind::custom &&
			cyc.is_owned() && cyc.custom_size() == sizeof(Point) &&
			((const Point *)cyc.custom_data())->x == -7 &&
			((const Point *)cyc.custom_data())->y == 42, "codec custom decode");
		check(!tree_payload_codec::decode(tag, text, cyc, nullptr, &err), "codec custom needs registry");
		check(tree_payload_codec::decode(tag, text, cyc, nullptr, &err) == false && err.find("registry") != std::string::npos,
			"codec custom registry error message");
		check(!tree_payload_codec::decode("custom.missing", text, cyc, &reg, &err), "codec custom unknown tag");
		check(!tree_payload_codec::decode("custom.point_noclone", "312c32", cyc, &reg, &err),
			"codec custom lacks clone rejected");
		check(!tree_payload_codec::decode("custom.point_notext", "312c32", cyc, &reg, &err),
			"codec custom lacks from_text rejected");
		check(!tree_payload_codec::decode("custom.", "312c32", cyc, &reg, &err), "codec empty custom tag");
		check(!tree_payload_codec::decode("custom.bad:tag", "312c32", cyc, &reg, &err),
			"codec invalid custom tag");
		check(!tree_payload_codec::decode("custom.point", "zz", cyc, &reg, &err), "codec custom bad hex");
		{
			tree_payload broken = tree_payload::make_custom(&p, sizeof(Point), &point_no_text_ops, false);

			check(!tree_payload_codec::encode(broken, tag, text, &err), "codec custom without to_text rejected");
			check(err.find("to_text") != std::string::npos, "codec missing to_text message");
		}
	}
	// Udata bridge roundtrips: every serializable scalar type + len
	{
		Udata u;
		tree_payload p;

		u = Udata(); u.type = UdataType::bool_b; u.data.b = true; u.len = 3;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata bool");
		u = Udata(); u.type = UdataType::char_c; u.data.c = (char)-5;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata char");
		u = Udata(); u.type = UdataType::unsigned_char_uc; u.data.uc = 250;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata uchar");
		u = Udata(); u.type = UdataType::wchart_wc; u.data.wc = (wchar_t)0x4e2d;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata wchar");
		u = Udata(); u.type = UdataType::short_s; u.data.s = (short)-32000;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata short");
		u = Udata(); u.type = UdataType::unsigned_short_us; u.data.us = 65000;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata ushort");
		u = Udata(); u.type = UdataType::int_i; u.data.i = -123456789;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata int");
		u = Udata(); u.type = UdataType::unsigned_int_ui; u.data.ui = 4000000000U;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata uint");
		u = Udata(); u.type = UdataType::long_l; u.data.l = -42L;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata long");
		u = Udata(); u.type = UdataType::unsigned_long_ul; u.data.ul = 123UL;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata ulong");
		u = Udata(); u.type = UdataType::long_long_ll; u.data.ll = LLONG_MIN;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata llong");
		u = Udata(); u.type = UdataType::unsigned_long_long_ull; u.data.ull = ULLONG_MAX;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata ullong");
		u = Udata(); u.type = UdataType::float_f; u.data.f = 1.5f;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata float");
		u = Udata(); u.type = UdataType::double_d; u.data.d = -2.25;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata double");
		u = Udata(); u.type = UdataType::std_string_ss; u.data.ss = nullptr; u.len = 4;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata string null");
		{
			std::string es;
			Udata eu;

			eu = Udata(); eu.type = UdataType::std_string_ss; eu.data.ss = &es; eu.len = 5;
			codec_roundtrip(tree_payload::make_udata(eu), nullptr, "codec udata string empty");
		}
		{
			std::string s("line\nhas space", 15);
			Udata su;

			su = Udata(); su.type = UdataType::std_string_ss; su.data.ss = &s; su.len = 99;
			codec_roundtrip(tree_payload::make_udata(su), nullptr, "codec udata string content");
		}
		u = Udata(); u.type = UdataType::buffer; u.data.buffer.start = nullptr; u.data.buffer.end = nullptr; u.len = 2;
		codec_roundtrip(tree_payload::make_udata(u), nullptr, "codec udata buffer null");
		{
			char b[1] = { 'x' };
			Udata bu;

			bu = Udata(); bu.type = UdataType::buffer; bu.data.buffer.start = b; bu.data.buffer.end = b + 1; bu.len = 7;
			codec_roundtrip(tree_payload::make_udata(bu), nullptr, "codec udata buffer content");
		}
		{
			char b[2] = { 'a', 'b' };
			Udata bu;
			const Udata *view;

			bu = Udata(); bu.type = UdataType::buffer; bu.data.buffer.start = b; bu.data.buffer.end = b; bu.len = 0;
			p = tree_payload::make_udata(bu);
			codec_roundtrip(p, nullptr, "codec udata buffer empty");
			(void)view;
		}
	}
	// serialization tags for Udata tokens
	{
		Udata u;
		tree_payload p;

		u = Udata(); u.type = UdataType::int_i; u.data.i = 9; u.len = 2;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text) && tag == "udata.int" && text == "2:9",
			"codec udata int token");
		u = Udata(); u.type = UdataType::std_string_ss; u.data.ss = nullptr; u.len = 3;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text) && tag == "udata.string" && text == "3:-",
			"codec udata null string token");
		u = Udata(); u.type = UdataType::buffer; u.data.buffer.start = nullptr; u.data.buffer.end = nullptr; u.len = 1;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text) && tag == "udata.buffer" && text == "1:-",
			"codec udata null buffer token");
	}
	// runtime-only payloads are rejected
	{
		Object obj;
		int local = 0;
		Udata u;
		std::wstring ws = L"wide";

		check(!tree_payload_codec::encode(tree_payload::make_wstring(L"w"), tag, text, &err) &&
			tag.empty() && text.empty(), "codec wstring rejected");
		check(!tree_payload_codec::encode(tree_payload::make_pointer(&local), tag, text, &err),
			"codec pointer rejected");
		check(!tree_payload_codec::encode(tree_payload::make_object(&obj), tag, text, &err),
			"codec object rejected");
		u = Udata(); u.type = UdataType::std_wstring_sws; u.data.sws = &ws;
		check(!tree_payload_codec::encode(tree_payload::make_udata(u), tag, text, &err),
			"codec udata wstring rejected");
		u = Udata(); u.type = UdataType::void_p; u.data.p = &local;
		check(!tree_payload_codec::encode(tree_payload::make_udata(u), tag, text, &err),
			"codec udata void_p rejected");
		u = Udata(); u.type = UdataType::int_ip; u.data.ip = &local; u.len = 1;
		check(!tree_payload_codec::encode(tree_payload::make_udata(u), tag, text, &err),
			"codec udata int array rejected");
		check(!tree_payload_codec::decode("udata.voidp", "1:0x1", out, nullptr, &err),
			"codec decode udata void_p rejected");
		check(!tree_payload_codec::decode("udata.wstring", "1:-", out, nullptr, &err),
			"codec decode udata wstring rejected");
		check(!tree_payload_codec::decode("wstring", "-", out, nullptr, &err), "codec decode wstring rejected");
		check(!tree_payload_codec::decode("ptr", "-", out, nullptr, &err), "codec decode ptr rejected");
		check(!tree_payload_codec::decode("object", "-", out, nullptr, &err), "codec decode object rejected");
	}
	// malformed tokens
	{
		check(!tree_payload_codec::decode("bogus", "-", out, nullptr, &err), "codec unknown tag");
		check(!tree_payload_codec::decode("none", "x", out, nullptr, &err), "codec none bad text");
		check(!tree_payload_codec::decode("bool", "2", out, nullptr, &err), "codec bad bool");
		check(!tree_payload_codec::decode("i64", "+1", out, nullptr, &err), "codec i64 plus rejected");
		check(!tree_payload_codec::decode("i64", "9223372036854775808", out, nullptr, &err), "codec i64 overflow");
		check(!tree_payload_codec::decode("u64", "-1", out, nullptr, &err), "codec u64 negative");
		check(!tree_payload_codec::decode("u64", "18446744073709551616", out, nullptr, &err), "codec u64 overflow");
		check(!tree_payload_codec::decode("f64", "0", out, nullptr, &err), "codec f64 short");
		check(!tree_payload_codec::decode("f64", "zzzzzzzzzzzzzzzz", out, nullptr, &err), "codec f64 nonhex");
		check(!tree_payload_codec::decode("string", "abc", out, nullptr, &err), "codec odd hex");
		check(!tree_payload_codec::decode("string", "zz", out, nullptr, &err), "codec bad hex");
		check(!tree_payload_codec::decode("string", ".", out, nullptr, &err), "codec native string dot rejected");
		check(!tree_payload_codec::decode("string", "61 62", out, nullptr, &err), "codec space rejected");
		check(!tree_payload_codec::decode("i64", "", out, nullptr, &err), "codec empty text rejected");
		check(!tree_payload_codec::decode("bad tag", "-", out, nullptr, &err), "codec bad tag chars");
		check(!tree_payload_codec::decode("udata.int", "9", out, nullptr, &err), "codec udata missing len");
		check(!tree_payload_codec::decode("udata.int", "x:9", out, nullptr, &err), "codec udata bad len");
		check(!tree_payload_codec::decode("udata.int", "1:999999999999999999999", out, nullptr, &err),
			"codec udata int overflow");
		check(!tree_payload_codec::decode("udata.bool", "1:2", out, nullptr, &err), "codec udata bool range");
		check(!tree_payload_codec::decode("udata.uchar", "1:256", out, nullptr, &err), "codec udata uchar range");
		check(!tree_payload_codec::decode("udata.char", "1:200", out, nullptr, &err), "codec udata char range");
		check(!tree_payload_codec::decode("udata.short", "1:40000", out, nullptr, &err), "codec udata short range");
		check(!tree_payload_codec::decode("udata.int", "1:1 x", out, nullptr, &err), "codec udata trailing junk");
		check(!tree_payload_codec::decode("udata.int", "1000001:1", out, nullptr, &err), "codec udata len limit");
		check(!tree_payload_codec::decode("udata.string", "1:zz", out, nullptr, &err), "codec udata string bad hex");
		check(!tree_payload_codec::decode("udata.buffer", "1:zz", out, nullptr, &err), "codec udata buffer bad hex");
		check(!tree_payload_codec::decode("udata.string", "1:616", out, nullptr, &err), "codec udata string odd hex");
		check(!tree_payload_codec::decode("udata.float", "1:0000000", out, nullptr, &err), "codec udata float short");
		check(!tree_payload_codec::decode("udata.double", "1:000000000000000", out, nullptr, &err),
			"codec udata double short");
	}
	// limits
	{
		std::string big(600000, 'a');
		Udata u;

		check(!tree_payload_codec::encode(tree_payload::make_string(big), tag, text, &err) &&
			err.find("large") != std::string::npos, "codec string too large rejected");
		u = Udata(); u.type = UdataType::int_i; u.data.i = 1; u.len = 1000001;
		check(!tree_payload_codec::encode(tree_payload::make_udata(u), tag, text, &err),
			"codec udata len too large rejected");
		check(!tree_payload_codec::decode("udata.int", "1000001:1", out, nullptr, &err),
			"codec udata decode len too large");
		check(!tree_payload_codec::decode("custom." + std::string(200, 'a'), "31", out, &reg, &err),
			"codec custom tag too long");
	}
}



// ---- G12: Udata 32-type conformance + Object* ownership --------------------

static void fill_udata_sample(UdataType type, int variant, Udata &u)
{
	static char c0[3] = { 'a', 'b', 'c' };
	static char c1[3] = { 'a', 'b', 'c' };
	static char c2[3] = { 'a', 'b', 'd' };
	static unsigned char uc0[3] = { 1, 2, 3 };
	static unsigned char uc1[3] = { 1, 2, 3 };
	static unsigned char uc2[3] = { 1, 2, 4 };
	static wchar_t wc0[3] = { L'a', L'b', L'c' };
	static wchar_t wc1[3] = { L'a', L'b', L'c' };
	static wchar_t wc2[3] = { L'a', L'b', L'd' };
	static short s0[3] = { -1, 2, -3 };
	static short s1[3] = { -1, 2, -3 };
	static short s2[3] = { -1, 2, -4 };
	static unsigned short us0[3] = { 1, 2, 3 };
	static unsigned short us1[3] = { 1, 2, 3 };
	static unsigned short us2[3] = { 1, 2, 4 };
	static int i0[3] = { -5, 0, 7 };
	static int i1[3] = { -5, 0, 7 };
	static int i2[3] = { -5, 0, 8 };
	static unsigned int ui0[3] = { 5, 0, 7 };
	static unsigned int ui1[3] = { 5, 0, 7 };
	static unsigned int ui2[3] = { 5, 0, 8 };
	static long l0[3] = { -9, 0, 9 };
	static long l1[3] = { -9, 0, 9 };
	static long l2[3] = { -9, 0, 10 };
	static unsigned long ul0[3] = { 9, 0, 9 };
	static unsigned long ul1[3] = { 9, 0, 9 };
	static unsigned long ul2[3] = { 9, 0, 10 };
	static long long ll0[3] = { -11, 0, 11 };
	static long long ll1[3] = { -11, 0, 11 };
	static long long ll2[3] = { -11, 0, 12 };
	static unsigned long long ull0[3] = { 11, 0, 11 };
	static unsigned long long ull1[3] = { 11, 0, 11 };
	static unsigned long long ull2[3] = { 11, 0, 12 };
	static float f0[3] = { 1.5f, -2.5f, 0.0f };
	static float f1[3] = { 1.5f, -2.5f, 0.0f };
	static float f2[3] = { 1.5f, -2.5f, 1.0f };
	static double d0[3] = { 1.25, -2.75, 0.0 };
	static double d1[3] = { 1.25, -2.75, 0.0 };
	static double d2[3] = { 1.25, -2.75, 1.0 };
	static int anchor0 = 100;
	static int anchor1 = 200;
	static std::string str0("alpha\0beta", 10);
	static std::string str1("alpha\0beta", 10);
	static std::string str2("alpha\0betZ", 10);
	static std::wstring ws0(L"wide");
	static std::wstring ws1(L"wide");
	static std::wstring ws2(L"widf");
	static char buf0[3] = { 'x', 'y', 'z' };
	static char buf1[3] = { 'x', 'y', 'z' };
	static char buf2[3] = { 'x', 'y', 'w' };

	u = Udata();
	u.type = type;
	u.len = 3;
	switch (type)
	{
		case UdataType::none:
			u.len = 0;
			break;
		case UdataType::bool_b:
			u.data.b = (variant == 0 || variant == 1);
			break;
		case UdataType::char_c:
			u.data.c = (variant == 2) ? (char)-7 : (char)-6;
			break;
		case UdataType::unsigned_char_uc:
			u.data.uc = (variant == 2) ? 250 : 249;
			break;
		case UdataType::wchart_wc:
			u.data.wc = (variant == 2) ? (wchar_t)0x4e2e : (wchar_t)0x4e2d;
			break;
		case UdataType::short_s:
			u.data.s = (variant == 2) ? (short)-32001 : (short)-32000;
			break;
		case UdataType::unsigned_short_us:
			u.data.us = (variant == 2) ? 65001 : 65000;
			break;
		case UdataType::int_i:
			u.data.i = (variant == 2) ? -123456790 : -123456789;
			break;
		case UdataType::unsigned_int_ui:
			u.data.ui = (variant == 2) ? 4000000001U : 4000000000U;
			break;
		case UdataType::long_l:
			u.data.l = (variant == 2) ? -42001L : -42000L;
			break;
		case UdataType::unsigned_long_ul:
			u.data.ul = (variant == 2) ? 124UL : 123UL;
			break;
		case UdataType::long_long_ll:
			u.data.ll = (variant == 2) ? (LLONG_MIN + 1) : LLONG_MIN;
			break;
		case UdataType::unsigned_long_long_ull:
			u.data.ull = (variant == 2) ? (ULLONG_MAX - 1) : ULLONG_MAX;
			break;
		case UdataType::float_f:
			u.data.f = (variant == 2) ? 2.5f : 1.5f;
			break;
		case UdataType::double_d:
			u.data.d = (variant == 2) ? -2.25 : -2.5;
			break;
		case UdataType::void_p:
			u.data.p = (variant == 2) ? (void *)&anchor1 : (void *)&anchor0;
			u.len = 3;
			break;
		case UdataType::char_cp:
			u.data.cp = (variant == 2) ? c2 : (variant == 0 ? c0 : c1);
			u.len = 3;
			break;
		case UdataType::unsigned_char_ucp:
			u.data.ucp = (variant == 2) ? uc2 : (variant == 0 ? uc0 : uc1);
			u.len = 3;
			break;
		case UdataType::wchart_wcp:
			u.data.wcp = (variant == 2) ? wc2 : (variant == 0 ? wc0 : wc1);
			u.len = 3;
			break;
		case UdataType::short_sp:
			u.data.sp = (variant == 2) ? s2 : (variant == 0 ? s0 : s1);
			u.len = 3;
			break;
		case UdataType::unsigned_short_usp:
			u.data.usp = (variant == 2) ? us2 : (variant == 0 ? us0 : us1);
			u.len = 3;
			break;
		case UdataType::int_ip:
			u.data.ip = (variant == 2) ? i2 : (variant == 0 ? i0 : i1);
			u.len = 3;
			break;
		case UdataType::unsigned_int_uip:
			u.data.uip = (variant == 2) ? ui2 : (variant == 0 ? ui0 : ui1);
			u.len = 3;
			break;
		case UdataType::long_lp:
			u.data.lp = (variant == 2) ? l2 : (variant == 0 ? l0 : l1);
			u.len = 3;
			break;
		case UdataType::unsigned_long_ulp:
			u.data.ulp = (variant == 2) ? ul2 : (variant == 0 ? ul0 : ul1);
			u.len = 3;
			break;
		case UdataType::long_long_llp:
			u.data.llp = (variant == 2) ? ll2 : (variant == 0 ? ll0 : ll1);
			u.len = 3;
			break;
		case UdataType::unsigned_long_long_ullp:
			u.data.ullp = (variant == 2) ? ull2 : (variant == 0 ? ull0 : ull1);
			u.len = 3;
			break;
		case UdataType::float_fp:
			u.data.fp = (variant == 2) ? f2 : (variant == 0 ? f0 : f1);
			u.len = 3;
			break;
		case UdataType::double_dp:
			u.data.dp = (variant == 2) ? d2 : (variant == 0 ? d0 : d1);
			u.len = 3;
			break;
		case UdataType::std_string_ss:
			u.data.ss = (variant == 2) ? &str2 : (variant == 0 ? &str0 : &str1);
			u.len = 5;
			break;
		case UdataType::std_wstring_sws:
			u.data.sws = (variant == 2) ? &ws2 : (variant == 0 ? &ws0 : &ws1);
			u.len = 5;
			break;
		case UdataType::buffer:
			u.data.buffer.start = (variant == 2) ? buf2 : (variant == 0 ? buf0 : buf1);
			u.data.buffer.end = (char *)u.data.buffer.start + 3;
			u.len = 5;
			break;
	}
}

static void test_udata_conformance()
{
	size_t numeric_count = 0;
	size_t typed_count = 0;
	size_t serial_count = 0;
	bool names_ok = true;
	std::string all_names;

	check(udata_type_count() == 32, "uconf: type count 32");
	check(udata_type_at(0) == UdataType::none &&
		udata_type_at(31) == UdataType::buffer &&
		udata_type_at(32) == UdataType::none &&
		udata_type_at((size_t)-1) == UdataType::none, "uconf: type_at bounds");
	check(!udata_type_valid((UdataType)-1) && !udata_type_valid((UdataType)32) &&
		udata_type_name((UdataType)-1) == std::string("invalid") &&
		udata_type_name((UdataType)32) == std::string("invalid") &&
		udata_type_name((UdataType)0) == std::string("none"), "uconf: invalid enum handling");
	{
		UdataType out = UdataType::none;

		check(!udata_type_from_name(nullptr, out) && !udata_type_from_name("bogus", out) &&
			udata_type_from_name("none", out) && out == UdataType::none, "uconf: from_name invalid");
	}
	for (size_t i = 0; i < udata_type_count(); ++i)
	{
		UdataType t = udata_type_at(i);
		const char *name = udata_type_name(t);
		UdataType back = UdataType::none;
		std::string sep = "|";

		if (name == nullptr || name[0] == '\0' || !udata_type_from_name(name, back) || back != t)
			names_ok = false;
		all_names += sep;
		all_names += name;
		if (udata_type_is_numeric(t)) ++numeric_count;
		if (udata_type_is_typed_pointer(t)) ++typed_count;
		if (udata_type_is_codec_serializable(t)) ++serial_count;
		if (!udata_type_valid(t)) names_ok = false;
	}
	check(names_ok && all_names.find("|int|") != std::string::npos, "uconf: names roundtrip");
	check(numeric_count == 14 && typed_count == 13 && serial_count == 16,
		"uconf: trait counts 14/13/16");
	check(!udata_type_is_numeric(UdataType::std_string_ss) &&
		!udata_type_is_numeric(UdataType::int_ip) &&
		!udata_type_is_typed_pointer(UdataType::void_p) &&
		udata_type_is_typed_pointer(UdataType::double_dp) &&
		!udata_type_is_codec_serializable(UdataType::std_wstring_sws) &&
		!udata_type_is_codec_serializable(UdataType::void_p) &&
		udata_type_is_codec_serializable(UdataType::std_string_ss) &&
		udata_type_is_codec_serializable(UdataType::buffer) &&
		!udata_type_is_codec_serializable(UdataType::none), "uconf: trait spot checks");

	for (size_t i = 0; i < udata_type_count(); ++i)
	{
		UdataType t = udata_type_at(i);
		const char *name = udata_type_name(t);
		Udata u0;
		Udata u1;
		Udata u2;
		Udata out;
		tree_payload p0;
		tree_payload p1;
		tree_payload p2;
		std::string err;
		std::string tag;
		std::string text;
		std::string expect_tag = std::string("udata.") + name;
		bool serial = udata_type_is_codec_serializable(t);

		if (t == UdataType::none)
		{
			Udata un;

			un = Udata();
			un.type = UdataType::none;
			check(tree_payload::make_udata(un).is_none(), "uconf: none payload");
			check(!udata_type_is_codec_serializable(UdataType::none), "uconf: none not serializable");
			continue;
		}
		fill_udata_sample(t, 0, u0);
		fill_udata_sample(t, 1, u1);
		fill_udata_sample(t, 2, u2);
		p0 = tree_payload::make_udata(u0);
		p1 = tree_payload::make_udata(u1);
		p2 = tree_payload::make_udata(u2);
		{
			std::string label = std::string("uconf: ") + name;

			check(p0.kind() == TreePayloadKind::udata && p0.is_udata() &&
				p0.udata_type() == t && p0.udata_len() == u0.len &&
				p0.type_tag() == expect_tag, (label + " type/len/tag").c_str());
			check(p0.format().find(expect_tag + "(") == 0 &&
				p0.format().find("?") == std::string::npos, (label + " format").c_str());
			check(p0.get_udata(out) && out.type == t && out.len == u0.len &&
				tree_payload::make_udata(out) == p0, (label + " get_udata").c_str());
			check(p0 == p1 && p0.hash() == p1.hash() &&
				!(p0 < p1) && !(p1 < p0), (label + " equal/hash variant1").c_str());
			check(!(p0 == p2) && ((p0 < p2) || (p2 < p0)), (label + " changed variant2").c_str());
			{
				tree_payload c = p0;
				tree_payload m;

				check(c == p0 && c.hash() == p0.hash(), (label + " copy").c_str());
				m = c;
				check(m == p0, (label + " copy assign").c_str());
				m = std::move(c);
				check(m == p0, (label + " move assign").c_str());
			}
			if (serial)
			{
				tree_payload dec;

				check(tree_payload_codec::encode(p0, tag, text, &err) &&
					tag == expect_tag && !text.empty(), (label + " codec encode").c_str());
				check(tree_payload_codec::decode(tag, text, dec, nullptr, &err) &&
					dec == p0 && dec.hash() == p0.hash() && dec.udata_type() == t &&
					dec.udata_len() == u0.len, (label + " codec roundtrip").c_str());
			}
			else
			{
				check(!tree_payload_codec::encode(p0, tag, text, &err) &&
					tag.empty() && text.empty() && !err.empty(),
					(label + " runtime-only rejected").c_str());
			}
		}
	}
	// Null variants for string/wstring/buffer/void_p/typed pointers.
	{
		Udata u;
		tree_payload pn;
		tree_payload pe;
		std::string tag;
		std::string text;
		std::string err;

		u = Udata();
		u.type = UdataType::std_string_ss;
		u.data.ss = nullptr;
		u.len = 3;
		pn = tree_payload::make_udata(u);
		{
			static std::string empty_str;

			u.data.ss = &empty_str;
		}
		pe = tree_payload::make_udata(u);
		check(pn.is_udata() && pn.udata_len() == 3 && pn != pe && pn < pe,
			"uconf: null string distinct from empty");
		{
			tree_payload dec;
			Udata out;

			check(tree_payload_codec::encode(pn, tag, text, &err) &&
				tree_payload_codec::decode(tag, text, dec, nullptr, &err) && dec == pn &&
				dec.get_udata(out) && out.data.ss == nullptr && out.len == 3,
				"uconf: null string codec");
		}
		u = Udata();
		u.type = UdataType::std_wstring_sws;
		u.data.sws = nullptr;
		u.len = 2;
		pn = tree_payload::make_udata(u);
		{
			static std::wstring empty_wstr;

			u.data.sws = &empty_wstr;
		}
		pe = tree_payload::make_udata(u);
		check(pn.is_udata() && pn != pe && pn < pe, "uconf: null wstring distinct from empty");
		check(!tree_payload_codec::encode(pn, tag, text, &err), "uconf: null wstring rejected");
		u = Udata();
		u.type = UdataType::buffer;
		u.data.buffer.start = nullptr;
		u.data.buffer.end = nullptr;
		u.len = 4;
		pn = tree_payload::make_udata(u);
		{
			char anchor = 0;

			u.data.buffer.start = &anchor;
			u.data.buffer.end = &anchor;
		}
		pe = tree_payload::make_udata(u);
		check(pn.is_udata() && pn.udata_len() == 4 && pn != pe && pn < pe,
			"uconf: null buffer distinct from empty");
		{
			tree_payload dec;

			check(tree_payload_codec::encode(pn, tag, text, &err) &&
				tree_payload_codec::decode(tag, text, dec, nullptr, &err) && dec == pn,
				"uconf: null buffer codec");
		}
		u = Udata();
		u.type = UdataType::void_p;
		u.data.p = nullptr;
		pn = tree_payload::make_udata(u);
		check(pn.is_udata() && pn.udata_type() == UdataType::void_p &&
			pn.udata_view()->data.p == nullptr && !pn.is_none(), "uconf: null void_p payload");
		u = Udata();
		u.type = UdataType::int_ip;
		u.data.ip = nullptr;
		u.len = 2;
		pn = tree_payload::make_udata(u);
		{
			int arr[2] = { 1, 2 };
			Udata v;

			v = Udata();
			v.type = UdataType::int_ip;
			v.data.ip = arr;
			v.len = 2;
			pe = tree_payload::make_udata(v);
		}
		check(pn.is_udata() && pn != pe && pn < pe && pn.udata_len() == 2,
			"uconf: null pointer array sorts before non-null");
		check(!tree_payload_codec::encode(pn, tag, text, &err), "uconf: null pointer array rejected");
	}
	// malformed buffer range (start > end or one null) becomes null, never deref
	{
		Udata u;
		char b[2] = { 'a', 'b' };
		tree_payload p;

		u = Udata();
		u.type = UdataType::buffer;
		u.data.buffer.start = b + 2;
		u.data.buffer.end = b;
		p = tree_payload::make_udata(u);
		check(p.is_udata() && p.udata_view()->data.buffer.start == nullptr &&
			p.udata_view()->data.buffer.end == nullptr, "uconf: reversed buffer range nulled");
		u.data.buffer.start = nullptr;
		u.data.buffer.end = b;
		p = tree_payload::make_udata(u);
		check(p.is_udata() && p.udata_view()->data.buffer.start == nullptr,
			"uconf: half-null buffer range nulled");
	}
	// invalid enum to make_udata -> none
	{
		Udata u;

		u = Udata();
		u.type = (UdataType)32;
		check(tree_payload::make_udata(u).is_none(), "uconf: invalid enum -> none");
		u.type = (UdataType)-1;
		check(tree_payload::make_udata(u).is_none(), "uconf: negative enum -> none");
	}
}

struct TrackedObject : public Object
{
	static int alive;
	int id;
	explicit TrackedObject(int id_) : id(id_)
	{
		this->name = "tracked";
		++alive;
	}
	~TrackedObject()
	{
		--alive;
	}
};

int TrackedObject::alive = 0;

static void test_object_ownership()
{
	int base_alive = TrackedObject::alive;

	// borrowed object is never deleted; copies stay borrowed
	{
		TrackedObject obj(1);
		tree_payload p = tree_payload::make_object(&obj);
		tree_payload copy = p;
		Udata u;

		check(base_alive + 1 == TrackedObject::alive, "oown: borrowed alive");
		check(p.kind() == TreePayloadKind::object && p.object() == &obj && !p.is_owned(),
			"oown: borrowed payload");
		check(copy.object() == &obj && !copy.is_owned() && copy == p && copy.hash() == p.hash(),
			"oown: borrowed copy");
		check(p.format().find("object(0x") == 0, "oown: borrowed format");
		check(p.get_udata(u) && u.type == UdataType::void_p && u.data.p == &obj,
			"oown: borrowed get_udata");
		p.clear();
		copy.clear();
		check(base_alive + 1 == TrackedObject::alive, "oown: borrowed clear does not delete");
	}
	check(TrackedObject::alive == base_alive, "oown: borrowed scope destroyed");

	// owned object: shared ownership through copies; last copy deletes
	{
		TrackedObject *obj = new TrackedObject(2);
		tree_payload p = tree_payload::make_owned_object(obj);
		tree_payload p2;
		tree_payload p3;

		check(TrackedObject::alive == base_alive + 1, "oown: owned alive");
		check(p.is_owned() && p.object() == obj && ((TrackedObject *)p.object())->id == 2,
			"oown: owned payload");
		check(p.format().find("object(owned,0x") == 0, "oown: owned format");
		p2 = p;
		p3 = p2;
		check(TrackedObject::alive == base_alive + 1 && p2.is_owned() && p3.is_owned() &&
			p2.object() == obj && p3.object() == obj && p2 == p && p3.hash() == p.hash(),
			"oown: shared copies");
		p.clear();
		p2.clear();
		check(TrackedObject::alive == base_alive + 1 && p3.object() == obj,
			"oown: ownership persists until last copy");
		p3.clear();
		check(TrackedObject::alive == base_alive && p3.is_none() && p3.object() == nullptr,
			"oown: last owner deletes");
	}
	// scope destruction and move
	{
		TrackedObject *obj = new TrackedObject(3);
		tree_payload p = tree_payload::make_owned_object(obj);
		tree_payload moved(std::move(p));

		check(p.is_none() && p.object() == nullptr && !p.is_owned(), "oown: move source empty");
		check(moved.is_owned() && moved.object() == obj && TrackedObject::alive == base_alive + 1,
			"oown: move target owns");
		{
			tree_payload shared = moved;

			check(shared.is_owned() && shared.object() == obj, "oown: move then copy shares");
		}
		check(TrackedObject::alive == base_alive + 1, "oown: copy scope keeps object");
		moved.clear();
		check(TrackedObject::alive == base_alive, "oown: moved clear deletes");
	}
	// overload make_object(obj, bool), null objects, compare/hash, codec rejection
	{
		TrackedObject *o1 = new TrackedObject(4);
		TrackedObject *o2 = new TrackedObject(5);
		TrackedObject borrowed(6);
		tree_payload owned = tree_payload::make_object(o1, true);
		tree_payload borrowed2 = tree_payload::make_object(o2, false);
		tree_payload same = tree_payload::make_object(o1, false);
		tree_payload null1 = tree_payload::make_object(nullptr);
		tree_payload null2 = tree_payload::make_owned_object(nullptr);
		std::string tag;
		std::string text;
		std::string err;

		check(owned.is_owned() && owned.object() == o1, "oown: make_object owned overload");
		check(!borrowed2.is_owned() && borrowed2.object() == o2, "oown: make_object borrowed overload");
		check(same.object() == o1 && !same.is_owned() && same == owned && same.hash() == owned.hash(),
			"oown: owned equals borrowed of same object");
		check(null1.kind() == TreePayloadKind::object && null1.object() == nullptr &&
			!null1.is_owned() && null2.object() == nullptr && !null2.is_owned() &&
			null1 == null2, "oown: null object payloads");
		check(tree_payload::make_object(&borrowed) < owned ||
			owned < tree_payload::make_object(&borrowed), "oown: distinct object order");
		check(!tree_payload_codec::encode(owned, tag, text, &err) && tag.empty() &&
			text.empty() && !err.empty(), "oown: owned object codec rejected");
		check(!tree_payload_codec::encode(null1, tag, text, &err), "oown: null object codec rejected");
		borrowed2.clear();
		check(TrackedObject::alive >= base_alive + 3, "oown: borrowed2 clear keeps objects");
		owned.clear();
		check(TrackedObject::alive == base_alive + 2, "oown: owned deleted, borrowed untouched");
		// clean up o2 and borrowed scope
		{
			// o2 was only referenced by borrowed2 (now cleared); delete it explicitly
			delete o2;
		}
	}
	check(TrackedObject::alive == base_alive, "oown: final alive count");
}


int main()
{
	test_none_and_scalars();
	test_strings_bytes_wstring();
	test_custom();
	test_udata();
	test_lifecycle_and_order();
	test_node_payload();
	test_payload_codec();
	test_udata_conformance();
	test_object_ownership();

	std::printf("TREE_PAYLOAD pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
