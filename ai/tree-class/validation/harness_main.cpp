// ai/tree-class/validation/harness_main.cpp
// Self-contained behavioral smoke for src/tree: generic core, JSON/legacy
// round-trip, 4D snapshots, knowledge/domain/file/object/time builders, tree_db,
// and language-neutral code trees for all 23 profiles + unknown fallback.
#include "tree.h"
#include "time/timeline.h"
#include "time/timepoint.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#if WINDOWS_OS
#include <direct.h>
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace n_tree;
using namespace n_tree_db;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool cond, const std::string &name)
{
	if (cond) { ++g_pass; return; }
	++g_fail;
	std::cout << "FAIL: " << name << "\n";
}

static std::string read_text(const std::string &path)
{
	std::ifstream in(path.c_str(), std::ios::binary);
	std::ostringstream out;
	char buf[4096];
	if (!in.is_open()) return std::string();
	while (in.read(buf, sizeof(buf)) || in.gcount() > 0) out.write(buf, (std::streamsize)in.gcount());
	return out.str();
}

static bool write_text(const std::string &path, const std::string &text)
{
	std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
	if (!out.is_open()) return false;
	out << text;
	out.close();
	return out ? true : false;
}

static std::string join_path(const std::string &a, const std::string &b)
{
	if (a.empty()) return b;
	char c = a[a.size() - 1];
	if (c == '/' || c == '\\') return a + b;
#if WINDOWS_OS
	return a + "\\" + b;
#else
	return a + "/" + b;
#endif
}

static bool mkdir_p(const std::string &path)
{
#if WINDOWS_OS
	return _mkdir(path.c_str()) == 0 || errno == EEXIST;
#else
	return mkdir(path.c_str(), 0755) == 0 || errno == EEXIST;
#endif
}

static void rm_rf(const std::string &path)
{
#if !WINDOWS_OS
	DIR *d = opendir(path.c_str());
	if (d != nullptr)
	{
		struct dirent *e;
		while ((e = readdir(d)) != nullptr)
		{
			if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
			rm_rf(join_path(path, e->d_name));
		}
		closedir(d);
		rmdir(path.c_str());
	}
	else
	{
		unlink(path.c_str());
	}
#else
	(void)path;
#endif
}

static std::string temp_dir(const char *tag)
{
#if WINDOWS_OS
	std::string p = std::string("C:\\tmp\\") + tag;
	mkdir_p(p);
	return p;
#else
	char tmpl[128];
	snprintf(tmpl, sizeof(tmpl), "/tmp/iwant_tree_%s_XXXXXX", tag);
	char *p = mkdtemp(tmpl);
	return p ? std::string(p) : std::string("/tmp/iwant_tree_fallback");
#endif
}

static bool has(const Ctree &t, const std::string &kind, const std::string &name)
{
	return t.find(kind, name) != nullptr;
}

static size_t count_kind(const Ctree &t, const std::string &kind)
{
	return t.find_all(kind, "").size();
}

//------------------------------------------------------------ legacy API
static void test_legacy_nodes()
{
	tree_node root("Root", "root");
	tree_node child("Child", "c1");
	tree_node grand("Leaf", "g1");
	root += &child;
	child += &grand;
	check(root.sub_node_count() == 1, "legacy: root has one child");
	check(child.parent == &root, "legacy: parent pointer");
	check(grand.parent == &child, "legacy: grandchild parent");

	Ctree tree;
	tree += &root;
	check(tree.node_count() == 3, "legacy: Ctree traversal counts all nodes");
	check(tree.traversal(&tree, nullptr) == 3, "legacy: Ctree::traversal returns count");
	check(root.traversal(&root, nullptr) == 3, "legacy: tree_node::traversal recurses");
	check(tree.root(0) == &root, "legacy: root(0)");
	check(tree.validate() == 0, "legacy: stack tree validates");
}

