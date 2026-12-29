// Runnable generic-payload tour (G16). Compile with the Object stub:
//   g++ -std=gnu++11 -O1 -Wall -Wextra -Werror -Wno-unused-parameter
//       -DLINUX_OS=1 -DWINDOWS_OS=0 -DWHERE_I='((void)0)'
//       -I ai/iwant-class/validation/stub -I /tmp/iwant_tree_incroot
//       -I src/tree ai/tree-class/examples/generic_payload_demo.cpp
//       ai/iwant-class/validation/stub_impl.cpp src/tree/*.cpp
//       -o /tmp/iwant_tree_validation/tree_generic_example
// Every step prints a deterministic "example: ok <step>" line; the final line is
// TREE_EXAMPLE pass=N fail=0. See doc/tree/07-generic-payload.md §6.
#include "tree/tree.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace n_tree_payload;
using namespace n_tree_generic;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const char *step)
{
	if (ok)
	{
		++g_pass;
		std::printf("example: ok %s\n", step);
	}
	else
	{
		++g_fail;
		std::printf("example: FAIL %s\n", step);
	}
}

struct Point
{
	int x;
	int y;
};

static int point_cmp(const void *a, size_t asize, const void *b, size_t bsize)
{
	const Point *pa = (const Point *)a;
	const Point *pb = (const Point *)b;

	if (asize != sizeof(Point) || bsize != sizeof(Point) || pa == nullptr || pb == nullptr) return 0;
	if (pa->x != pb->x) return (pa->x < pb->x) ? -1 : 1;
	return (pa->y < pb->y) ? -1 : ((pa->y > pb->y) ? 1 : 0);
}

static bool point_eq(const void *a, size_t asize, const void *b, size_t bsize)
{
	return point_cmp(a, asize, b, bsize) == 0;
}

static unsigned long long point_hash(const void *a, size_t asize)
{
	const Point *p = (const Point *)a;

	if (asize != sizeof(Point) || p == nullptr) return 0;
	return tree_payload::hash_combine((unsigned long long)(unsigned int)p->x,
		(unsigned long long)(unsigned int)p->y);
}

static bool point_to_text(const void *a, size_t asize, std::string &out)
{
	const Point *p = (const Point *)a;
	char buf[64];
	int n;

	if (asize != sizeof(Point) || p == nullptr) return false;
	n = std::snprintf(buf, sizeof(buf), "%d,%d", p->x, p->y);
	if (n <= 0) return false;
	out.assign(buf, (size_t)n);
	return true;
}

static int g_point_alloc = 0;
static int g_point_free = 0;

static bool point_from_text(const std::string &text, void **out, size_t &out_size)
{
	int x = 0;
	int y = 0;

	if (out == nullptr || std::sscanf(text.c_str(), "%d,%d", &x, &y) != 2) return false;
	{
		Point *p = new Point();

		p->x = x;
		p->y = y;
		++g_point_alloc;
		*out = p;
		out_size = sizeof(Point);
	}
	return true;
}

static void *point_clone(const void *a, size_t asize)
{
	const Point *p = (const Point *)a;
	Point *copy;

	if (asize != sizeof(Point) || p == nullptr) return nullptr;
	copy = new Point();
	copy->x = p->x;
	copy->y = p->y;
	++g_point_alloc;
	return copy;
}

static void point_destroy(void *a, size_t asize)
{
	(void)asize;
	if (a != nullptr)
	{
		++g_point_free;
		delete (Point *)a;
	}
}

static const tree_payload_ops point_ops = {
	"point", point_cmp, point_eq, point_hash, point_to_text, point_from_text, point_clone, point_destroy
};

static tree_payload make_owned_point(int x, int y)
{
	Point *p = new Point();

	p->x = x;
	p->y = y;
	++g_point_alloc;
	return tree_payload::make_custom(p, sizeof(Point), &point_ops, true);
}

struct TrackedObject : public Object
{
	static int alive;
	std::string tag;
	explicit TrackedObject(const char *t) : tag(t) { this->name = "example-object"; ++alive; }
	~TrackedObject() { --alive; }
};

int TrackedObject::alive = 0;

struct ObjectCollector : public Ctree_visitor
{
	int objects;
	int owned_count;
	int borrowed_count;
	int null_count;
	std::vector<std::string> tags;

	ObjectCollector() : objects(0), owned_count(0), borrowed_count(0), null_count(0) {}

	int visit(tree_node *node, int depth, const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		return tree_visit_continue;
	}

