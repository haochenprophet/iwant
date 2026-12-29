// Deterministic randomized differential / invariant fuzz for generic payloads
// (round G13): payload order/hash/codec, tree-codec v2, tree-db v2, generic
// transforms/iso/map, Udata conformance and lifetime/copy stress.
#include "tree.h"
#include "tree_generic.h"
#include "tree_map.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace n_tree_payload;
using namespace n_tree_generic;

static int g_pass = 0;
static int g_fail = 0;
static unsigned long long g_rng = 0x9E3779B97F4A7C15ULL;

static unsigned long long rng_next()
{
	g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
	return g_rng;
}

static unsigned rnd(unsigned n)
{
	return (n == 0) ? 0 : (unsigned)(rng_next() % (unsigned long long)n);
}

static long long rnd_ll(long long lo, long long hi)
{
	if (hi <= lo) return lo;
	return lo + (long long)(rng_next() % (unsigned long long)(hi - lo + 1));
}

static void check(bool ok, const char *name)
{
	if (ok)
	{
		++g_pass;
	}
	else
	{
		++g_fail;
		if (g_fail <= 25) std::printf("FAIL: %s\n", name);
	}
}

// ---- fuzz custom type with text codec + allocation counters -----------------
struct FuzzPoint
{
	int x;
	int y;
};

static int g_fp_alloc = 0;
static int g_fp_free = 0;

static int fp_compare(const void *a, size_t asize, const void *b, size_t bsize)
{
	const FuzzPoint *pa = (const FuzzPoint *)a;
	const FuzzPoint *pb = (const FuzzPoint *)b;

	if (asize != sizeof(FuzzPoint) || bsize != sizeof(FuzzPoint) || pa == nullptr || pb == nullptr) return 0;
	if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
	if (pa->y != pb->y) return (pa->y < pb->y) ? -1 : 1;
	return 0;
}

static bool fp_equal(const void *a, size_t asize, const void *b, size_t bsize)
{
	return fp_compare(a, asize, b, bsize) == 0;
}

static unsigned long long fp_hash(const void *a, size_t asize)
{
	const FuzzPoint *p = (const FuzzPoint *)a;

	if (asize != sizeof(FuzzPoint) || p == nullptr) return 0;
	return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x,
		(unsigned long long)(unsigned int)p->y);
}

static bool fp_to_text(const void *a, size_t asize, std::string &out)
{
	const FuzzPoint *p = (const FuzzPoint *)a;
	char buf[64];
	int n;

	if (asize != sizeof(FuzzPoint) || p == nullptr) return false;
	n = std::snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
	if (n <= 0) return false;
	out.assign(buf, (size_t)n);
	return true;
}

static bool fp_from_text(const std::string &text, void **out, size_t &out_size)
{
	int x = 0;
	int y = 0;

	if (out == nullptr || std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2) return false;
	{
		FuzzPoint *p = new FuzzPoint();

		p->x = x;
		p->y = y;
		++g_fp_alloc;
		*out = p;
		out_size = sizeof(FuzzPoint);
	}
	return true;
}

static void *fp_clone(const void *a, size_t asize)
{
	const FuzzPoint *p = (const FuzzPoint *)a;
	FuzzPoint *copy;

	if (asize != sizeof(FuzzPoint) || p == nullptr) return nullptr;
	copy = new FuzzPoint();
	copy->x = p->x;
	copy->y = p->y;
	++g_fp_alloc;
	return copy;
}

static void fp_destroy(void *a, size_t asize)
{
	(void)asize;
	if (a != nullptr)
	{
		++g_fp_free;
		delete (FuzzPoint *)a;
	}
}

static const tree_payload_ops fuzz_ops = {
	"fuzzpt", fp_compare, fp_equal, fp_hash, fp_to_text, fp_from_text, fp_clone, fp_destroy
};

static tree_payload_registry &fuzz_registry()
{
	static tree_payload_registry registry;

	if (registry.find("fuzzpt") == nullptr) registry.add(&fuzz_ops);
	return registry;
}

static tree_payload make_owned_point(int x, int y)
{
	FuzzPoint *p = new FuzzPoint();

	p->x = x;
	p->y = y;
	++g_fp_alloc;
	return tree_payload::make_custom(p, sizeof(FuzzPoint), &fuzz_ops, true);
}

struct FuzzObj : public Object
{
	static int alive;
	explicit FuzzObj(int tag_)
	{
		this->name = (tag_ & 1) ? "fuzz-odd" : "fuzz-even";
		++alive;
	}
	~FuzzObj()
	{
		--alive;
	}
};