//------------------------------------------------------------ generic core
static void test_generic_tree()
{
	Ctree t("KnowledgeTree", "generic");
	tree_node *r = t.create_root("Root", "r");
	tree_node *a = t.create_node(r, "Class", "A");
	tree_node *f = t.create_node(a, "Function", "f");
	tree_node *p = t.create_node(f, "Parameter", "x", "int");
	tree_node *b = t.create_node(r, "Class", "B");
	check(t.node_count() == 5, "generic: node count");
	check(t.height() == 4, "generic: height");
	check(t.leaf_count() == 2, "generic: leaf count");
	check(p->depth() == 3 && p->root() == r, "generic: depth/root");
	check(p->path() == "Root r/Class A/Function f/Parameter x", "generic: path");
	check(f->is_ancestor_of(p), "generic: ancestor query");
	check(t.find("Function", "f") == f, "generic: find");
	check(t.find_all("Class", "").size() == 2, "generic: find_all");
	check(t.find_contains("Function", "f").size() == 1, "generic: find_contains");
	check(t.node_at_path("Root r/Class A/Function f") == f, "generic: node_at_path");
	check(t.find_by_id(f->node_id) == f, "generic: find_by_id");

	p->set_attr("type", "int");
	p->set_time(10, 20, 30);
	p->set_space(1.5, 2.5, 3.5);
	p->uuid = "node-x";
	check(p->get_attr("type") == "int", "generic: attr get");
	check(p->has_attr("type"), "generic: attr has");

	std::vector<tree_node *> pre = t.preorder();
	std::vector<tree_node *> post = t.postorder();
	std::vector<tree_node *> bfs = t.breadth_first();
	check(pre.size() == 5 && pre.front() == r, "generic: preorder");
	check(post.size() == 5 && post.back() == r, "generic: postorder");
	check(bfs.size() == 5 && bfs[0] == r && bfs[2] == b && bfs[4] == p, "generic: breadth-first order");
	check(t.find_by_uuid("node-x") == p, "generic: find_by_uuid");

	//cycle rejection
	r->add_sub_node(a->child(0));
	check(t.node_count() == 5, "generic: cycle rejected");
	check(t.validate() == 0, "generic: validate after cycle attempt");

	//clone + copy
	Ctree copy;
	check(t.clone(copy) == 0 && copy.node_count() == 5, "generic: clone");
	check(copy.find("Parameter", "x") != nullptr, "generic: clone content");
	Ctree assigned;
	assigned = t;
	check(assigned.node_count() == 5 && assigned.find("Class", "A") != nullptr, "generic: copy assignment");
	Ctree copied(t);
	check(copied.node_count() == 5, "generic: copy ctor");

	//tokens/diagnostics/source/JSON round-trip
	t.source_text = "class A { int x; }";
	t.language = "cpp";
	CtreeToken tok;
	tok.kind = (int)CtreeTokenKind::keyword;
	tok.text = "class";
	tok.line = 1; tok.col = 1; tok.end_line = 1; tok.end_col = 6; tok.offset = 0; tok.length = 5;
	t.tokens.push_back(tok);
	CtreeDiagnostic diag;
	diag.severity = "warning"; diag.code = "demo"; diag.message = "hello \"json\"\\";
	diag.line = 2; diag.col = 3;
	t.diagnostics.push_back(diag);
	std::string json = t.to_json(true, true, true);
	Ctree fromjson;
	std::string err;
	check(fromjson.from_json(json, &err) == 0, "generic: from_json(" + err + ")");
	check(fromjson.node_count() == 5, "generic: JSON node count");
	check(fromjson.tokens.size() == 1 && fromjson.tokens[0].text == "class", "generic: JSON tokens");
	check(fromjson.diagnostics.size() == 1 && fromjson.diagnostics[0].message == diag.message, "generic: JSON diagnostics");
	check(fromjson.source_text == t.source_text, "generic: JSON source");
	tree_node *np = fromjson.find("Parameter", "x");
	check(np != nullptr && np->role == p->role && np->line == p->line && np->token_begin == p->token_begin,
		"generic: JSON spans/roles");
	check(np != nullptr && np->start_time == 10 && np->end_time == 30 && std::fabs(np->x - 1.5) < 1e-9,
		"generic: JSON time/space");
	check(fromjson.validate() == 0, "generic: JSON tree validates");
	check(t.to_text().find("Function f") != std::string::npos, "generic: to_text");
	check(t.to_dot().find("digraph tree") != std::string::npos, "generic: to_dot");

	//snapshot_at: node time filtering + inactive container
	Ctree timeline;
	tree_node *tr = timeline.create_root("Root", "r");
	tree_node *c1 = timeline.create_node(tr, "Event", "early");
	tree_node *c2 = timeline.create_node(tr, "Event", "late");
	tree_node *c2c = timeline.create_node(c2, "Event", "late-child");
	c1->set_time(0, 0, 10);
	c2->set_time(20, 25, 30);
	c2c->set_time(20, 25, 30);
	Ctree snap;
	check(timeline.snapshot_at(5, snap) == 0, "snapshot: call at 5");
	check(snap.find("Event", "early") != nullptr && snap.find("Event", "late") == nullptr,
		"snapshot: time filter at 5");
	check(snap.attrs["snapshot_time"] == "5", "snapshot: metadata");
	check(timeline.snapshot_at(25, snap) == 0, "snapshot: call at 25");
	check(snap.find("Event", "late") != nullptr && snap.find("Event", "late-child") != nullptr,
		"snapshot: late branch present at 25");
	check(snap.find("Event", "early") == nullptr, "snapshot: early branch absent at 25");

	//merge
	Ctree merged;
	merged.create_root("Root", "m");
	check(merged.merge(t, true) == 0, "generic: merge");
	check(merged.node_count() > 5, "generic: merge content");

	//legacy code_tree/1 conversion
	std::string legacy = "{\"schema\":\"code_tree/1\",\"language\":\"cpp\",\"nodes\":["
		"{\"kind\":\"Module\",\"name\":\"module\",\"type\":\"cpp\",\"value\":\"\",\"path\":\"Module module\",\"line\":0,\"col\":0,\"parent\":-1,\"kids\":[1]},"
		"{\"kind\":\"Class\",\"name\":\"Demo\",\"type\":\"class\",\"value\":\"\",\"path\":\"Module module/Class Demo\",\"line\":2,\"col\":1,\"parent\":0,\"kids\":[2]},"
		"{\"kind\":\"Function\",\"name\":\"add\",\"type\":\"int\",\"value\":\"\",\"path\":\"Module module/Class Demo/Function add\",\"line\":3,\"col\":5,\"parent\":1,\"kids\":[]}]}";
	Ctree leg;
	check(leg.from_json(legacy, &err) == 0, "legacy: from_json(" + err + ")");
	check(leg.kind == "CodeTree" && leg.language == "cpp", "legacy: metadata");
	check(leg.node_count() == 3 && leg.find("Function", "add") != nullptr, "legacy: structure");
	check(leg.to_legacy_json().find("\"schema\":\"code_tree/1\"") != std::string::npos, "legacy: export schema");

	//invalid / malformed JSON
	Ctree bad;
	check(bad.from_json("{not-json", &err) != 0, "generic: invalid JSON rejected");

	//validate catches a corrupted parent link
	{
		Ctree broken;
		tree_node *br = broken.create_root("Root", "r");
		tree_node *bc = broken.create_node(br, "Child", "c");
		bc->parent = nullptr;
		std::string verr;
		check(broken.validate(&verr) != 0, "generic: validate detects parent mismatch");
	}
}

//------------------------------------------------------------ spec parser
static void test_spec()
{
	CtreeSpec spec;
	std::string err;
	std::string text =
		"# comment\n"
		"tree PowerTree pwr\n"
		"attr board=demo\n"
		"node src parent= kind=PowerSource name=vsys value=5V voltage_mv=5000\n"
		"node rail parent=src kind=PowerRail name=vdd_core voltage_mv=900 rail_enabled=1\n"
		"node load parent=rail name=cpu power_mw=1200 x=1.5 y=2 z=-3 start=10 at=20 end=30\n";
	check(ctree_spec_parse_text(text, spec, &err) == 0, "spec: parse(" + err + ")");
	check(spec.kind == "PowerTree" && spec.name == "pwr" && spec.nodes.size() == 3, "spec: header/nodes");
	check(spec.nodes[2].x == 1.5 && spec.nodes[2].start_time == 10 && spec.nodes[2].end_time == 30, "spec: metadata");
	check(spec.nodes[1].attrs["rail_enabled"] == "1", "spec: attr");

	{
		CtreeSpec bad;
		check(ctree_spec_parse_text("node a parent=missing\n", bad, &err) != 0, "spec: missing parent rejected");
	}
	{
		CtreeSpec bad;
		std::string up = "tree T t\nnode a parent=b\nnode b parent=a\n";
		check(ctree_spec_parse_text(up, bad, &err) != 0, "spec: cycle rejected");
	}
	{
		CtreeSpec bad;
		std::string dup = "tree T t\nnode a\nnode a\n";
		check(ctree_spec_parse_text(dup, bad, &err) != 0, "spec: duplicate id rejected");
	}
}