	int visit_object(tree_node *node, Object *object, bool owned, int depth,
		const tree_node *parent, size_t index)
	{
		(void)node;
		(void)depth;
		(void)parent;
		(void)index;
		++this->objects;
		if (object == nullptr) ++this->null_count;
		else if (owned) ++this->owned_count;
		else ++this->borrowed_count;
		if (object != nullptr) this->tags.push_back(((TrackedObject *)object)->tag);
		return tree_visit_continue;
	}
};

static bool map_identity(void *ctx, const tree_node *node, tree_payload &out)
{
	(void)ctx;
	out = node->payload;
	return true;
}

static bool keep_all(void *ctx, const tree_node *node)
{
	(void)ctx;
	(void)node;
	return true;
}

static bool zip_pick_a(void *ctx, const tree_payload &a, const tree_payload &b, tree_payload &out)
{
	(void)ctx;
	(void)b;
	out = a;
	return true;
}

int main()
{
	tree_payload_registry registry;

	registry.add(&point_ops);

	// 1) Native payload kinds and canonical order/hash.
	{
		tree_payload a = tree_payload::make_int(-7);
		tree_payload b = tree_payload::make_udata([]() -> Udata {
			Udata u;

			u = Udata();
			u.type = UdataType::int_i;
			u.data.i = -7;
			u.len = 1;
			return u;
		}());
		tree_payload s = tree_payload::make_string("hello");

		check(a == b && a.hash() == b.hash() && a.type_tag() == "i64" &&
			b.type_tag() == "udata.int", "native/int + Udata numeric equivalence");
		check(s.format().find("string[") == 0 && s.hash() != a.hash(), "format/hash");
	}

	// 2) Udata 32-type conformance helpers, bridge, typed pointer array, codec.
	{
		Udata u;
		int arr[3] = { 1, 2, 3 };
		int arr2[3] = { 1, 2, 3 };
		Udata v;
		tree_payload p;
		tree_payload q;
		tree_payload dec;
		Udata out;
		std::string tag;
		std::string text;
		std::string err;
		std::string udata_text("udata-text");

		u = Udata();
		u.type = UdataType::int_ip;
		u.data.ip = arr;
		u.len = 3;
		v = Udata();
		v.type = UdataType::int_ip;
		v.data.ip = arr2;
		v.len = 3;
		p = tree_payload::make_udata(u);
		q = tree_payload::make_udata(v);
		check(udata_type_count() == 32 && udata_type_is_numeric(UdataType::double_d) &&
			udata_type_is_typed_pointer(UdataType::int_ip) &&
			udata_type_is_codec_serializable(UdataType::std_string_ss) &&
			!udata_type_is_codec_serializable(UdataType::void_p), "Udata 32-type helpers");
		check(p == q && p.hash() == q.hash() && p.get_udata(out) && out.type == UdataType::int_ip &&
			out.len == 3, "Udata typed array content equality");
		check(!tree_payload_codec::encode(p, tag, text, &err) && !err.empty(),
			"runtime-only typed array rejected by codec");
		u = Udata();
		u.type = UdataType::std_string_ss;
		u.data.ss = &udata_text;
		u.len = 4;
		p = tree_payload::make_udata(u);
		check(tree_payload_codec::encode(p, tag, text, &err) &&
			tree_payload_codec::decode(tag, text, dec, &registry, &err) && dec == p,
			"Udata string codec roundtrip");
	}

	// 3) Custom owned payload with clone/text ops + registry roundtrip.
	{
		tree_payload p = make_owned_point(3, 4);
		tree_payload c = p;
		tree_payload dec;
		std::string tag;
		std::string text;
		std::string err;

		check(c == p && c.hash() == p.hash() && p.ops() == &point_ops && p.is_owned(),
			"owned custom clone/compare/hash");
		check(tree_payload_codec::encode(p, tag, text, &err) && tag == "custom.point" &&
			tree_payload_codec::decode(tag, text, dec, &registry, &err) && dec == p,
			"custom payload text codec + registry");
	}

	// 4) Object* shared ownership + object-payload visitor.
	{
		int base_alive = TrackedObject::alive;
		TrackedObject borrowed("borrowed");
		TrackedObject *owned = new TrackedObject("owned");
		Ctree tree;
		tree_node *root = tree.new_root(tree_payload::make_int(1), "root");
		tree_node *owned_node = tree.new_child(root, tree_payload::make_owned_object(owned), "o");
		ObjectCollector collector;
		Ctree copy;

		tree.new_child(root, tree_payload::make_string("alpha"), "s");
		tree.new_child(root, tree_payload::make_object(&borrowed), "b");
		tree.new_child(root, make_owned_point(3, 4), "p");
		tree.new_child(root, tree_payload::make_object(nullptr), "null");
		check(owned_node->payload.is_owned() && owned_node->payload.object() == owned &&
			TrackedObject::alive == base_alive + 2, "owned Object payload attached");
		check(Ctree_generic::walk_objects(tree, tree_preorder, collector) == tree_visit_continue &&
			collector.objects == 3 && collector.owned_count == 1 &&
			collector.borrowed_count == 1 && collector.null_count == 1 &&
			collector.tags.size() == 2 && collector.tags[0] == "owned" &&
			collector.tags[1] == "borrowed", "walk_objects dispatch owned/borrowed/null");
		copy = tree;
		check(TrackedObject::alive == base_alive + 2 && copy.root(0)->child(0)->payload.object() == owned,
			"Ctree copy shares owned object");
		copy.clear();
		check(TrackedObject::alive == base_alive + 2, "copy clear keeps shared object alive");
		tree.clear();
		check(TrackedObject::alive == base_alive + 1 && borrowed.tag == "borrowed",
			"tree clear deletes owned, borrowed stack object intact");
	}
	check(TrackedObject::alive == 0, "Object shared ownership balanced");

	// 5) Generic transforms/hash/iso/visitor on a mixed payload tree.
	{
		Ctree tree;
		tree_node *root = tree.new_root(tree_payload::make_int(1), "root");
		Ctree clone;
		Ctree mapped;
		Ctree filtered;
		Ctree pruned;
		Ctree zipped;
		unsigned long long h1 = 0;
		unsigned long long h2 = 0;
		int cmp = 9;
		long long visited = 0;

		tree.new_child(root, make_owned_point(3, 4), "p");
		tree.new_child(root, tree_payload::make_string("alpha"), "s");
		tree.new_child(root, tree_payload::make_int(2), "n");
		root->type = 7;
		root->property = 3;
		root->value = 11;
		clone = tree;
		check(Ctree_generic::equal(tree.root(0), clone.root(0), nullptr, tree_match_all) &&
			Ctree_generic::compare(tree.root(0), clone.root(0), cmp) && cmp == 0,
			"equal(all)/compare(0)");
		check(Ctree_generic::canonical_hash(tree.root(0), h1) &&
			Ctree_generic::rooted_iso_hash(tree.root(0), h2) && h1 == h2 &&
			Ctree_generic::isomorphic(tree.root(0), clone.root(0), nullptr, 0),
			"canonical hash / rooted iso hash / isomorphic");
		check(Ctree_generic::map_values(tree, map_identity, nullptr, mapped) &&
			Ctree_generic::filter_clone(tree, keep_all, nullptr, filtered) == tree.size() &&
			Ctree_generic::prune_clone(tree, keep_all, nullptr, pruned) == tree.size() &&
			Ctree_generic::zip_values(tree.root(0), clone.root(0), zip_pick_a, nullptr, zipped) &&
			zipped.size() == tree.size() &&
			Ctree_generic::equal(tree.root(0), mapped.root(0), nullptr, tree_match_all) &&
			Ctree_generic::equal(tree.root(0), filtered.root(0), nullptr, tree_match_all) &&
			Ctree_generic::equal(tree.root(0), pruned.root(0), nullptr, tree_match_all),
			"map_values/filter_clone/prune_clone/zip_values");
		check(Ctree_generic::walk(tree, tree_preorder, [](void *ctx, tree_node *node, int depth,
			const tree_node *parent, size_t index) -> int {
			(void)node;
			(void)depth;
			(void)parent;
			(void)index;
			++*(long long *)ctx;
			return tree_visit_continue;
		}, &visited) == tree_visit_continue && visited == 4, "walk preorder count");
		{
			long long weights = -1;

			check(Ctree_generic::find_value(tree.root(0), tree_payload::make_string("alpha")) != nullptr &&
				Ctree_generic::sum_weights(tree.root(0), weights, nullptr) && weights == 3,
				"find_value + sum_weights fallback");
		}
	}

	// 6) Ctree_map + Ctree_payload_map iterators/ranges.
	{
		Ctree_map<int, std::string> im;
		Ctree_payload_map pm;
		std::vector<tree_payload> keys;
		std::vector<tree_payload> vals;

		check(im.insert(3, "three") && im.insert(1, "one") && im.insert(2, "two") &&
			im.size() == 3 && im.validate() && im.lower_bound(2)->first == 2 &&
			im.find(2) != nullptr && *im.find(2) == "two" && im.range_count(1, 2) == 2,
			"Ctree_map iterators/lower_bound/range");
		check(pm.insert(tree_payload::make_int(10), tree_payload::make_string("ten")) &&
			pm.insert(tree_payload::make_int(20), tree_payload::make_string("twenty")) &&
			pm.insert(tree_payload::make_string("k"), tree_payload::make_int(7)) &&
			!pm.insert_or_assign(tree_payload::make_int(10), tree_payload::make_string("TEN")) &&
			pm.size() == 3 && pm.validate() &&
			pm.find_value(tree_payload::make_int(10)) != nullptr &&
			*pm.find_value(tree_payload::make_int(10)) == tree_payload::make_string("TEN") &&
			pm.lower_bound(tree_payload::make_int(10))->first.as_int() == 10 &&
			pm.range_count(tree_payload::make_int(10), tree_payload::make_int(20)) == 2 &&
			pm.erase(tree_payload::make_int(20)) && pm.size() == 2,
			"Ctree_payload_map insert_or_assign/lower_bound/range/erase");
		pm.inorder_keys(keys);
		pm.inorder_values(vals);
		check(keys.size() == 2 && vals.size() == 2 && keys[0].as_int() == 10 &&
			keys[1] == tree_payload::make_string("k") && vals[0] == tree_payload::make_string("TEN"),
			"payload map inorder keys/values");
	}

	// 7) tree-codec/2 roundtrip with built-in, Udata and custom payloads.
	{
		Ctree tree;
		Ctree decoded;
		Ctree auto_decoded;
		tree_node *root = tree.new_root(tree_payload::make_int(1), "root");
		std::string text;
		std::string text2;
		std::string err;
		Udata u;
		std::string udata_text("udata");

		tree.new_child(root, tree_payload::make_string("alpha"), "s");
		tree.new_child(root, make_owned_point(5, 6), "p");
		u = Udata();
		u.type = UdataType::std_string_ss;
		u.data.ss = &udata_text;
		u.len = 2;
		tree.new_child(root, tree_payload::make_udata(u), "u");
		root->type = 7;
		root->property = 3;
		root->value = 11;
		check(Ctree_codec::encode_v2(tree, text) && !text.empty() &&
			Ctree_codec::decode_v2(text, decoded, &err, 1000000, &registry) &&
			Ctree_generic::equal(tree.root(0), decoded.root(0), nullptr, tree_match_all) &&
			Ctree_codec::decode_auto(text, auto_decoded, &err, 1000000, &registry) &&
			Ctree_generic::equal(tree.root(0), auto_decoded.root(0), nullptr, tree_match_all),
			"codec v2 encode/decode_v2/decode_auto roundtrip");
		check(Ctree_codec::encode_v2(decoded, text2) && text2 == text, "codec v2 canonical re-encode");
	}

	// 8) tree-db/2 roundtrip with payload overloads.
	{
		Ctree_db db;
		Ctree_db db2;
		long long root_id;
		long long child_id;
		long long udata_id;
		Udata u;
		std::string udata_text("udata");
		std::string text;
		std::string text2;
		std::string err;

		u = Udata();
		u.type = UdataType::std_string_ss;
		u.data.ss = &udata_text;
		u.len = 2;
		root_id = db.add_root(tree_payload::make_string("root"), "r");
		child_id = db.add_child(root_id, tree_payload::make_int(42), "n");
		udata_id = db.add_child(root_id, tree_payload::make_udata(u), "u", 1, 2);
		check(root_id == 1 && child_id == 2 && udata_id == 3 && db.size() == 3 &&
			db.validate() && db.payload_of(child_id) != nullptr &&
			db.payload_of(child_id)->as_int() == 42 &&
			db.payload_of(udata_id) != nullptr && db.payload_of(udata_id)->is_udata() &&
			db.payload_of(udata_id)->udata_len() == 2, "db payload overloads");
		check(db.serialize_v2(text) && !text.empty() &&
			db2.deserialize_auto(text, &err, 1000000, &registry) && db2.size() == 3 &&
			db2.validate() && db2.payload_of(1) != nullptr &&
			*db2.payload_of(1) == *db.payload_of(1) &&
			db2.payload_of(2) != nullptr && db2.payload_of(2)->as_int() == 42 &&
			db2.payload_of(3) != nullptr && db2.payload_of(3)->udata_len() == 2,
			"db v2 serialize_v2/deserialize_auto payload equality");
		check(db2.serialize_v2(text2) && text2 == text, "db v2 canonical re-encode");
	}
	check(g_point_alloc == g_point_free, "custom payload alloc/free balanced");
	std::printf("TREE_EXAMPLE pass=%d fail=%d\n", g_pass, g_fail);
	return (g_fail == 0) ? 0 : 1;
}