int FuzzObj::alive = 0;

static FuzzObj g_obj_pool[2] = { FuzzObj(1), FuzzObj(2) };
static FuzzPoint g_point_pool[2] = { { 1, 2 }, { -3, 4 } };
static int g_int_pool[4] = { 10, 20, 30, 40 };

// Stable Udata pointer pools (contents fixed; payloads borrow them).
static char g_cp[3][3] = { { 'a', 'b', 'c' }, { 'd', 'e', 'f' }, { 'g', 'h', 'i' } };
static unsigned char g_ucp[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static wchar_t g_wcp[3][3] = { { L'a', L'b', L'c' }, { L'd', L'e', L'f' }, { L'g', L'h', L'i' } };
static short g_sp[3][3] = { { -1, 2, -3 }, { 4, -5, 6 }, { -7, 8, -9 } };
static unsigned short g_usp[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static int g_ip[3][3] = { { -1, 2, -3 }, { 4, -5, 6 }, { -7, 8, -9 } };
static unsigned int g_uip[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static long g_lp[3][3] = { { -1, 2, -3 }, { 4, -5, 6 }, { -7, 8, -9 } };
static unsigned long g_ulp[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static long long g_llp[3][3] = { { -1, 2, -3 }, { 4, -5, 6 }, { -7, 8, -9 } };
static unsigned long long g_ullp[3][3] = { { 1, 2, 3 }, { 4, 5, 6 }, { 7, 8, 9 } };
static float g_fp[3][3] = { { 1.5f, -2.5f, 0.0f }, { 3.5f, -4.5f, 5.0f }, { 6.5f, 7.5f, -8.0f } };
static double g_dp[3][3] = { { 1.25, -2.25, 0.0 }, { 3.25, -4.25, 5.25 }, { 6.25, 7.25, -8.25 } };

static double rand_double()
{
	switch (rnd(10))
	{
		case 0: return 0.0;
		case 1: return -0.0;
		case 2: return 1.5;
		case 3: return -2.25;
		case 4: return 1e300;
		case 5: return -1e-300;
		case 6: return HUGE_VAL;
		case 7: return -HUGE_VAL;
		case 8:
		{
			unsigned long long bits = rng_next();
			double d;

			std::memcpy(&d, &bits, sizeof(d) <= sizeof(bits) ? sizeof(d) : sizeof(bits));
			return d;
		}
		default: return (double)((long long)(rng_next() % 2001) - 1000) / 8.0;
	}
}

static std::string rand_bytes(size_t max_len)
{
	size_t len = (size_t)rnd((unsigned)max_len + 1);
	std::string s;

	for (size_t i = 0; i < len; ++i) s.push_back((char)(unsigned char)rnd(256));
	return s;
}

static std::wstring rand_wstring(size_t max_len)
{
	size_t len = (size_t)rnd((unsigned)max_len + 1);
	std::wstring s;

	for (size_t i = 0; i < len; ++i) s.push_back((wchar_t)(rnd(0x2000) + 1));
	return s;
}

static tree_payload rand_udata_payload()
{
	int kind = (int)rnd(32);
	Udata u;
	UdataType t;

	if (kind == 0) t = UdataType::none;
	else t = (UdataType)kind;
	u = Udata();
	u.type = t;
	if (t == UdataType::none) return tree_payload::make_udata(u);
	u.len = rnd(4);
	switch (t)
	{
		case UdataType::bool_b: u.data.b = (rnd(2) != 0); break;
		case UdataType::char_c: u.data.c = (char)(int)rnd_ll(-128, 127); break;
		case UdataType::unsigned_char_uc: u.data.uc = (unsigned char)rnd(256); break;
		case UdataType::wchart_wc: u.data.wc = (wchar_t)rnd(0x1000); break;
		case UdataType::short_s: u.data.s = (short)rnd_ll(-32768, 32767); break;
		case UdataType::unsigned_short_us: u.data.us = (unsigned short)rnd(65536); break;
		case UdataType::int_i: u.data.i = (int)rnd_ll(INT_MIN, INT_MAX); break;
		case UdataType::unsigned_int_ui: u.data.ui = (unsigned int)rng_next(); break;
		case UdataType::long_l: u.data.l = (long)rnd_ll(-1000000, 1000000); break;
		case UdataType::unsigned_long_ul: u.data.ul = (unsigned long)rng_next(); break;
		case UdataType::long_long_ll: u.data.ll = (long long)rng_next(); break;
		case UdataType::unsigned_long_long_ull: u.data.ull = rng_next(); break;
		case UdataType::float_f: u.data.f = (float)rand_double(); break;
		case UdataType::double_d: u.data.d = rand_double(); break;
		case UdataType::void_p: u.data.p = (rnd(4) == 0) ? nullptr : (void *)&g_int_pool[rnd(4)]; break;
		case UdataType::char_cp: u.data.cp = (rnd(5) == 0) ? nullptr : g_cp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::unsigned_char_ucp: u.data.ucp = (rnd(5) == 0) ? nullptr : g_ucp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::wchart_wcp: u.data.wcp = (rnd(5) == 0) ? nullptr : g_wcp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::short_sp: u.data.sp = (rnd(5) == 0) ? nullptr : g_sp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::unsigned_short_usp: u.data.usp = (rnd(5) == 0) ? nullptr : g_usp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::int_ip: u.data.ip = (rnd(5) == 0) ? nullptr : g_ip[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::unsigned_int_uip: u.data.uip = (rnd(5) == 0) ? nullptr : g_uip[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::long_lp: u.data.lp = (rnd(5) == 0) ? nullptr : g_lp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::unsigned_long_ulp: u.data.ulp = (rnd(5) == 0) ? nullptr : g_ulp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::long_long_llp: u.data.llp = (rnd(5) == 0) ? nullptr : g_llp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::unsigned_long_long_ullp: u.data.ullp = (rnd(5) == 0) ? nullptr : g_ullp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::float_fp: u.data.fp = (rnd(5) == 0) ? nullptr : g_fp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::double_dp: u.data.dp = (rnd(5) == 0) ? nullptr : g_dp[rnd(3)]; u.len = 1 + rnd(3); break;
		case UdataType::std_string_ss:
		{
			static std::string pool[3] = { std::string(), std::string("a\0b", 3), std::string("fuzz") };
			int pick = (int)rnd(4);

			u.data.ss = (pick == 3) ? nullptr : &pool[pick];
			u.len = rnd(9);
			break;
		}
		case UdataType::std_wstring_sws:
		{
			static std::wstring pool[3] = { std::wstring(), std::wstring(L"ab"), std::wstring(L"wide") };
			int pick = (int)rnd(4);

			u.data.sws = (pick == 3) ? nullptr : &pool[pick];
			u.len = rnd(9);
			break;
		}
		case UdataType::buffer:
		{
			static char bpool[3][4] = { { 0, 0, 0, 0 }, { 'a', 'b', 0, 0 }, { 'x', 'y', 'z', 0 } };
			int pick = (int)rnd(4);

			if (pick == 3)
			{
				u.data.buffer.start = nullptr;
				u.data.buffer.end = nullptr;
			}
			else
			{
				int n = (int)rnd(4);

				u.data.buffer.start = bpool[pick];
				u.data.buffer.end = bpool[pick] + n;
			}
			u.len = rnd(9);
			break;
		}
		default:
			break;
	}
	return tree_payload::make_udata(u);
}

static tree_payload rand_payload(bool serializable_only)
{
	int kind;

	if (serializable_only)
	{
		kind = (int)rnd(9);
		switch (kind)
		{
			case 0: return tree_payload::make_none();
			case 1: return tree_payload::make_bool(rnd(2) != 0);
			case 2: return tree_payload::make_int((long long)rng_next());
			case 3: return tree_payload::make_uint(rng_next());
			case 4: return tree_payload::make_real(rand_double());
			case 5: return tree_payload::make_string(rand_bytes(8));
			case 6: return tree_payload::make_bytes(rand_bytes(8));
			case 7:
			{
				tree_payload p;

				do
				{
					p = rand_udata_payload();
				} while (!p.is_none() && p.kind() == TreePayloadKind::udata &&
					!udata_type_is_codec_serializable(p.udata_type()));
				if (p.is_none()) return tree_payload::make_int((long long)rng_next());
				return p;
			}
			default:
				if (rnd(2) == 0) return make_owned_point((int)rnd_ll(-1000, 1000), (int)rnd_ll(-1000, 1000));
				return tree_payload::make_custom(&g_point_pool[rnd(2)], sizeof(FuzzPoint), &fuzz_ops, false);
		}
	}
	kind = (int)rnd(12);
	switch (kind)
	{
		case 0: return rand_udata_payload();
		case 1: return tree_payload::make_wstring(rand_wstring(6));
		case 2:
		{
			if (rnd(2) == 0) return tree_payload::make_pointer((void *)&g_int_pool[rnd(4)]);
			return tree_payload::make_pointer(nullptr);
		}
		case 3:
		{
			if (rnd(3) == 0)
			{
				FuzzObj *o = new FuzzObj((int)rnd(2));

				return tree_payload::make_owned_object(o);
			}
			return tree_payload::make_object(&g_obj_pool[rnd(2)]);
		}
		default:
			return rand_payload(true);
	}
}

// ---- random trees / DB / mutation helpers ----------------------------------
static Ctree rand_tree(int n, bool serializable_only)
{
	Ctree t;
	std::vector<tree_node *> nodes;

	for (int i = 0; i < n; ++i)
	{
		tree_node *parent = (i == 0) ? nullptr : nodes[(size_t)rnd((unsigned)nodes.size())];
		tree_payload p = rand_payload(serializable_only);
		std::string label = rand_bytes(6);
		tree_node *node;

		if (parent == nullptr) node = t.new_root(p, label);
		else node = t.new_child(parent, p, label);
		node->type = (int)rnd_ll(-5, 5);
		node->property = (int)rnd_ll(-7, 7);
		node->value = (long long)rng_next();
		nodes.push_back(node);
	}
	return t;
}

static Ctree_db rand_db(int n, bool serializable_only)
{
	Ctree_db db;
	std::vector<long long> ids;

	for (int i = 0; i < n; ++i)
	{
		long long parent = (i == 0) ? 0 : ids[(size_t)rnd((unsigned)ids.size())];
		tree_payload p = rand_payload(serializable_only);
		std::string label = rand_bytes(5);
		long long id;

		if (parent == 0) id = db.add_root(p, label, (int)rnd_ll(-5, 5), (int)rnd_ll(-7, 7));
		else id = db.add_child(parent, p, label, (int)rnd_ll(-5, 5), (int)rnd_ll(-7, 7));
		if (id > 0 && rnd(2) == 0) db.set_value(id, (long long)rng_next());
		if (id > 0) ids.push_back(id);
	}
	return db;
}

static std::string mutate_text(const std::string &src)
{
	std::string s = src;
	int edits = 1 + (int)rnd(3);

	for (int e = 0; e < edits; ++e)
	{
		if (s.empty())
		{
			s.push_back((char)rnd(256));
			continue;
		}
		switch (rnd(4))
		{
			case 0:
			{
				size_t pos = (size_t)rnd((unsigned)s.size());

				s[pos] = (char)rnd(256);
				break;
			}
			case 1:
				s.erase(s.begin() + (std::ptrdiff_t)rnd((unsigned)s.size()));
				break;
			case 2:
				s.insert(s.begin() + (std::ptrdiff_t)rnd((unsigned)(s.size() + 1)), (char)rnd(256));
				break;
			default:
				if (s.size() > 1)
				{
					size_t pos = (size_t)rnd((unsigned)(s.size() - 1));

					s[pos] = (char)rnd(256);
					s[pos + 1] = (char)rnd(256);
				}
				break;
		}
	}
	return s;
}

static bool all_equal_payloads(const tree_node *a, const tree_node *b)
{
	return Ctree_generic::equal(a, b, nullptr, tree_match_all);
}

static bool map_identity(void *ctx, const tree_node *node, tree_payload &out)
{
	(void)ctx;
	out = node->payload;
	return true;
}

static bool zip_pick_a(void *ctx, const tree_payload &a, const tree_payload &b, tree_payload &out)
{
	(void)ctx;
	(void)b;
	out = a;
	return true;
}

static bool keep_all(void *ctx, const tree_node *node)
{
	(void)ctx;
	(void)node;
	return true;
}

static int noop_visit(void *ctx, tree_node *node, int depth, const tree_node *parent, size_t index)
{
	(void)ctx;
	(void)node;
	(void)depth;
	(void)parent;
	(void)index;
	return tree_visit_continue;
}

// ---- groups ----------------------------------------------------------------
static void fuzz_payload_invariants(int step)
{
	tree_payload vals[6];
	int n = 0;
	int i;
	int j;

	(void)step;
	for (i = 0; i < 6; ++i) vals[n++] = rand_payload(false);
	for (i = 0; i < n; ++i)
	{
		tree_payload c = vals[i];
		tree_payload m;
		std::string tag;
		std::string text;
		std::string err;
		tree_payload dec;

		if (!(c == vals[i]) || c.hash() != vals[i].hash() || c.type_tag() != vals[i].type_tag() ||
			c.format().empty())
		{
			check(false, "pf: copy/hash/tag/format invariant");
		}
		else ++g_pass;
		m = c;
		if (!(m == vals[i])) check(false, "pf: copy assign");
		else ++g_pass;
		m = std::move(c);
		if (!(m == vals[i])) check(false, "pf: move assign");
		else ++g_pass;
		if (tree_payload_codec::encode(vals[i], tag, text, &err))
		{
			std::string tag2;
			std::string text2;

			if (!tree_payload_codec::decode(tag, text, dec, &fuzz_registry(), &err) || !(dec == vals[i]) ||
				dec.hash() != vals[i].hash() || dec.type_tag() != vals[i].type_tag())
			{
				check(false, "pf: codec roundtrip");
			}
			else if (!tree_payload_codec::encode(dec, tag2, text2) || tag2 != tag || text2 != text)
			{
				check(false, "pf: codec reencode canonical");
			}
			else ++g_pass;
		}
		else
		{
			if (err.empty()) check(false, "pf: runtime reject reason");
			else ++g_pass;
		}
	}
	for (i = 0; i < n; ++i)
	{
		for (j = 0; j < n; ++j)
		{
			int c = vals[i].compare(vals[j]);
			int r = vals[j].compare(vals[i]);

			if ((c == 0) != (vals[i] == vals[j]) || (c < 0) != (r > 0) || (c > 0) != (r < 0))
			{
				check(false, "pf: compare antisymmetry/equality");
				break;
			}
			if (c == 0 && vals[i].hash() != vals[j].hash())
			{
				check(false, "pf: equal hash consistency");
				break;
			}
		}
	}
	check(true, "pf: pair consistency");
	// numeric canonical cross-kind checks
	{
		int iv = (int)rnd_ll(-1000, 1000);
		Udata u;

		u = Udata();
		u.type = UdataType::int_i;
		u.data.i = iv;
		check(tree_payload::make_int(iv) == tree_payload::make_udata(u) &&
			tree_payload::make_int(iv).hash() == tree_payload::make_udata(u).hash(),
			"pf: int/Udata numeric equivalence");
	}
}

static void fuzz_codec_tree(int step)
{
	int n = 1 + (int)rnd(10);
	Ctree t = rand_tree(n, true);
	std::string text;
	std::string err;
	Ctree dec;
	Ctree dec2;

	(void)step;
	if (!Ctree_codec::encode_v2(t, text))
	{
		check(false, "pf: encode_v2 random tree");
		return;
	}
	++g_pass;
	if (!Ctree_codec::decode_v2(text, dec, &err, 1000000, &fuzz_registry()) ||
		!all_equal_payloads(t.root(0), dec.root(0)) || dec.size() != t.size())
	{
		check(false, "pf: decode_v2 random tree equality");
	}
	else ++g_pass;
	if (!Ctree_codec::decode_auto(text, dec2, &err, 1000000, &fuzz_registry()) ||
		!all_equal_payloads(t.root(0), dec2.root(0)))
	{
		check(false, "pf: decode_auto v2 random tree");
	}
	else ++g_pass;
	{
		std::string text2;

		if (!Ctree_codec::encode_v2(dec, text2) || text2 != text) check(false, "pf: v2 reencode canonical");
		else ++g_pass;
	}
	// mutate and require atomic failure or a consistent decodable tree
	for (int k = 0; k < 3; ++k)
	{
		std::string mut = mutate_text(text);
		Ctree out;

		if (Ctree_codec::decode_v2(mut, out, &err, 1000000, &fuzz_registry()))
		{
			std::string again;
			Ctree out2;

			check(Ctree_codec::encode_v2(out, again) && Ctree_codec::decode_v2(again, out2, &err, 1000000, &fuzz_registry()) &&
				Ctree_generic::walk(out.root(0), tree_preorder, noop_visit, nullptr) != tree_walk_invalid,
				"pf: mutated v2 valid re-decodable");
		}
		else
		{
			check(out.empty(), "pf: mutated v2 failure clears out");
		}
	}
	// random garbage headers / lines must fail cleanly
	{
		std::string junk = rand_bytes(40);
		Ctree out;

		if (!Ctree_codec::decode_v2(junk, out, &err) && out.empty()) ++g_pass;
		else check(false, "pf: random garbage decode_v2");
	}
}

static void fuzz_db(int step)
{
	int n = 1 + (int)rnd(9);
	Ctree_db db = rand_db(n, true);
	std::string text;
	std::string err;
	Ctree_db loaded;

	(void)step;
	if (!db.serialize_v2(text))
	{
		check(false, "pf: db serialize_v2 random");
		return;
	}
	++g_pass;
	if (!loaded.deserialize_v2(text, &err, 1000000, &fuzz_registry()) || loaded.size() != db.size())
	{
		check(false, "pf: db random roundtrip");
		return;
	}
	++g_pass;
	{
		std::string text2;

		if (!loaded.serialize_v2(text2) || text2 != text) check(false, "pf: db reencode canonical");
		else ++g_pass;
	}
	{
		std::vector<long long> ids;
		bool same = db.roots(ids) && loaded.roots(ids);

		for (long long id = 1; same && id <= (long long)db.size(); ++id)
		{
			if (db.payload_of(id) == nullptr || loaded.payload_of(id) == nullptr ||
				!(*db.payload_of(id) == *loaded.payload_of(id)))
			{
				same = false;
			}
		}
		check(same, "pf: db payload equality");
	}
	{
		std::string mut = mutate_text(text);
		Ctree_db target = db;

		if (target.deserialize_v2(mut, &err, 1000000, &fuzz_registry()))
		{
			check(target.validate(), "pf: db mutated v2 valid");
		}
		else
		{
			std::string before;
			std::string after;

			db.serialize_v2(before);
			target.serialize_v2(after);
			check(after == before && target.size() == db.size(), "pf: db failed mutate atomic");
		}
	}
	{
		std::string mut = mutate_text(text);
		Ctree_db target = db;

		if (target.deserialize_auto(mut, &err, 1000000, &fuzz_registry()))
		{
			check(target.validate(), "pf: db auto mutated valid");
		}
		else
		{
			check(target.validate() && target.size() == db.size(), "pf: db auto mutated atomic");
		}
	}
}

static void fuzz_generic(int step)
{
	Ctree t = rand_tree(1 + (int)rnd(8), false);
	Ctree mapped;
	Ctree filtered;
	Ctree pruned;
	Ctree zipped;
	Ctree clone;
	unsigned long long h1 = 0;
	unsigned long long h2 = 0;
	int cmp = 5;

	(void)step;
	clone = t;
	check(Ctree_generic::equal(t.root(0), clone.root(0), nullptr, tree_match_all),
		"pf: tree copy equal");
	check(Ctree_generic::compare(t.root(0), clone.root(0), cmp) && cmp == 0,
		"pf: tree copy compare");
	check(Ctree_generic::map_values(t.root(0), map_identity, nullptr, mapped) &&
		mapped.size() == t.size() && all_equal_payloads(t.root(0), mapped.root(0)),
		"pf: map_values identity");
	check(Ctree_generic::filter_clone(t.root(0), keep_all, nullptr, filtered) == t.size() &&
		all_equal_payloads(t.root(0), filtered.root(0)), "pf: filter_clone keep all");
	check(Ctree_generic::prune_clone(t.root(0), keep_all, nullptr, pruned) == t.size() &&
		all_equal_payloads(t.root(0), pruned.root(0)), "pf: prune_clone keep all");
	check(Ctree_generic::zip_values(t.root(0), clone.root(0), zip_pick_a, nullptr, zipped) &&
		all_equal_payloads(t.root(0), zipped.root(0)), "pf: zip identity");
	check(Ctree_generic::canonical_hash(t.root(0), h1) &&
		Ctree_generic::rooted_iso_hash(t.root(0), h2) && h1 == h2, "pf: canonical == rooted iso hash");
	if (t.root(0)->sub_node_count() >= 2)
	{
		Ctree rev = t;
		tree_node *r = rev.root(0);
		size_t k;

		for (k = 0; k + 1 < r->sub_node_count(); k += 2)
		{
			tree_node *a = r->child(k);
			tree_node *b = r->child(k + 1);
			tree_payload pa = a->payload;
			tree_payload pb = b->payload;
			std::string la = a->label;
			std::string lb = b->label;

			a->set_payload(pb);
			b->set_payload(pa);
			a->label = lb;
			b->label = la;
		}
		check(Ctree_generic::isomorphic(t.root(0), rev.root(0), nullptr, 0),
			"pf: sibling swap shape iso");
	}
	// map min/max/root order invariants after identity transforms
	{
		size_t k;

		if (t.root(0)->sub_node_count() >= 2)
		{
			for (k = 0; k < t.root(0)->sub_node_count(); ++k)
			{
				check(mapped.root(0)->child(k) != nullptr &&
					all_equal_payloads(t.root(0)->child(k), mapped.root(0)->child(k)),
					"pf: mapped child identity");
			}
		}
	}
	// random Ctree_map differential
	{
		Ctree_map<long long, long long> m;
		std::map<long long, long long> ref;

		for (int i = 0; i < 20; ++i)
		{
			long long key = rnd_ll(-12, 12);
			long long val = rnd_ll(-1000, 1000);
			int op = (int)rnd(4);

			if (op == 0)
			{
				if (m.insert(key, val) != ref.insert(std::make_pair(key, val)).second)
				{
					check(false, "pf: map insert differential");
					break;
				}
			}
			else if (op == 1)
			{
				bool exp_new = (ref.find(key) == ref.end());

				if (m.insert_or_assign(key, val) != exp_new) { check(false, "pf: map assign differential"); break; }
				ref[key] = val;
			}
			else if (op == 2)
			{
				if (m.erase(key) != (ref.erase(key) > 0)) { check(false, "pf: map erase differential"); break; }
			}
			else
			{
				long long k = 0;
				long long v = 0;

				if (m.get(key, v) != (ref.find(key) != ref.end())) { check(false, "pf: map get differential"); break; }
				if (ref.find(key) != ref.end() && v != ref[key]) { check(false, "pf: map value differential"); break; }
				if (!ref.empty())
				{
					if (!m.kth((size_t)rnd((unsigned)ref.size()), k, v)) { check(false, "pf: map kth"); break; }
					if (!m.min(k, v) || k != ref.begin()->first) { check(false, "pf: map min"); break; }
					if (!m.max(k, v) || k != ref.rbegin()->first) { check(false, "pf: map max"); break; }
				}
			}
			if (!m.validate() || m.size() != ref.size()) { check(false, "pf: map validate/size"); break; }
		}
		g_pass += 1;
	}
	// random payload map differential (numeric key forms)
	{
		Ctree_payload_map pm;
		std::map<long long, tree_payload> ref;

		for (int i = 0; i < 16; ++i)
		{
			long long key = rnd_ll(-10, 10);
			int form = (int)rnd(3);
			tree_payload pk;

			if (form == 0) pk = tree_payload::make_int(key);
			else if (form == 1 && key >= 0) pk = tree_payload::make_uint((unsigned long long)key);
			else
			{
				Udata u;

				u = Udata();
				u.type = UdataType::int_i;
				u.data.i = (int)key;
				pk = tree_payload::make_udata(u);
			}
			{
				tree_payload val = rand_payload(true);
				int op = (int)rnd(3);

				if (op == 0)
				{
					bool exp = ref.insert(std::make_pair(key, val)).second;

					if (pm.insert(pk, val) != exp) { check(false, "pf: pmap insert differential"); break; }
				}
				else if (op == 1)
				{
					bool exp_new = (ref.find(key) == ref.end());

					if (pm.insert_or_assign(pk, val) != exp_new) { check(false, "pf: pmap assign differential"); break; }
					ref[key] = val;
				}
				else
				{
					if (pm.erase(pk) != (ref.erase(key) > 0)) { check(false, "pf: pmap erase differential"); break; }
				}
			}
			if (!pm.validate() || pm.size() != ref.size()) { check(false, "pf: pmap validate/size"); break; }
			{
				std::vector<tree_payload> keys;
				std::map<long long, tree_payload>::iterator it;
				size_t idx = 0;

				pm.inorder_keys(keys);
				if (keys.size() != ref.size()) { check(false, "pf: pmap inorder size"); break; }
				for (it = ref.begin(); it != ref.end(); ++it, ++idx)
				{
					if (keys[idx].as_int() != it->first || !(keys[idx] == tree_payload::make_int(it->first)))
					{
						check(false, "pf: pmap inorder key mismatch");
						break;
					}
				}
			}
		}
		g_pass += 1;
	}
}

static void fuzz_lifetime(int step)
{
	(void)step;
	{
		Ctree t;
		Ctree_db db;
		Ctree_payload_map pm;
		Ctree_map<int, tree_payload> mm;
		int base_alive = FuzzObj::alive;
		int base_free = g_fp_free;

		// owned custom payloads through tree/map/DB copies
		for (int i = 0; i < 4; ++i)
		{
			t.new_root(make_owned_point((int)rnd_ll(-50, 50), (int)rnd_ll(-50, 50)), "n");
		}
		for (int i = 0; i < 3; ++i)
		{
			FuzzObj *o = new FuzzObj(i);

			pm.insert(tree_payload::make_owned_object(o), make_owned_point(i, i + 1));
			db.add_root(tree_payload::make_owned_object(new FuzzObj(i + 10)), "d");
			mm.insert(i, make_owned_point(i, -i));
		}
		{
			Ctree tcopy = t;
			Ctree_db dbcopy = db;
			Ctree_payload_map pmcopy = pm;
			Ctree_map<int, tree_payload> mmcopy = mm;
			Ctree mapped;
			bool ok = Ctree_generic::map_values(t, map_identity, nullptr, mapped) &&
				mapped.size() == t.size();

			check(ok, "pf: lifetime map_values");
			tcopy.clear();
			dbcopy.clear();
			pmcopy.clear();
			mmcopy.clear();
			mapped.clear();
			check(db.validate() && pm.validate() && mm.validate() &&
				t.root(0) != nullptr, "pf: lifetime originals valid");
		}
		t.clear();
		db.clear();
		pm.clear();
		mm.clear();
		check(g_fp_alloc == g_fp_free && g_fp_free >= base_free + 10,
			"pf: owned custom balanced");
		check(FuzzObj::alive == base_alive, "pf: owned object balanced");
	}
}

static void fuzz_mutations(int step)
{
	(void)step;
	// Random garbage into payload/codec/DB decoders: no crash, atomic failures.
	{
		std::string tag = rand_bytes(12);
		std::string text = rand_bytes(20);
		tree_payload out;
		std::string err;

		if (tree_payload_codec::decode(tag, text, out, nullptr, &err)) ++g_pass;
		else check(out.is_none() && !err.empty(), "pf: payload garbage decode diagnostics");
	}
	{
		std::string garbage = rand_bytes(80);
		Ctree out;
		std::string err;

		if (!Ctree_codec::decode_v2(garbage, out, &err) && out.empty()) ++g_pass;
		else check(false, "pf: codec garbage clear");
	}
	{
		Ctree_db target;
		std::string err;
		std::string garbage = rand_bytes(80);

		target.add_root(tree_payload::make_int(7), "keep");
		if (!target.deserialize_v2(garbage, &err) && target.size() == 1 &&
			target.payload_of(1)->as_int() == 7)
		{
			++g_pass;
		}
		else check(false, "pf: db garbage atomic");
		{
			Ctree_db copy = target;

			if (!copy.deserialize_auto(garbage, &err) && copy.size() == 1) ++g_pass;
			else check(false, "pf: db garbage auto atomic");
		}
	}
	// Udata random conformance
	{
		tree_payload p = rand_udata_payload();
		tree_payload c = p;
		tree_payload moved;
		Udata out;

		check(c == p && c.hash() == p.hash() && c.format().find("?") == std::string::npos,
			"pf: udata copy/hash/format");
		moved = std::move(c);
		check(moved == p, "pf: udata move");
		if (!p.is_none())
		{
			check(p.get_udata(out) && tree_payload::make_udata(out) == p, "pf: udata get roundtrip");
			if (udata_type_is_codec_serializable(p.udata_type()))
			{
				std::string tag;
				std::string text;
				std::string err;
				tree_payload dec;

				if (tree_payload_codec::encode(p, tag, text, &err) &&
					tree_payload_codec::decode(tag, text, dec, &fuzz_registry(), &err) && dec == p)
				{
					++g_pass;
				}
				else check(false, "pf: udata codec random");
			}
			else
			{
				std::string tag;
				std::string text;
				std::string err;

				check(!tree_payload_codec::encode(p, tag, text, &err) && !err.empty(),
					"pf: udata runtime reject random");
			}
		}
	}
}

int main(int argc, char **argv)
{
	int seeds = 6;
	int steps = 250;
	int base_alive = FuzzObj::alive;

	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--seeds") == 0 && i + 1 < argc) seeds = std::atoi(argv[++i]);
		else if (std::strcmp(argv[i], "--steps") == 0 && i + 1 < argc) steps = std::atoi(argv[++i]);
	}
	if (seeds <= 0 || steps <= 0)
	{
		std::printf("usage: payload_fuzz [--seeds N] [--steps N]\n");
		return 2;
	}
	for (int seed = 0; seed < seeds; ++seed)
	{
		g_rng = 0x9E3779B97F4A7C15ULL ^ ((unsigned long long)(seed + 1) * 0xD1B54A32D192ED03ULL);
		for (int step = 0; step < steps; ++step)
		{
			fuzz_payload_invariants(step);
			fuzz_codec_tree(step);
			fuzz_db(step);
			fuzz_generic(step);
			fuzz_lifetime(step);
			fuzz_mutations(step);
			if (FuzzObj::alive != base_alive || g_fp_alloc != g_fp_free)
			{
				check(false, "pf: per-step lifetime balance");
				break;
			}
		}
	}
	check(FuzzObj::alive == base_alive, "pf: final object alive balance");
	check(g_fp_alloc == g_fp_free, "pf: final custom alloc/free balance");
	std::printf("TREE_PAYLOAD_FUZZ pass=%d fail=%d seeds=%d steps=%d\n",
		g_pass, g_fail, seeds, steps);
	return (g_fail == 0) ? 0 : 1;
}