//------------------------------------------------------------ knowledge/domain
static void test_knowledge_and_domain()
{
	CtreeSpec spec;
	std::string err;
	check(ctree_spec_parse_text("tree KnowledgeTree kb\nattr owner=tree\nnode root1 kind=Topic name=tree\n"
		"node c1 parent=root1 kind=Entry name=core value=foundation\n"
		"node c2 parent=c1 name=leaf value=42 x=2 start=5 end=9\n", spec, &err) == 0, "knowledge: spec parse");
	Ctree kt;
	check(kt.build_knowledge_tree(spec) == 0, "knowledge: build");
	check(kt.kind == "KnowledgeTree" && kt.node_count() == 4, "knowledge: shape");
	check(kt.find("Entry", "core") != nullptr && kt.find("Entry", "core")->value == "foundation", "knowledge: value");
	check(kt.root()->attrs["owner"] == "tree", "knowledge: root attr propagated");
	tree_node *leaf = kt.find("Node", "leaf");
	check(leaf != nullptr && leaf->start_time == 5 && leaf->end_time == 9 && std::fabs(leaf->x - 2) < 1e-9,
		"knowledge: time/space");

	Ctree outline;
	check(outline.build_from_outline("# World\n## Physics\n- [Law] Newton: F=ma\n- Energy: E=mc2\n### Quantum\n"
		"  - Superposition\n## Biology\n  - Cell\n", CtreeBuildOptions()) == 0, "knowledge: outline build");
	check(outline.find("Heading", "World") != nullptr, "knowledge: heading");
	check(outline.find("Law", "Newton") != nullptr, "knowledge: [Kind] and value split");
	check(outline.find("Law", "Newton")->value == "F=ma", "knowledge: outline value");
	check(outline.find("Item", "Superposition") != nullptr, "knowledge: nested item");
	check(outline.find("Item", "Cell")->parent != nullptr && outline.find("Item", "Cell")->parent->name == "Biology",
		"knowledge: heading hierarchy");

	Ctree paths;
	std::vector<std::string> list;
	list.push_back("ai/kb/47-tree=Tree KB");
	list.push_back("ai/kb/48-code=Code KB");
	list.push_back("ai/tree/src=Tree source");
	check(paths.build_from_paths(list) == 0, "knowledge: paths build");
	check(paths.find("Leaf", "47-tree") != nullptr && paths.find("Leaf", "47-tree")->value == "Tree KB",
		"knowledge: paths leaf value");
	check(paths.find("Topic", "kb") != nullptr && paths.find("Topic", "ai") != nullptr, "knowledge: path merge/topics");

	//domain trees
	{
		CtreeSpec d;
		check(ctree_spec_parse_text("tree PowerTree board\nattr board=evb\n"
			"node vsys kind=PowerSource voltage_mv=5000\n"
			"node vdd parent=vsys kind=PowerRail voltage_mv=900\n"
			"node cpu parent=vdd kind=PowerLoad power_mw=1200\n", d, &err) == 0, "domain: power spec");
		Ctree pt;
		check(pt.build_power_tree(d) == 0, "domain: power build");
		check(pt.kind == "PowerTree" && pt.find("PowerSource", "vsys") != nullptr, "domain: power nodes");
		check(pt.find("PowerLoad", "cpu")->role == "child" && pt.find("PowerRail", "vdd")->role == "child" &&
			pt.find("PowerSource", "vsys")->role == "domain", "domain: power roles");
		check(pt.diagnostics.empty(), "domain: valid power attrs no diagnostics");
	}
	{
		CtreeSpec d;
		ctree_spec_parse_text("node pll kind=ClockPll frequency_hz=abc\nnode div parent=pll kind=ClockDivider frequency_hz=-5\n", d, &err);
		Ctree ct;
		check(ct.build_clock_tree(d) == 0, "domain: clock build");
		check(ct.find("ClockPll", "pll") != nullptr && ct.diagnostics.size() >= 2, "domain: clock invalid attrs warned");
	}
	{
		CtreeSpec d;
		ctree_spec_parse_text("node rst kind=ResetSource polarity=sideways\nnode core parent=rst kind=ResetTarget sequence=x\n", d, &err);
		Ctree rt;
		check(rt.build_reset_tree(d) == 0 && rt.kind == "ResetTree", "domain: reset build");
		check(rt.diagnostics.size() >= 2, "domain: reset polarity/sequence warned");
	}
	{
		CtreeSpec d;
		ctree_spec_parse_text("node rail kind=VoltageRail nominal_mv=3300 min_mv=3500 max_mv=3000\n", d, &err);
		Ctree vt;
		check(vt.build_voltage_tree(d) == 0 && vt.kind == "VoltageTree", "domain: voltage build");
		check(vt.diagnostics.size() >= 1, "domain: voltage min>max warned");
	}
	{
		CtreeSpec d;
		ctree_spec_parse_text("node a kind=Custom\nnode b parent=a kind=Custom\n", d, &err);
		Ctree gt;
		check(gt.build_from_spec(d) == 0 && gt.kind == "DomainTree", "domain: generic spec build");
	}
}

//------------------------------------------------------------ file/source
static void test_file_builder()
{
	std::string root = temp_dir("files");
	std::string src = join_path(root, "src");
	std::string sub = join_path(src, "sub");
	std::string docs = join_path(root, "docs");
	std::string data = join_path(root, "data");
	std::string empty = join_path(root, "empty");
	std::string git = join_path(root, ".git");
	mkdir_p(root); mkdir_p(src); mkdir_p(sub); mkdir_p(docs); mkdir_p(data); mkdir_p(empty); mkdir_p(git);
	const std::string a_cpp_src = "int add(int a, int b) { return a + b; }\n";
	write_text(join_path(src, "a.cpp"), a_cpp_src);
	write_text(join_path(sub, "b.py"), "def add(a, b):\n    return a + b\n");
	write_text(join_path(docs, "readme.md"), "# Readme\n");
	write_text(join_path(data, "blob.bin"), "\x01\x02\x03");
	write_text(join_path(git, "config"), "[core]\n");
#if !WINDOWS_OS
	symlink(src.c_str(), join_path(root, "linkdir").c_str());
#endif

	Ctree ft;
	CtreeBuildOptions opt;
	check(ft.build_file_tree(root, opt) == 0, "file: build file tree");
	check(ft.kind == "FileTree" && ft.root() != nullptr, "file: kind/root");
	check(ft.find("Directory", "src") != nullptr && ft.find("File", "a.cpp") != nullptr, "file: entries");
	check(ft.find("Directory", "empty") != nullptr, "file: empty dir included");
	check(ft.find("Directory", ".git") != nullptr && ft.find("File", "config") != nullptr, "file: hidden dirs included");
	tree_node *af = ft.find("File", "a.cpp");
	check(af != nullptr && af->attrs["ext"] == "cpp" &&
		af->attrs["size"] == std::to_string((unsigned long long)a_cpp_src.size()), "file: metadata");
#if !WINDOWS_OS
	check(ft.find("Symlink", "linkdir") != nullptr, "file: symlink leaf");
#endif
	{
		//deterministic order: directories first (sorted), then files (sorted)
		tree_node *r = ft.root();
		bool dirs_first = true;
		bool seen_file = false;
		for (size_t i = 0; i < r->sub_node_count(); ++i)
		{
			tree_node *c = r->child(i);
			if (c->kind == "File") seen_file = true;
			else if (c->kind == "Directory" && seen_file) dirs_first = false;
		}
		check(dirs_first, "file: directories-first deterministic order");
	}
	check(ft.validate() == 0, "file: tree validates");

	Ctree st;
	check(st.build_source_tree(root, opt) == 0, "source: build source tree");
	check(st.kind == "SourceTree", "source: kind");
	check(st.find("File", "a.cpp") != nullptr && st.find("File", "b.py") != nullptr, "source: source files kept");
	check(st.find("File", "readme.md") != nullptr, "source: markup kept");
	check(st.find("File", "blob.bin") == nullptr && st.find("File", "config") == nullptr, "source: binary/config dropped");
	check(st.find("Directory", ".git") == nullptr && st.find("Directory", "empty") == nullptr, "source: ignored/empty dirs pruned");
	check(st.find("Directory", "data") == nullptr, "source: data-only dir pruned");
	check(st.find("File", "a.cpp")->attrs["language"] == "cpp" &&
		st.find("File", "b.py")->attrs["language"] == "py", "source: language annotation");
	check(st.attrs["source_files"] == "3", "source: source file count");
	check(st.validate() == 0, "source: tree validates");

	Ctree single;
	check(single.build_source_tree(join_path(src, "a.cpp"), opt) == 0 &&
		single.find("File", "a.cpp") != nullptr, "source: single file root");
	Ctree missing;
	check(missing.build_file_tree(join_path(root, "no-such-dir"), opt) != 0, "file: missing path is an error");
	{
		Ctree limited;
		CtreeBuildOptions lo;
		lo.max_nodes = 3;
		check(limited.build_file_tree(root, lo) == 0, "file: max_nodes build");
		check(limited.attrs.count("truncated") == 1, "file: max_nodes truncation recorded");
	}
	{
		Ctree deep;
		CtreeBuildOptions dop;
		dop.max_depth = 1;
		check(deep.build_file_tree(root, dop) == 0, "file: max_depth build");
		check(deep.find("Directory", "sub") == nullptr, "file: max_depth respected");
	}
	rm_rf(root);
}

//------------------------------------------------------------ object/time
static Object *make_obj(const char *name, double x, double y, double z, long long st, long long at, long long en)
{
	Object *o = new Object();
	o->name = name;
	o->alias = name;
	o->package = "test";
	o->description = std::string("object ") + name;
	o->start_time = (time_t)st;
	o->at_time = (time_t)at;
	o->end_time = (time_t)en;
	o->coord.x = x; o->coord.y = y; o->coord.z = z;
	o->action = 7;
	o->priority = 3;
	o->count = 2;
	return o;
}

static void test_object_and_time()
{
	Object *a = make_obj("A", 1, 2, 3, 100, 150, 200);
	Object *b = make_obj("B", 4, 5, 6, 110, 160, 210);
	Object *c = make_obj("C", 7, 8, 9, 120, 170, 220);
	Object *d = make_obj("D", 0, 0, 0, 0, 0, 0);
	Object *e = make_obj("E", 0, 0, 0, 0, 0, 0);
	a->addMe(b);
	a->addMe(c);
	b->addMe(d);
	b->addMe(e);
	d->addMe(a);//cycle back to root
	c->addMe(b);//shared child -> ObjectRef
	{
		Orelation *rel = new Orelation();
		rel->type = RelationType::code;
		a->l_relation.push_back(new ObjectRelation(c, rel));
	}

	Ctree ot;
	CtreeBuildOptions opt;
	opt.include_relations = true;
	check(ot.build_object_tree(a, opt) == 0, "object: build");
	check(ot.kind == "ObjectTree" && ot.root() != nullptr, "object: kind/root");
	tree_node *na = ot.find("Object", "A");
	tree_node *nb = ot.find("Object", "B");
	tree_node *nd = ot.find("Object", "D");
	check(na != nullptr && na->object == a && na->name == "A", "object: live pointer/name");
	check(na != nullptr && na->start_time == 100 && na->end_time == 200 &&
		std::fabs(na->x - 1) < 1e-9 && std::fabs(na->z - 3) < 1e-9, "object: 4D fields");
	check(na != nullptr && !na->object_uuid.empty() && na->attrs["action"] == "7", "object: uuid/attrs");
	check(nb != nullptr && nb->parent == na && nb->attrs["family_index"] == "0", "object: family order");
	check(nd != nullptr && nd->parent == nb, "object: nested family");
	check(count_kind(ot, "ObjectRef") >= 2, "object: cycles/shared children become ObjectRef");
	check(count_kind(ot, "Relation") == 1, "object: relation node included");
	tree_node *rn = ot.find("Relation", "code");
	check(rn != nullptr && rn->attrs["target_name"] == "C" && rn->attrs["target_uuid"] == c->my_uuid(),
		"object: relation target snapshot");
	check(ot.validate() == 0, "object: tree validates");
	{
		Ctree no_rel;
		check(no_rel.build_object_tree(a) == 0 && count_kind(no_rel, "Relation") == 0, "object: relations optional");
	}
	{
		Ctree shallow;
		CtreeBuildOptions dop;
		dop.max_depth = 1;
		check(shallow.build_object_tree(a, dop) == 0 && shallow.find("Object", "D") == nullptr,
			"object: max_depth");
		check(shallow.find("Object", "B") != nullptr, "object: max_depth keeps direct children");
	}
	{
		Ctree limited;
		CtreeBuildOptions lop;
		lop.max_nodes = 3;
		check(limited.build_object_tree(a, lop) == 0 && limited.attrs.count("truncated") == 1,
			"object: max_nodes truncation");
	}

	//time tree
	{
		Ctimeline timeline;
		timeline.origin.timer = 0;
		timeline.origin.time_scale = Etime_scale::second;
		TimePoint *t2 = new TimePoint();
		t2->timer = 200;
		t2->status = Etime_orientation::future;
		t2->time_scale = Etime_scale::day;
		t2->add(b);
		TimePoint *t1 = new TimePoint();
		t1->timer = 100;
		t1->status = Etime_orientation::past;
		t1->add(a);
		t1->add(c);
		timeline.add(t2);
		timeline.add(t1);
		Ctree tt;
		check(tt.build_timeline_tree(&timeline) == 0, "time: build timeline");
		check(tt.kind == "TimeTree" && count_kind(tt, "TimePoint") == 2, "time: time points");
		std::vector<tree_node *> pts = tt.find_all("TimePoint", "");
		check(pts.size() == 2 && pts[0]->attrs["timer"] == "100" && pts[1]->attrs["timer"] == "200",
			"time: sorted by timer");
		check(pts[0]->attrs["status"] == "past" && pts[1]->attrs["status"] == "future", "time: status attr");
		check(count_kind(tt, "ObjectRef") == 3, "time: object refs");
		check(tt.find("ObjectRef", "A") != nullptr && tt.find("ObjectRef", "C") != nullptr, "time: object snapshots");
		check(tt.attrs["start_time"] == "100" && tt.attrs["end_time"] == "200", "time: span");
		check(tt.validate() == 0, "time: tree validates");
		delete t1;
		delete t2;
	}

	//world tree
	{
		Ctree s1, s2;
		CtreeBuildOptions o1;
		check(s1.build_object_tree(a, o1) == 0, "world: snapshot1 build");
		CtreeSpec spec;
		std::string err;
		ctree_spec_parse_text("tree ObjectTree w\nnode n1 kind=Object name=A\nnode n2 parent=n1 kind=Object name=B\n", spec, &err);
		check(s2.build_from_spec(spec) == 0, "world: snapshot2 build");
		Ctree w;
		std::vector<Ctree *> snaps;
		std::vector<long long> times;
		snaps.push_back(&s1);
		snaps.push_back(&s2);
		times.push_back(1000);
		times.push_back(2000);
		check(w.build_world_tree(snaps, times) == 0, "world: build");
		check(w.kind == "WorldTree" && count_kind(w, "Snapshot") == 2, "world: snapshots");
		tree_node *sn1 = w.find("Snapshot", "t=1000");
		tree_node *sn2 = w.find("Snapshot", "t=2000");
		check(sn1 != nullptr && sn2 != nullptr, "world: time labels");
		check(sn1 != nullptr && sn1->sub_node_count() == 1 && sn1->at_time == 1000, "world: snapshot1 content/time");
		check(sn2 != nullptr && sn2->sub_node_count() == 1 && sn2->at_time == 2000, "world: snapshot2 content/time");
		check(w.validate() == 0, "world: validates");
	}

	delete e; delete d; delete c; delete b; delete a;
}

//------------------------------------------------------------ tree_db
static void test_tree_db()
{
	Ctree t("KnowledgeTree", "db");
	tree_node *r = t.create_root("Root", "r");
	t.create_node(r, "Item", "x", "1");
	Ctree_db db;
	check(db.put("t1", t) == 0, "db: put");
	check(db.has("t1") && db.count() == 1, "db: has/count");
	check(db.put("t1", t) == 0, "db: second put");
	Ctree got;
	check(db.get("t1", got) == 0 && got.node_count() == 2, "db: get");
	check(db.entries["t1"].version == 2, "db: version increments");
	std::string path = join_path(temp_dir("db"), "trees.json");
	check(db.save(path) == 0, "db: save");
	Ctree_db db2;
	std::string err;
	check(db2.load(path, &err) == 0, "db: load(" + err + ")");
	check(db2.has("t1") && db2.get("t1", got) == 0 && got.find("Item", "x") != nullptr, "db: roundtrip content");
	check(db2.entries["t1"].version == 2 && db2.entries["t1"].kind == "KnowledgeTree", "db: metadata");
	check(db2.remove("t1") == 0 && !db2.has("t1"), "db: remove");
	check(db2.get("missing", got) != 0, "db: missing id");
	rm_rf(path.substr(0, path.find_last_of('/')));
}

//------------------------------------------------------------ code interpreter readiness
static double eval_expr(tree_node *n, std::map<std::string, double> &env, bool &ok)
{
	ok = true;
	if (n == nullptr) { ok = false; return 0; }
	if (n->kind == "Literal")
	{
		const std::string &v = n->value;
		char *end = nullptr;
		double d = strtod(v.c_str(), &end);
		if (end != v.c_str() && *end == '\0') return d;
		if (v == "true") return 1;
		if (v == "false") return 0;
		ok = false;
		return 0;
	}
	if (n->kind == "Identifier")
	{
		std::map<std::string, double>::const_iterator it = env.find(n->name);
		if (it == env.end()) { ok = false; return 0; }
		return it->second;
	}
	if (n->kind == "Paren")
	{
		if (n->sub_node_count() == 0) { ok = false; return 0; }
		return eval_expr(n->child(0), env, ok);
	}
	if (n->kind == "Unary")
	{
		bool sub_ok = true;
		double v = eval_expr(n->child(0), env, sub_ok);
		if (!sub_ok) { ok = false; return 0; }
		std::string op = n->get_attr("operator");
		if (op == "-") return -v;
		if (op == "+") return v;
		if (op == "!") return v == 0 ? 1 : 0;
		ok = false;
		return 0;
	}
	if (n->kind == "Assign")
	{
		bool sub_ok = true;
		double v = eval_expr(n->child(1), env, sub_ok);
		if (!sub_ok || n->sub_node_count() < 2) { ok = false; return 0; }
		tree_node *target = n->child(0);
		if (target->kind != "Identifier") { ok = false; return 0; }
		env[target->name] = v;
		return v;
	}
	if (n->kind == "Binary")
	{
		bool lok = true, rok = true;
		double a = eval_expr(n->child(0), env, lok);
		double b = eval_expr(n->child(1), env, rok);
		if (!lok || !rok) { ok = false; return 0; }
		std::string op = n->get_attr("operator");
		if (op == "+") return a + b;
		if (op == "-") return a - b;
		if (op == "*") return a * b;
		if (op == "/") { if (b == 0) { ok = false; return 0; } return a / b; }
		if (op == "%") { if (b == 0) { ok = false; return 0; } return std::fmod(a, b); }
		if (op == "==") return a == b ? 1 : 0;
		if (op == "!=") return a != b ? 1 : 0;
		if (op == "<") return a < b ? 1 : 0;
		if (op == ">") return a > b ? 1 : 0;
		if (op == "<=") return a <= b ? 1 : 0;
		if (op == ">=") return a >= b ? 1 : 0;
		ok = false;
		return 0;
	}
	if (n->kind == "Ternary")
	{
		bool cok = true;
		double c = eval_expr(n->child(0), env, cok);
		if (!cok) { ok = false; return 0; }
		return eval_expr(n->child(c != 0 ? 1 : 2), env, ok);
	}
	ok = false;
	return 0;
}

static void test_expression_and_interpreter_readiness()
{
	struct Sample { const char *lang; const char *source; };
	Sample samples[] = {
		{ "cpp", "int x = 1 + 2 * 3;\n" },
		{ "py", "x = 1 + 2 * 3\n" },
		{ "js", "const x = 1 + 2 * 3;\n" },
		{ "ruby", "x = 1 + 2 * 3\n" },
		{ "lua", "local x = 1 + 2 * 3\n" },
		{ "java", "class A { void f() { int x = 1 + 2 * 3; } }\n" },
		{ nullptr, nullptr }
	};
	for (int i = 0; samples[i].lang; ++i)
	{
		Ctree t;
		check(t.build_code_text(samples[i].source, samples[i].lang) == 0, std::string("interp: build ") + samples[i].lang);
		tree_node *var = t.find("Variable", "x");
		std::map<std::string, double> env;
		bool ok = false;
		double v = 0;
		if (var != nullptr && var->sub_node_count() > 0) v = eval_expr(var->child(0), env, ok);
		check(var != nullptr && ok && std::fabs(v - 7.0) < 1e-9,
			std::string("interp: evaluate expression tree for ") + samples[i].lang);
	}
	{
		Ctree t;
		check(t.build_code_text("x = (1 + 2) * 3\n", "py") == 0, "interp: paren build");
		tree_node *var = t.find("Variable", "x");
		std::map<std::string, double> env;
		bool ok = false;
		double v = (var && var->sub_node_count() > 0) ? eval_expr(var->child(0), env, ok) : 0;
		check(ok && std::fabs(v - 9.0) < 1e-9, "interp: paren precedence");
	}
}

//------------------------------------------------------------ code builder samples
static void test_code_samples(const std::string &samples_dir)
{
	struct Expect { const char *file; const char *lang; };
	Expect expected[] = {
		{ "sample.c", "c" }, { "sample.cpp", "cpp" }, { "sample.java", "java" }, { "sample.php", "php" },
		{ "sample.py", "py" }, { "sample.js", "js" }, { "sample.ts", "ts" }, { "sample.cs", "cs" },
		{ "sample.go", "go" }, { "sample.rs", "rs" }, { "sample_objc.m", "objc" }, { "sample.swift", "swift" },
		{ "sample.kt", "kotlin" }, { "sample.rb", "ruby" }, { "sample.pl", "perl" }, { "sample.lua", "lua" },
		{ "sample.sh", "sh" }, { "sample.scala", "scala" }, { "sample.dart", "dart" }, { "sample.r", "r" },
		{ "sample_matlab.mlx", "matlab" }, { "sample.groovy", "groovy" }, { "sample.sql", "sql" },
		{ "sample_unknown.xyz", "generic" }, { nullptr, nullptr }
	};
	for (int i = 0; expected[i].file; ++i)
	{
		std::string path = join_path(samples_dir, expected[i].file);
		Ctree t;
		int rc = t.build_code_tree(path);
		std::string tag = std::string("code: ") + expected[i].file;
		check(rc == 0, tag + " builds");
		check(t.kind == "CodeTree" && t.language == expected[i].lang, tag + " language");
		check(t.root() != nullptr && t.root()->kind == "Module", tag + " module root");
		check(t.tokens.size() > 1 && t.node_count() > 1, tag + " tokens/nodes");
		check(t.validate() == 0, tag + " validates");
		check(t.source_text.size() == read_text(path).size(), tag + " retains source");
		if (std::string(expected[i].lang) == "generic")
		{
			check(!t.diagnostics.empty() && t.diagnostics[0].code == "unknown-language", tag + " generic diagnostic");
			check(count_kind(t, "Class") == 0 && count_kind(t, "Function") == 0 &&
				count_kind(t, "Variable") == 0 && count_kind(t, "Import") == 0,
				tag + " no guessed declarations");
		}
		else
		{
			bool errors = false;
			for (size_t d = 0; d < t.diagnostics.size(); ++d)
				if (t.diagnostics[d].severity == "error") errors = true;
			check(!errors, tag + " no error diagnostics");
		}
		//span/token invariants
		{
			bool spans_ok = true;
			std::vector<tree_node *> all = t.preorder();
			for (size_t n = 0; n < all.size(); ++n)
			{
				tree_node *x = all[n];
				if (x->token_begin >= 0)
				{
					if (x->token_end < x->token_begin || x->token_end >= (int)t.tokens.size()) spans_ok = false;
					else
					{
						size_t off = t.tokens[(size_t)x->token_begin].offset;
						size_t end_off = t.tokens[(size_t)x->token_end].offset + t.tokens[(size_t)x->token_end].length;
						if (x->offset != off || x->length != end_off - off) spans_ok = false;
					}
				}
			}
			check(spans_ok, tag + " spans match tokens");
			bool tokens_ok = true;
			for (size_t k = 1; k < t.tokens.size(); ++k)
			{
				if (t.tokens[k].offset < t.tokens[k - 1].offset) tokens_ok = false;
				if (t.tokens[k].offset + t.tokens[k].length > t.source_text.size()) tokens_ok = false;
			}
			check(tokens_ok, tag + " token offsets monotonic");
		}
	}

	//semantic checks per language
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.cpp"));
		check(has(t, "Namespace", "app") && has(t, "Class", "Greeter"), "cpp: namespace/class");
		check(has(t, "Constructor", "Greeter") && has(t, "Destructor", "~Greeter"), "cpp: ctor/dtor");
		check(has(t, "Function", "add") && has(t, "Function", "main"), "cpp: functions");
		check(has(t, "Import", "<iostream>") && count_kind(t, "Comment") >= 1, "cpp: import/comment");
		tree_node *add = t.find("Function", "add");
		check(add != nullptr && add->find("Parameter", "a") != nullptr && add->find("Parameter", "b") != nullptr,
			"cpp: params");
		check(add != nullptr && add->find("If", "if") != nullptr && add->find("If", "if")->find("Else", "else") != nullptr,
			"cpp: if/else");
		check(add != nullptr && add->find("Variable", "sum") != nullptr, "cpp: local variable");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.py"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "__init__"), "py: class/ctor");
		check(has(t, "Function", "add") && has(t, "Function", "main"), "py: functions");
		check(has(t, "Docstring", "") && has(t, "Import", "os"), "py: docstring/import");
		tree_node *add = t.find("Function", "add");
		check(add != nullptr && add->find("Parameter", "self") != nullptr && add->find("Variable", "total") != nullptr,
			"py: params/var");
		check(add != nullptr && add->find("If", "if") != nullptr && add->find("If", "if")->find("Else", "else") != nullptr,
			"py: if/else");
		check(count_kind(t, "Comment") >= 1, "py: comments");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.js"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "constructor"), "js: class/ctor");
		check(has(t, "Function", "greet") && has(t, "Function", "main"), "js: arrow/main");
		tree_node *g = t.find("Function", "greet");
		check(g != nullptr && g->get_attr("lambda") == "1" && g->find("Parameter", "name") != nullptr,
			"js: lambda/param");
		check(has(t, "Import", "fs"), "js: import");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.rb"));
		check(has(t, "Module", "App") && has(t, "Class", "Greeter"), "ruby: module/class");
		check(has(t, "Constructor", "initialize") && has(t, "Function", "add"), "ruby: methods");
		check(has(t, "Variable", "count") && has(t, "Variable", "@count"), "ruby: accessor/ivar");
		check(has(t, "If", "if"), "ruby: if");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.lua"));
		check(has(t, "Function", "M.add") && has(t, "Variable", "sum"), "lua: function/var");
		check(has(t, "For", "for") && has(t, "If", "if"), "lua: for/if");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.sh"));
		check(has(t, "Function", "greet"), "sh: function");
		check(has(t, "If", "if") && has(t, "For", "for") && has(t, "Case", "case"), "sh: if/for/case");
		check(count_kind(t, "CaseItem") == 2, "sh: case items");
		check(has(t, "Variable", "name"), "sh: variable");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample_objc.m"));
		tree_node *iface = t.find("Interface", "Greeter");
		check(iface != nullptr && iface->get_attr("bases") == "NSObject", "objc: interface/bases");
		check(has(t, "Implementation", "Greeter"), "objc: implementation");
		check(iface != nullptr && iface->find("Function", "initWithName:name") != nullptr, "objc: selector name");
		check(iface != nullptr && iface->find("Parameter", "name") != nullptr, "objc: parameter");
		check(iface != nullptr && iface->find("Variable", "name") != nullptr, "objc: property field");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.swift"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "init"), "swift: class/ctor");
		tree_node *add = t.find("Function", "add");
		check(add != nullptr && add->find("Parameter", "a") != nullptr && add->get_attr("returns") == "" &&
			add->type_name == "Int", "swift: params/return type");
		check(has(t, "Annotation", "@available"), "swift: annotation");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.java"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "Greeter") && has(t, "Function", "add"),
			"java: class/ctor/method");
		check(has(t, "Import", "java.util.List"), "java: import");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.go"));
		check(has(t, "Struct", "Greeter") && has(t, "Function", "Add") && has(t, "Function", "main"),
			"go: struct/functions");
		tree_node *add = t.find("Function", "Add");
		check(add != nullptr && add->find("Parameter", "a") != nullptr, "go: receiver method params");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.rs"));
		check(has(t, "Struct", "Greeter") && has(t, "Impl", "Greeter"), "rs: struct/impl");
		tree_node *st = t.find("Struct", "Greeter");
		check(st != nullptr && st->find("Variable", "count") != nullptr, "rs: struct field");
		check(has(t, "Function", "new") && has(t, "Function", "add") && has(t, "Function", "main"),
			"rs: functions");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.kt"));
		check(has(t, "Class", "Greeter") && has(t, "Function", "add") && has(t, "Function", "main"),
			"kotlin: class/functions");
		tree_node *g = t.find("Class", "Greeter");
		check(g != nullptr && g->find("Parameter", "name") != nullptr, "kotlin: primary ctor params");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.scala"));
		check(has(t, "Class", "Greeter") && has(t, "Object", "Main"), "scala: class/object");
		check(has(t, "Function", "add") && has(t, "Function", "main"), "scala: methods");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.php"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "__construct"), "php: class/ctor");
		check(has(t, "Variable", "$count") && has(t, "Function", "add"), "php: field/method");
		check(has(t, "Import", "DateTime"), "php: use");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.pl"));
		check(has(t, "Namespace", "Greeter") && has(t, "Function", "new") && has(t, "Function", "add"),
			"perl: package/subs");
		check(has(t, "Import", "strict"), "perl: use");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample_matlab.mlx"));
		check(has(t, "ClassDef", "Greeter") && has(t, "Properties", "properties") &&
			has(t, "Methods", "methods"), "matlab: classdef/properties/methods");
		check(has(t, "Constructor", "Greeter") && has(t, "Function", "add"), "matlab: ctor/method");
		check(has(t, "Variable", "Count"), "matlab: property");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.groovy"));
		check(has(t, "Class", "Greeter") && has(t, "Constructor", "Greeter") && has(t, "Function", "add"),
			"groovy: class/ctor/method");
		check(has(t, "Annotation", "") && count_kind(t, "Annotation") >= 1, "groovy: annotation");
	}
	{
		Ctree t;
		t.build_code_tree(join_path(samples_dir, "sample.sql"));
		check(has(t, "Select", "users") && has(t, "Create", "users"), "sql: select/create statements");
		check(count_kind(t, "Clause") >= 5 && count_kind(t, "Column") == 2, "sql: clauses/columns");
		check(has(t, "Update", "users") && has(t, "Insert", "users"), "sql: update/insert");
	}
}

//------------------------------------------------------------ code API / robustness
static void test_code_api_and_robustness()
{
	Ctree_code_builder builder;
	check(builder.languages().size() == 23, "code: 23 profiles");
	check(builder.supports("cpp") && builder.supports("python") && builder.supports("ruby"), "code: aliases");
	check(!builder.supports("brainfuck"), "code: unknown unsupported");
	check(builder.detect_language("x.py") == "py", "code: detect .py");
	check(builder.detect_language("x.m") == "objc", "code: detect .m as objc");
	check(builder.detect_language("", "#!/usr/bin/env python3\nprint(1)\n") == "py", "code: shebang python");
	check(builder.detect_language("", "#!/bin/bash\necho hi\n") == "sh", "code: shebang bash");
	check(builder.detect_language("x.xyz") == "generic", "code: unknown ext generic");
	check(builder.detect_language("x.xyz", "", "ruby") == "ruby", "code: explicit language");

	{
		Ctree t;
		check(t.build_code_text("int add(int a, int b) { return a + b; }\n", "cpp") == 0, "code: text cpp");
		tree_node *fn = t.find("Function", "add");
		check(fn != nullptr && fn->find("Parameter", "a") != nullptr && fn->find("Return", "return") != nullptr,
			"code: text function/params/return");
		check(t.source_slice(fn).find("int add") != std::string::npos, "code: source slice");
		check(t.token_text(0, 0) == "int", "code: token_text");
		std::string json = t.to_json(true, true, true);
		Ctree t2;
		std::string err;
		check(t2.from_json(json, &err) == 0 && t2.node_count() == t.node_count() && t2.tokens.size() == t.tokens.size(),
			"code: JSON round-trip with tokens");
		check(t2.find("Function", "add") != nullptr, "code: JSON function preserved");
		check(t.to_legacy_json().find("\"kind\":\"Module\"") != std::string::npos, "code: legacy export");
	}
	{
		Ctree t;
		check(t.build_code_text("", "cpp") == 0, "code: empty source builds root");
		check(t.root() != nullptr && t.root()->kind == "Module" && t.node_count() == 1, "code: empty root only");
	}
	{
		Ctree t;
		check(t.build_code_text("const char *s = \"unterminated;\nint x = 1;\n", "cpp") == 0,
			"code: unterminated string does not fail");
		bool diag = false;
		for (size_t i = 0; i < t.diagnostics.size(); ++i)
			if (t.diagnostics[i].code == "unterminated-string") diag = true;
		check(diag, "code: unterminated-string diagnostic");
		check(t.validate() == 0, "code: malformed tree valid");
	}
	{
		Ctree t;
		check(t.build_code_text("widget Foo { action run(a) { if (a) { return a; } } }\n", "brainfuck") == 0,
			"code: explicit unknown language builds generic");
		bool unk = false;
		for (size_t i = 0; i < t.diagnostics.size(); ++i)
			if (t.diagnostics[i].code == "unknown-language") unk = true;
		check(unk && count_kind(t, "Class") == 0 && count_kind(t, "Function") == 0,
			"code: explicit unknown generic/no guesses");
	}
	{
		Ctree t;
		check(t.build_code_text("x = 1\n", "py", CtreeBuildOptions()) == 0, "code: text api");
		CtreeBuildOptions opt;
		opt.include_comments = false;
		check(t.build_code_text("// c\nint x = 1;\n", "cpp", opt) == 0 && count_kind(t, "Comment") == 0,
			"code: comments option");
		opt.include_expressions = false;
		check(t.build_code_text("int x = 1 + 2;\n", "cpp", opt) == 0 && t.find("Variable", "x") != nullptr,
			"code: raw statement without expressions");
		opt.max_nodes = 2;
		check(t.build_code_text("int a = 1;\nint b = 2;\nint c = 3;\n", "cpp", opt) == 0 &&
			t.attrs.count("truncated") == 1, "code: node limit recorded");
	}
	{
		Ctree t;
		check(t.build_code_tree("/no/such/source.py") != 0, "code: missing file error");
	}
	{
		//legacy bridge from an actual code tree's flat JSON
		Ctree t;
		t.build_code_text("class A { int add(int a, int b) { return a + b; } };\n", "cpp");
		std::string flat = t.to_legacy_json();
		Ctree bridged;
		Ctree_code_builder cb;
		check(cb.build_from_code_tree_json(bridged, flat) == 0, "code: legacy bridge");
		check(bridged.find("Class", "A") != nullptr && bridged.find("Function", "add") != nullptr,
			"code: legacy bridge content");
	}
}

//------------------------------------------------------------ main
int main(int argc, char **argv)
{
	std::string samples_dir = "ai/tree-class/validation/samples";
	if (argc > 1 && argv[1] != nullptr) samples_dir = argv[1];

	test_legacy_nodes();
	test_generic_tree();
	test_spec();
	test_knowledge_and_domain();
	test_file_builder();
	test_object_and_time();
	test_tree_db();
	test_expression_and_interpreter_readiness();
	test_code_samples(samples_dir);
	test_code_api_and_robustness();

	std::cout << "TREE pass=" << g_pass << " fail=" << g_fail << "\n";
	return g_fail == 0 ? 0 : 1;
}
