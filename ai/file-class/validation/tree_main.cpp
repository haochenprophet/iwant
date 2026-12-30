// File-tree validation entry: runs Cfile::deal_cmd for CLI tests, or the
// CfileTree API self-test when argv[1] == "--api-selftest".
#include <stdio.h>
#include <string.h>

#include <chrono>

#include "file.h"
#include "fileTree.h"

#if LINUX_OS
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <utime.h>
#endif

static int g_pass = 0;
static int g_fail = 0;

static void tf_check(bool ok, const char *name, const char *detail = "")
{
	if (ok)
	{
		g_pass++;
	}
	else
	{
		g_fail++;
		printf("FAIL  %s  %s\n", name, detail ? detail : "");
	}
}

#if LINUX_OS
static bool tf_write(const std::string &path, const std::string &data)
{
	FILE *fp = fopen(path.c_str(), "wb");
	size_t n;

	if (fp == nullptr) return false;
	n = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), fp);
	fclose(fp);
	::chmod(path.c_str(), 0644);
	return (n == data.size()) ? true : false;
}

static bool tf_mkdir(const std::string &path)
{
	return (::mkdir(path.c_str(), 0755) == 0) ? true : false;
}

static bool tf_symlink(const std::string &target, const std::string &path)
{
	return (::symlink(target.c_str(), path.c_str()) == 0) ? true : false;
}

static bool tf_lexists(const std::string &path)
{
	struct stat st;

	return (::lstat(path.c_str(), &st) == 0) ? true : false;
}

static tree_node *tf_child(tree_node *parent, const std::string &name)
{
	size_t i;

	if (parent == nullptr) return nullptr;
	for (i = 0; i < parent->sub_node_count(); ++i)
	{
		tree_node *c = parent->child(i);

		if (c != nullptr && c->label == name) return c;
	}
	return nullptr;
}

static void tf_build_fixture(const std::string &root)
{
	std::string base = root;
	size_t slash = base.find_last_of('/');

	if (slash != std::string::npos) base = base.substr(0, slash);
	tf_mkdir(base + "/ext");
	tf_write(base + "/ext/extfile.txt", "ext\n");
	tf_mkdir(root);
	tf_mkdir(root + "/dir1");
	tf_mkdir(root + "/dir1/sub");
	tf_mkdir(root + "/empty");
	tf_mkdir(root + "/.hiddendir");
	tf_write(root + "/a.txt", "alpha\n");
	tf_write(root + "/b.log", "log\n");
	tf_write(root + "/.hidden", "h\n");
	tf_write(root + "/dir1/f1.bin", std::string(100, 'x'));
	tf_write(root + "/dir1/.secret", "s\n");
	tf_write(root + "/dir1/sub/deep.txt", "deep\n");
	tf_write(root + "/.hiddendir/inner", "in\n");
	tf_symlink("a.txt", root + "/link_file");
	tf_symlink("dir1", root + "/link_dir");
	tf_symlink("nowhere", root + "/dangling");
	tf_symlink(".", root + "/loop");
	tf_symlink("../ext", root + "/extlink");
}

static void tf_api_basic(const std::string &root)
{
	n_tree::Ctree *dummy = nullptr;
	CfileTree ft;
	FileTreeOptions opt;
	std::vector<tree_node *> all;
	std::vector<tree_node *> pre;
	std::vector<tree_node *> post;
	std::vector<tree_node *> lvl;
	(void)dummy;
	tf_check(ft.build(root, opt) == 0, "basic: build root");
	tf_check(ft.built(), "basic: built flag");
	tf_check(ft.root() != nullptr, "basic: root node");
	if (ft.root() == nullptr) return;
	tf_check(ft.size() == 17, "basic: size=17", std::to_string(ft.size()).c_str());
	tf_check(ft.root()->label == ".", "basic: root internal label");
	tf_check(ft.name_of(ft.root()) == "root", "basic: root display name");
	tf_check(ft.stats().files == 7, "basic: files=7", std::to_string(ft.stats().files).c_str());
	tf_check(ft.stats().directories == 5, "basic: dirs=5", std::to_string(ft.stats().directories).c_str());
	tf_check(ft.stats().symlinks == 5, "basic: symlinks=5", std::to_string(ft.stats().symlinks).c_str());
	tf_check(ft.stats().entries == 17, "basic: entries=17", std::to_string(ft.stats().entries).c_str());
	tf_check(ft.stats().total_bytes == 6 + 4 + 2 + 100 + 2 + 5 + 3, "basic: total_bytes",
		std::to_string(ft.stats().total_bytes).c_str());
	tf_check(ft.stats().max_depth == 3, "basic: max_depth=3", std::to_string(ft.stats().max_depth).c_str());
	tf_check(ft.errors().empty(), "basic: no errors");
	tf_check(Ctree_algo::has_cycle(ft.root()) == false, "basic: no tree cycle");
	tf_check(Ctree_algo::size(ft.root()) == 17, "basic: Ctree_algo size=17",
		std::to_string(Ctree_algo::size(ft.root())).c_str());
	tf_check(ft.height() == 4, "basic: height=4", std::to_string(ft.height()).c_str());
	tf_check(ft.tree().root_count() == 1, "basic: single root");

	pre = ft.preorder();
	post = ft.postorder();
	lvl = ft.level_order();
	tf_check(pre.size() == 17 && post.size() == 17 && lvl.size() == 17, "basic: traversal sizes");
	tf_check(!pre.empty() && pre[0] == ft.root(), "basic: preorder root first");
	tf_check(!post.empty() && post.back() == ft.root(), "basic: postorder root last");
	tf_check(!lvl.empty() && lvl[0] == ft.root(), "basic: level root first");

	tree_node *a = ft.node_at("a.txt");
	tree_node *d1 = ft.node_at("dir1");
	tree_node *deep = ft.node_at("dir1/sub/deep.txt");
	tree_node *empty = ft.node_at("empty");
	tree_node *rootn = ft.node_at(".");
	tf_check(rootn == ft.root(), "basic: node_at .");
	tf_check(a != nullptr && ft.kind_is_file(a), "basic: node_at file");
	tf_check(d1 != nullptr && ft.kind_is_dir(d1), "basic: node_at dir");
	tf_check(deep != nullptr && ft.relative_path_of(deep) == "dir1/sub/deep.txt", "basic: relative path");
	tf_check(ft.depth_of(deep) == 3, "basic: depth_of");
	tf_check(ft.node_at("dir1/sub/../a.txt") == nullptr, "basic: reject .. lookup");
	tf_check(ft.node_at("missing") == nullptr, "basic: missing lookup");
	tf_check(empty != nullptr && empty->sub_node_count() == 0, "basic: empty dir");
	if (a != nullptr)
	{
		const FileTreeMeta *m = ft.meta(a);

		tf_check(m != nullptr && m->kind == FileTreeKind::regular, "basic: meta kind file");
		tf_check(m != nullptr && m->size == 6, "basic: meta size=6");
		tf_check(m != nullptr && (m->mode & 0777) == 0644, "basic: meta mode 0644");
		tf_check(m != nullptr && (m->flags & file_tree_flag_readonly) == 0, "basic: not readonly");
		tf_check(m != nullptr && (m->flags & file_tree_flag_executable) == 0, "basic: not executable");
		tf_check(ft.path_of(a) == root + "/a.txt", "basic: path_of file");
	}
	if (deep != nullptr)
	{
		tf_check(ft.node_at(root + "/dir1/sub/deep.txt") == deep, "basic: absolute node_at");
		tf_check(ft.path_of(deep) == root + "/dir1/sub/deep.txt", "basic: absolute path_of");
	}
	{
		tree_node *hid = ft.node_at(".hidden");
		tree_node *hd = ft.node_at(".hiddendir");

		tf_check(hid != nullptr && (ft.meta(hid)->flags & file_tree_flag_hidden) != 0, "basic: hidden flag");
		tf_check(hd != nullptr && (ft.meta(hd)->flags & file_tree_flag_hidden) != 0, "basic: hidden dir flag");
	}
	{
		tree_node *lf = ft.node_at("link_file");
		tree_node *ld = ft.node_at("link_dir");
		tree_node *dl = ft.node_at("dangling");

		tf_check(lf != nullptr && ft.meta(lf)->kind == FileTreeKind::symlink, "basic: link kind");
		tf_check(lf != nullptr && ft.meta(lf)->symlink_target == "a.txt", "basic: link target");
		tf_check(lf != nullptr && lf->sub_node_count() == 0, "basic: link not descended");
		tf_check(ld != nullptr && ft.meta(ld)->kind == FileTreeKind::symlink, "basic: link_dir kind");
		tf_check(ld != nullptr && ld->sub_node_count() == 0, "basic: link_dir not descended");
		tf_check(dl != nullptr && ft.meta(dl)->symlink_target == "nowhere", "basic: dangling target");
	}
	tf_check(ft.node_at("dir1") != nullptr && ft.node_at("dir1")->value == 0, "basic: dir value 0");
	if (a != nullptr) tf_check(a->value == 6, "basic: file value=size");
	if (deep != nullptr) tf_check(deep->value == 5, "basic: deep value=5");

	/* LCA / distance / paths */
	if (a != nullptr && deep != nullptr)
	{
		tree_node *l = ft.lca_nodes(a, deep);

		tf_check(l == ft.root(), "basic: lca different branches = root");
		tf_check(ft.distance_nodes(a, deep) == 4, "basic: distance a-deep=4",
			std::to_string(ft.distance_nodes(a, deep)).c_str());
		tf_check(ft.distance_nodes(a, a) == 0, "basic: distance self=0");
	}
	if (deep != nullptr)
	{
		tree_node *l = ft.lca_paths("dir1/sub/deep.txt", "dir1/f1.bin");

		tf_check(l == ft.node_at("dir1"), "basic: lca paths = dir1");
		tf_check(ft.distance_paths("dir1/sub/deep.txt", "dir1/f1.bin") == 3, "basic: distance paths=3");
	}
	tf_check(ft.lca_paths("missing", "a.txt") == nullptr, "basic: lca missing path");
	tf_check(ft.distance_paths("missing", "a.txt") == -1, "basic: distance missing=-1");

	/* find filters */
	{
		FileTreeQuery q;
		std::vector<tree_node *> r;

		q.pattern = "*.txt";
		r = ft.find(q);
		tf_check(r.size() == 2, "find: *.txt count=2", std::to_string(r.size()).c_str());
		q.pattern = "*.TXT";
		r = ft.find(q);
		tf_check(r.empty(), "find: case sensitive");
		q.case_insensitive = true;
		r = ft.find(q);
		tf_check(r.size() == 2, "find: ignore case");
		q = FileTreeQuery();
		q.filter_kind = true;
		q.kind = FileTreeKind::directory;
		q.max_depth = 1;
		r = ft.find(q);
		tf_check(r.size() == 3, "find: dirs depth<=1 count=3", std::to_string(r.size()).c_str());
		q = FileTreeQuery();
		q.filter_kind = true;
		q.kind = FileTreeKind::regular;
		q.has_min_size = true;
		q.min_size = 100;
		r = ft.find(q);
		tf_check(r.size() == 1 && r[0]->label == "f1.bin", "find: min-size=100", std::to_string(r.size()).c_str());
		q = FileTreeQuery();
		q.has_max_size = true;
		q.max_size = 0;
		r = ft.find(q);
		tf_check(r.size() == 0, "find: max-size=0 none (dirs excluded by size?)");
	}
}

static void tf_api_copy_and_hash(const std::string &root)
{
	CfileTree a;
	CfileTree b;
	FileTreeOptions opt;
	std::string json;

	opt.max_entries = 1000;
	tf_check(a.build(root, opt) == 0, "copy: build a");
	b = a;
	tf_check(b.size() == a.size(), "copy: assign size");
	tf_check(b.same_snapshot(a), "copy: same snapshot");
	if (a.root() != nullptr && b.root() != nullptr)
	{
		tf_check(a.root() != b.root(), "copy: distinct root");
		tf_check(CfileTree::meta_of(a.root()) != CfileTree::meta_of(b.root()), "copy: distinct meta payload");
	}
	{
		CfileTree c(a);

		tf_check(c.size() == a.size(), "copy: copy ctor size");
		tf_check(c.same_snapshot(a), "copy: copy ctor snapshot");
	}
	{
		unsigned long long ha = 0;
		unsigned long long hb = 0;
		unsigned long long hc = 0;

		tf_check(a.snapshot_hash(ha), "hash: hash a");
		tf_check(b.snapshot_hash(hb), "hash: hash b");
		tf_check(ha == hb, "hash: copy equal");
		tf_check(a.build(root, opt) == 0 && a.snapshot_hash(hc) && hc == ha, "hash: rebuild stable");
		tf_check(a.to_json().find("\"root\"") != std::string::npos, "json: has root");
		tf_check(a.render_tree(false).find("  a.txt") != std::string::npos, "render: legacy indentation");
		tf_check(a.render_tree(true).find("kind=file") != std::string::npos, "render: attrs kind");
		tf_check(a.render_stats(false).find("entries=") != std::string::npos, "render: stats text");
		tf_check(a.render_stats(true).find("\"entries\":") != std::string::npos, "render: stats json");
	}
	{
		std::vector<std::string> issues;

		tf_check(a.check(false, issues) && issues.empty(), "check: internal ok");
		tf_check(a.check(true, issues) && issues.empty(), "check: live ok");
	}
}

static void tf_api_options(const std::string &root)
{
	CfileTree ft;
	FileTreeOptions opt;
	std::vector<tree_node *> pre;

	opt.max_depth = 1;
	tf_check(ft.build(root, opt) == 0, "opts: depth1 build");
	tf_check(ft.stats().entries == 12, "opts: depth1 entries=12",
		std::to_string(ft.stats().entries).c_str());
	tf_check(ft.stats().max_depth == 1, "opts: depth1 max_depth=1");

	opt = FileTreeOptions();
	opt.max_depth = 0;
	tf_check(ft.build(root, opt) == 0, "opts: depth0 build");
	tf_check(ft.stats().entries == 1 && ft.root() != nullptr, "opts: depth0 root only");

	opt = FileTreeOptions();
	opt.include_hidden = false;
	tf_check(ft.build(root, opt) == 0, "opts: no-hidden build");
	tf_check(ft.node_at(".hidden") == nullptr && ft.node_at(".hiddendir") == nullptr,
		"opts: hidden excluded");

	opt = FileTreeOptions();
	opt.max_entries = 5;
	tf_check(ft.build(root, opt) == 0, "opts: limit build");
	tf_check(ft.stats().entries <= 5, "opts: limit entries<=5",
		std::to_string(ft.stats().entries).c_str());
	tf_check(ft.truncated(), "opts: limit truncated flag");
	tf_check(!ft.errors().empty(), "opts: limit error recorded");
	{
		std::vector<std::string> issues;

		tf_check(!ft.check(false, issues), "opts: check reports truncation");
	}

	opt = FileTreeOptions();
	opt.sort = FileTreeSort::size;
	tf_check(ft.build(root, opt) == 0, "opts: sort size build");
	{
		tree_node *d1 = ft.node_at("dir1");

		if (d1 != nullptr)
		{
			std::vector<tree_node *> ch;
			bool order_ok = true;

			for (size_t i = 0; i < d1->sub_node_count(); ++i) ch.push_back(d1->child(i));
			for (size_t i = 1; i < ch.size(); ++i)
			{
				const FileTreeMeta *pm = CfileTree::meta_of(ch[i - 1]);
				const FileTreeMeta *cm = CfileTree::meta_of(ch[i]);

				if (pm != nullptr && cm != nullptr && pm->size < cm->size) order_ok = false;
			}
			tf_check(order_ok, "opts: sort size descending");
			tf_check(ft.stats().entries == 17, "opts: sort size entries=17",
				std::to_string(ft.stats().entries).c_str());
		}
	}

	opt = FileTreeOptions();
	opt.follow_symlinks = true;
	opt.max_entries = 1000;
	tf_check(ft.build(root, opt) == 0, "opts: follow build");
	tf_check(ft.errors().size() == 1, "opts: follow dangling error recorded",
		std::to_string(ft.errors().size()).c_str());
	{
		tree_node *lp = ft.node_at("loop");
		tree_node *ld = ft.node_at("link_dir");
		tree_node *el = ft.node_at("extlink");
		tree_node *dl = ft.node_at("dangling");
		tree_node *lf = ft.node_at("link_file");

		tf_check(lp != nullptr && (ft.meta(lp)->flags & file_tree_flag_cycle) != 0,
			"opts: follow cycle flagged");
		tf_check(lp != nullptr && lp->sub_node_count() == 0, "opts: follow cycle not expanded");
		tf_check(ld != nullptr && (ft.meta(ld)->flags & file_tree_flag_cycle) != 0,
			"opts: follow alias cycle flagged");
		tf_check(ld != nullptr && ld->sub_node_count() == 0, "opts: follow alias not duplicated");
		tf_check(el != nullptr && (ft.meta(el)->flags & file_tree_flag_followed) != 0,
			"opts: follow external link flagged");
		tf_check(el != nullptr && el->sub_node_count() == 1, "opts: follow external dir expanded",
			el ? std::to_string(el->sub_node_count()).c_str() : "null");
		tf_check(el != nullptr && tf_child(el, "extfile.txt") != nullptr, "opts: follow external child");
		tf_check(dl != nullptr && (ft.meta(dl)->flags & file_tree_flag_error) != 0,
			"opts: follow dangling error flag");
		tf_check(lf != nullptr && ft.meta(lf)->kind == FileTreeKind::regular &&
			(ft.meta(lf)->flags & file_tree_flag_followed) != 0, "opts: follow file link target kind");
	}

	opt = FileTreeOptions();
	opt.max_depth = 5000;
	ft.clear();
	tf_check(ft.build(root, opt) == -1, "opts: depth > hard rejected");
	tf_check(!ft.errors().empty(), "opts: depth invalid error");
	opt = FileTreeOptions();
	opt.max_entries = 0;
	tf_check(ft.build(root, opt) == -1, "opts: limit 0 rejected");
	opt = FileTreeOptions();
	opt.max_entries = 9000000;
	tf_check(ft.build(root, opt) == -1, "opts: limit > hard rejected");
}

static void tf_api_operations(const std::string &base)
{
	CfileTree ft;
	FileTreeOptions opt;
	std::string dir = base + "/ops";
	std::string err;
	std::string outside = base + "/outside";
	std::vector<std::string> issues;
	tf_mkdir(outside);
	tf_write(outside + "/keep.txt", "keep");
	tf_mkdir(dir);
	tf_write(dir + "/a.txt", "a");
	tf_symlink(outside, dir + "/escape");
	tf_check(ft.build(dir, opt) == 0, "ops: build");

	tf_check(ft.make_directory("new1", false, &err) == 0, "ops: mkdir");
	tf_check(tf_lexists(dir + "/new1"), "ops: mkdir on disk");
	tf_check(ft.make_directory("new1", false, &err) == -1, "ops: mkdir existing fails");
	tf_check(ft.make_directory("new1", true, &err) == 0, "ops: mkdir -p existing idle");
	tf_check(ft.make_directory("new1/deep/er", true, &err) == 0, "ops: mkdir -p nested");
	tf_check(tf_lexists(dir + "/new1/deep/er"), "ops: mkdir -p nested on disk");
	tf_check(ft.make_directory("no/such/child", false, &err) == -1, "ops: mkdir missing parent fails");
	tf_check(ft.make_directory("../outside2", false, &err) == -1, "ops: mkdir traversal rejected");
	tf_check(ft.make_directory(outside, false, &err) == -1, "ops: mkdir absolute rejected");
	tf_check(ft.make_directory("escape/x", false, &err) == -1, "ops: mkdir via symlink rejected");
	tf_check(!tf_lexists(outside + "/x"), "ops: symlink escape not created");

	tf_check(ft.touch_file("new1/f.txt", &err) == 0, "ops: touch create");
	tf_check(tf_lexists(dir + "/new1/f.txt"), "ops: touch on disk");
	tf_check(ft.touch_file("new1/f.txt", &err) == 0, "ops: touch existing");
	tf_check(ft.touch_file("a.txt", &err) == 0, "ops: touch a.txt");
	tf_check(ft.touch_file("new1", &err) == -1, "ops: touch dir rejected");
	tf_check(ft.touch_file("escape", &err) == -1, "ops: touch symlink rejected");
	tf_check(ft.touch_file(outside + "/x", &err) == -1, "ops: touch absolute rejected");
	tf_check(ft.touch_file("escape/x", &err) == -1, "ops: touch via symlink rejected");
	tf_check(!tf_lexists(outside + "/x"), "ops: symlink escape not touched");

	tf_check(ft.chmod_path("new1/f.txt", 0600, &err) == 0, "ops: chmod");
	{
		struct stat st;

		tf_check(::lstat((dir + "/new1/f.txt").c_str(), &st) == 0 && (st.st_mode & 0777) == 0600,
			"ops: chmod on disk");
	}
	tf_check(ft.chmod_path("new1/f.txt", 010000, &err) == -1, "ops: chmod bad mode");
	tf_check(ft.chmod_path("escape", 0600, &err) == -1, "ops: chmod symlink rejected");

	tf_check(ft.set_times_path("new1/f.txt", 1000000000LL, &err) == 0, "ops: times");
	{
		struct stat st;

		tf_check(::lstat((dir + "/new1/f.txt").c_str(), &st) == 0 && (long long)st.st_mtime == 1000000000LL,
			"ops: times on disk");
	}
	tf_check(ft.set_times_path("new1/f.txt", -1, &err) == -1, "ops: times negative rejected");
	tf_check(ft.set_times_path("new1/f.txt", 253402300800LL, &err) == -1, "ops: times out of range");

	tf_check(ft.rename_path("new1/f.txt", "g.txt", &err) == 0, "ops: rename");
	tf_check(tf_lexists(dir + "/g.txt"), "ops: rename on disk");
	tf_check(ft.node_at("g.txt") != nullptr, "ops: rename tree updated");
	tf_check(ft.rename_path("g.txt", "a.txt", &err) == -1, "ops: rename onto existing fails");
	tf_check(ft.rename_path("g.txt", "g.txt", &err) == -1, "ops: rename same path fails");
	tf_check(ft.rename_path("new1", "new1/x", &err) == -1, "ops: rename dir into self fails");
	tf_check(ft.rename_path("g.txt", "new1/h.txt", &err) == 0, "ops: rename into subdir");
	tf_check(tf_lexists(dir + "/new1/h.txt"), "ops: rename into subdir on disk");

	tf_check(ft.remove_path("new1/h.txt", false, &err) == 0, "ops: remove file");
	tf_check(!tf_lexists(dir + "/new1/h.txt"), "ops: remove file on disk");
	tf_check(ft.remove_path("new1/deep", false, &err) == -1, "ops: remove nonempty without recursive fails");
	tf_check(ft.remove_path("new1", true, &err) == 0, "ops: remove recursive");
	tf_check(!tf_lexists(dir + "/new1"), "ops: remove recursive on disk");

	tf_check(ft.remove_path("escape", false, &err) == 0, "ops: remove symlink");
	tf_check(!tf_lexists(dir + "/escape"), "ops: symlink removed");
	tf_check(tf_lexists(outside + "/keep.txt"), "ops: symlink target preserved");

	/* symlink directory handling and no-follow path resolution */
	tf_symlink(outside, dir + "/lsub");
	tf_check(ft.rebuild() == 0, "ops: rebuild lsub");
	tf_check(ft.chmod_path("lsub", 0600, &err) == -1, "ops: chmod symlink dir rejected");
	tf_check(ft.set_times_path("lsub", 1000, &err) == -1, "ops: times symlink dir rejected");
	tf_check(ft.touch_file("lsub", &err) == -1, "ops: touch symlink dir rejected");
	tf_check(ft.remove_path("lsub/x", false, &err) == -1, "ops: remove via symlink dir rejected");
	tf_check(ft.rename_path("lsub", "lsub2", &err) == 0, "ops: rename symlink itself");
	tf_check(tf_lexists(dir + "/lsub2") && tf_lexists(outside + "/keep.txt"), "ops: renamed symlink, target kept");
	tf_check(ft.rename_path("lsub2", "lsub3", &err) == 0, "ops: rename symlink back");
	tf_symlink(outside, dir + "/escape");
	tf_check(ft.rebuild() == 0, "ops: rebuild escape 2");
	tf_check(ft.rename_path("lsub3", "escape/x", &err) == -1, "ops: rename into symlink rejected");
	tf_check(!tf_lexists(outside + "/x"), "ops: rename escape not created");
	tf_check(ft.remove_path("lsub3", false, &err) == 0, "ops: remove symlink dir");
	tf_check(ft.remove_path("escape", false, &err) == 0, "ops: remove escape 2");
	tf_check(!tf_lexists(dir + "/lsub3") && tf_lexists(outside + "/keep.txt"), "ops: symlink dir removed, target kept");

	/* non-recursive remove of non-empty directory */
	tf_mkdir(dir + "/nr");
	tf_write(dir + "/nr/child", "c");
	tf_check(ft.rebuild() == 0, "ops: rebuild nr");
	tf_check(ft.remove_path("nr", false, &err) == -1, "ops: non-empty remove rejected");
	tf_check(tf_lexists(dir + "/nr/child"), "ops: non-empty child preserved");
	tf_check(ft.remove_path("nr", true, &err) == 0, "ops: recursive remove nr");
	tf_check(!tf_lexists(dir + "/nr"), "ops: nr removed");

	/* read-only file touch/chmod fallback; read-only dir failure */
	tf_write(dir + "/ro.txt", "r");
	::chmod((dir + "/ro.txt").c_str(), 0000);
	tf_check(ft.rebuild() == 0, "ops: rebuild ro");
	tf_check(ft.touch_file("ro.txt", &err) == 0, "ops: touch read-only file (owner)", err.c_str());
	tf_check(ft.chmod_path("ro.txt", 0644, &err) == 0, "ops: chmod from mode 0000", err.c_str());
	{
		struct stat st;

		tf_check(::lstat((dir + "/ro.txt").c_str(), &st) == 0 && (st.st_mode & 0777) == 0644,
			"ops: chmod 0000 restored");
	}
	tf_mkdir(dir + "/rodir");
	::chmod((dir + "/rodir").c_str(), 0555);
	tf_check(ft.rebuild() == 0, "ops: rebuild rodir");
	tf_check(ft.make_directory("rodir/x", false, &err) == -1, "ops: mkdir in read-only dir rejected");
	tf_check(!tf_lexists(dir + "/rodir/x"), "ops: read-only child not created");
	::chmod((dir + "/rodir").c_str(), 0755);
	tf_check(ft.remove_path("rodir", false, &err) == 0, "ops: remove empty rodir");
	tf_check(ft.remove_path("ro.txt", false, &err) == 0, "ops: remove ro.txt");

	/* root refusals for every mutator */
	tf_check(ft.rename_path(".", "x", &err) == -1, "ops: rename root rejected");
	tf_check(ft.chmod_path(".", 0700, &err) == -1, "ops: chmod root rejected");
	tf_check(ft.set_times_path(".", 1000, &err) == -1, "ops: times root rejected");
	tf_check(ft.touch_file(".", &err) == -1, "ops: touch root rejected");

	tf_check(ft.remove_path(".", false, &err) == -1, "ops: remove root rejected");
	tf_check(ft.remove_path("..", false, &err) == -1, "ops: remove .. rejected");
	tf_check(ft.remove_path("missing", false, &err) == -1, "ops: remove missing rejected");
	tf_check(ft.remove_path("a.txt", false, &err) == 0, "ops: remove a.txt");
	tf_check(ft.check(false, issues) && issues.empty(), "ops: final check ok");
}

static void tf_api_drift(const std::string &base)
{
	std::string dir = base + "/drift";
	std::string sub = dir + "/sub";
	CfileTree a;
	CfileTree b;
	FileTreeOptions opt;
	std::vector<tree_node *> all;
	std::vector<FileTreeChange> changes;
	std::vector<std::string> issues;
	unsigned long long h1 = 0;
	unsigned long long h2 = 0;
	unsigned long long h3 = 0;

	tf_mkdir(dir);
	tf_mkdir(sub);
	tf_write(dir + "/a.txt", "a");
	tf_write(dir + "/b.log", "b");
	tf_write(sub + "/c.txt", "c");
	tf_check(a.build(dir, opt) == 0, "drift: build");
	tf_check(a.snapshot_hash(h1), "drift: hash");
	tf_check(b.build(dir + "/.", opt) == 0, "drift: build alt path");
	tf_check(b.snapshot_hash(h2) && h2 == h1, "drift: hash path independent",
		(h1 == h2) ? "same" : "different");
	tf_check(a.same_snapshot(b), "drift: same snapshot alt path");
	tf_check(a.diff(b, changes) && changes.empty(), "drift: diff identical empty");
	{
		CfileTree copy(a);
		std::vector<FileTreeChange> d2;

		tf_check(copy.same_snapshot(a) && copy.diff(a, d2) && d2.empty(), "drift: copy equal");
	}
	tf_check(a.check(true, issues) && issues.empty(), "drift: live clean");

	/* content/metadata change */
	::chmod((dir + "/a.txt").c_str(), 0640);
	::utime((dir + "/a.txt").c_str(), nullptr);
	tf_check(b.rebuild() == 0, "drift: rebuild after chmod");
	tf_check(!a.same_snapshot(b), "drift: changed snapshot");
	tf_check(a.diff(b, changes) && changes.size() == 1 &&
		changes[0].kind == FileTreeChangeKind::changed && changes[0].path == "a.txt",
		"drift: diff changed a.txt",
		std::to_string(changes.size()).c_str());
	tf_check(!a.check(true, issues), "drift: live detects change");
	{
		bool found = false;

		for (size_t i = 0; i < issues.size(); ++i)
		{
			if (issues[i].find("changed in filesystem: a.txt") != std::string::npos) found = true;
		}
		tf_check(found, "drift: live issue names a.txt");
	}
	tf_check(a.check(false, issues) && issues.empty(), "drift: internal check still ok");
	tf_check(a.rebuild() == 0 && a.check(true, issues) && issues.empty(), "drift: rebuild clears live drift");

	/* add entry */
	tf_write(dir + "/new.txt", "new");
	tf_check(b.rebuild() == 0, "drift: rebuild after add");
	tf_check(a.diff(b, changes) && changes.size() == 2, "drift: diff add count=2 (root+new)",
		std::to_string(changes.size()).c_str());
	{
		bool has_new = false;

		for (size_t i = 0; i < changes.size(); ++i)
		{
			if (changes[i].kind == FileTreeChangeKind::added && changes[i].path == "new.txt") has_new = true;
		}
		tf_check(has_new, "drift: diff reports added new.txt");
		tf_check(!a.check(true, issues) && !issues.empty(), "drift: live detects add");
	}
	tf_check(a.rebuild() == 0, "drift: rebuild after add 2");

	/* remove entry */
	::unlink((dir + "/b.log").c_str());
	tf_check(b.rebuild() == 0, "drift: rebuild after remove");
	tf_check(a.diff(b, changes), "drift: diff after remove");
	{
		bool removed = false;

		for (size_t i = 0; i < changes.size(); ++i)
		{
			if (changes[i].kind == FileTreeChangeKind::removed && changes[i].path == "b.log") removed = true;
		}
		tf_check(removed, "drift: diff reports removed b.log");
	}
	tf_check(a.snapshot_hash(h3) && h3 != h1, "drift: hash changed after mutations");
	tf_check(!a.check(true, issues), "drift: live detects removal");
}

static void tf_api_limits(const std::string &root)
{
	CfileTree ft;
	FileTreeOptions opt;
	std::vector<std::string> issues;

	opt.max_entries = 1;
	tf_check(ft.build(root, opt) == 0, "limits: limit1 build");
	tf_check(ft.size() == 1 && ft.truncated() && !ft.errors().empty(), "limits: limit1 root only+truncated");
	opt.max_entries = 2;
	tf_check(ft.build(root, opt) == 0, "limits: limit2 build");
	tf_check(ft.size() == 2 && ft.truncated(), "limits: limit2 exactly 2",
		std::to_string(ft.size()).c_str());
	opt.max_entries = 5;
	tf_check(ft.build(root, opt) == 0, "limits: limit5 build");
	tf_check(ft.size() == 5 && ft.truncated(), "limits: limit5 exactly 5",
		std::to_string(ft.size()).c_str());
	opt.max_entries = 17;
	tf_check(ft.build(root, opt) == 0, "limits: limit17 build");
	tf_check(ft.size() == 17 && !ft.truncated(), "limits: limit17 exact no truncation",
		std::to_string(ft.size()).c_str());
	tf_check(!ft.errors().empty() == false, "limits: limit17 no errors");
	opt.max_entries = 16;
	tf_check(ft.build(root, opt) == 0, "limits: limit16 build");
	tf_check(ft.size() == 16 && ft.truncated(), "limits: limit16 truncation",
		std::to_string(ft.size()).c_str());
	tf_check(!ft.check(false, issues), "limits: truncated check fails");
}

static void tf_api_root_links(const std::string &base)
{
	std::string root = base + "/root";
	std::string linkroot = base + "/linkroot";
	std::string dangroot = base + "/dangroot";
	CfileTree ft;
	FileTreeOptions opt;
	std::vector<std::string> issues;

	tf_symlink("root", linkroot);
	tf_symlink("nowhere", dangroot);
	tf_check(ft.build(linkroot, opt) == 0, "rootlink: no-follow build");
	tf_check(ft.root() != nullptr && ft.meta(ft.root())->kind == FileTreeKind::symlink &&
		ft.size() == 1, "rootlink: no-follow symlink only");
	tf_check(ft.errors().empty(), "rootlink: no-follow no errors");
	tf_check(ft.build(dangroot, opt) == 0, "rootlink: dangling no-follow build");
	tf_check(ft.root() != nullptr && ft.size() == 1 &&
		ft.meta(ft.root())->kind == FileTreeKind::symlink, "rootlink: dangling no-follow root");
	opt.follow_symlinks = true;
	tf_check(ft.build(dangroot, opt) == -1, "rootlink: dangling follow fails");
	tf_check(!ft.built() && !ft.errors().empty(), "rootlink: dangling follow error");
	tf_check(ft.build(linkroot, opt) == 0, "rootlink: follow link root build");
	tf_check(ft.root() != nullptr && ft.meta(ft.root())->kind == FileTreeKind::directory &&
		ft.size() == 18, "rootlink: follow link root tree",
		std::to_string(ft.size()).c_str());
	tf_check((ft.meta(ft.root())->flags & file_tree_flag_followed) != 0, "rootlink: follow root flag");
	tf_check(ft.errors().size() == 1, "rootlink: follow dangling child error",
		std::to_string(ft.errors().size()).c_str());
	tf_check(!ft.check(false, issues), "rootlink: follow root check fails on dangling error");
	{
		std::string clean = base + "/cleanroot";
		std::string cleanlink = base + "/cleanlink";

		tf_mkdir(clean);
		tf_write(clean + "/x.txt", "x");
		tf_symlink("cleanroot", cleanlink);
		tf_check(ft.build(cleanlink, opt) == 0, "rootlink: clean follow build");
		tf_check(ft.errors().empty() && ft.size() == 2, "rootlink: clean follow tree",
			std::to_string(ft.size()).c_str());
		tf_check(ft.check(false, issues) && issues.empty(), "rootlink: clean follow check");
	}
}

static void tf_api_edges(const std::string &root, const std::string &base)
{
	CfileTree ft;
	FileTreeOptions opt;
	FileTreeQuery q;
	std::vector<tree_node *> r;
	std::vector<std::string> issues;

	/* glob matcher edge cases */
	tf_check(CfileTree::glob_match("abc", "a*c"), "edge: glob a*c");
	tf_check(CfileTree::glob_match("abc", "?b?"), "edge: glob ?b?");
	tf_check(!CfileTree::glob_match("abc", "a?d"), "edge: glob mismatch");
	tf_check(CfileTree::glob_match("abc", "*"), "edge: glob star");
	tf_check(CfileTree::glob_match("", "*"), "edge: glob empty star");
	tf_check(CfileTree::glob_match("", ""), "edge: glob empty empty");
	tf_check(!CfileTree::glob_match("abc", ""), "edge: glob empty pattern");
	tf_check(CfileTree::glob_match("ABC", "a*c", true), "edge: glob ignore case");
	tf_check(CfileTree::glob_match("a", "*?*"), "edge: glob star question");
	tf_check(!CfileTree::glob_match("a", "??"), "edge: glob too short");

	/* path resolution edge cases */
	tf_check(ft.build(root, opt) == 0, "edge: build");
	tf_check(ft.node_at("") == ft.root(), "edge: node_at empty root");
	tf_check(ft.node_at("./") == ft.root(), "edge: node_at dot slash root");
	tf_check(ft.node_at("dir1//sub") == ft.node_at("dir1/sub"), "edge: node_at duplicate sep");
	tf_check(ft.node_at("dir1/") == ft.node_at("dir1"), "edge: node_at trailing sep");
	tf_check(ft.node_at("..") == nullptr, "edge: node_at dotdot");
	tf_check(ft.node_at("dir1/../../x") == nullptr, "edge: node_at escape");
	tf_check(ft.node_at(root) == ft.root(), "edge: node_at root abs");
	tf_check(ft.node_at(root + "/dir1") == ft.node_at("dir1"), "edge: node_at child abs");
	tf_check(ft.node_at(root + "/../" + "x") == nullptr, "edge: node_at abs escape");
	tf_check(ft.node_at(base + "/root/../root/a.txt") == nullptr,
		"edge: node_at abs dotdot rejected");
	{
		FileTreeQuery qq;

		qq.include_root = true;
		r = ft.find(qq);
		tf_check(r.size() == 17 && r[0] == ft.root(), "edge: find include_root",
			std::to_string(r.size()).c_str());
		qq.include_root = false;
		qq.pattern = "";
		r = ft.find(qq);
		tf_check(r.size() == 16, "edge: find empty pattern all",
			std::to_string(r.size()).c_str());
		qq = FileTreeQuery();
		qq.include_root = true;
		qq.pattern = ".";
		r = ft.find(qq);
		tf_check(r.size() == 1 && r[0] == ft.root(), "edge: find root by normalized label");
		qq = FileTreeQuery();
		qq.filter_kind = true;
		qq.kind = FileTreeKind::regular;
		qq.include_root = true;
		r = ft.find(qq);
		tf_check(r.size() == 7, "edge: find regular files count=7",
			std::to_string(r.size()).c_str());
	}
	/* copy of truncated/error tree */
	{
		CfileTree t;
		FileTreeOptions lo;

		lo.max_entries = 5;
		tf_check(t.build(root, lo) == 0 && t.truncated(), "edge: truncated build");
		{
			CfileTree c(t);

			tf_check(c.truncated() && c.size() == t.size(), "edge: copy keeps truncated state");
			tf_check(c.errors().size() == t.errors().size(), "edge: copy keeps errors");
			tf_check(!c.check(false, issues), "edge: truncated copy check fails");
		}
	}
	/* cross-directory rename, directory metadata, recursive symlink removal */
	{
		std::string dir = base + "/edgeops";
		std::string err;

		tf_mkdir(dir);
		tf_mkdir(dir + "/src");
		tf_mkdir(dir + "/dst");
		tf_write(dir + "/src/f.txt", "f");
		tf_mkdir(dir + "/locked");
		tf_write(dir + "/locked/child", "c");
		tf_check(ft.build(dir, opt) == 0, "edge: ops build");
		tf_check(ft.rename_path("src/f.txt", "dst/f.txt", &err) == 0, "edge: rename cross dir");
		tf_check(tf_lexists(dir + "/dst/f.txt") && !tf_lexists(dir + "/src/f.txt"), "edge: cross dir disk");
		tf_check(ft.rename_path("dst", "dst2", &err) == 0, "edge: rename directory");
		tf_check(tf_lexists(dir + "/dst2/f.txt"), "edge: rename directory disk");
		tf_check(ft.chmod_path("dst2", 0700, &err) == 0, "edge: chmod directory");
		{
			struct stat st;

			tf_check(::lstat((dir + "/dst2").c_str(), &st) == 0 && (st.st_mode & 0777) == 0700,
				"edge: chmod directory mode");
		}
		tf_check(ft.set_times_path("dst2", 1234567890LL, &err) == 0, "edge: times directory");
		{
			struct stat st;

			tf_check(::lstat((dir + "/dst2").c_str(), &st) == 0 && (long long)st.st_mtime == 1234567890LL,
				"edge: times directory disk");
		}
		tf_check(ft.make_directory("dst2/sub", false, &err) == 0, "edge: mkdir under dir");
		tf_check(ft.remove_path("dst2", true, &err) == 0 && !tf_lexists(dir + "/dst2"),
			"edge: remove renamed dir");
		::chmod((dir + "/locked").c_str(), 0555);
		tf_check(ft.rebuild() == 0, "edge: rebuild locked");
		if (::geteuid() != 0)
		{
			tf_check(ft.remove_path("locked", true, &err) == -1, "edge: remove locked fails");
			tf_check(tf_lexists(dir + "/locked/child"), "edge: locked child preserved");
			tf_check(ft.check(false, issues) && issues.empty(), "edge: tree consistent after failed remove");
		}
		::chmod((dir + "/locked").c_str(), 0755);
		tf_check(ft.rebuild() == 0 && ft.remove_path("locked", true, &err) == 0, "edge: remove locked retry");
		/* recursive remove of a symlink to a directory still removes only the link */
		{
			std::string target = base + "/edge-target";
			std::string keep = target + "/keep.txt";

			tf_mkdir(target);
			tf_write(keep, "k");
			tf_symlink(target, dir + "/linkdir");
			tf_check(ft.rebuild() == 0, "edge: rebuild linkdir");
			tf_check(ft.remove_path("linkdir", true, &err) == 0, "edge: recursive remove symlink dir");
			tf_check(!tf_lexists(dir + "/linkdir") && tf_lexists(keep), "edge: symlink dir target kept");
		}
	}
}

static void tf_api_corrupt(const std::string &root)
{
	std::vector<std::string> issues;

	/* label mutation */
	{
		CfileTree ft;
		FileTreeOptions opt;

		tf_check(ft.build(root, opt) == 0, "corrupt: build label");
		ft.root()->label = "X";
		tf_check(!ft.check(false, issues), "corrupt: detects root label");
	}
	/* node value mismatch */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *a;

		tf_check(ft.build(root, opt) == 0, "corrupt: build value");
		a = ft.node_at("a.txt");
		tf_check(a != nullptr, "corrupt: a.txt present");
		if (a != nullptr) a->value = 12345;
		tf_check(!ft.check(false, issues), "corrupt: detects value mismatch");
	}
	/* wrong parent pointer */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *a;
		tree_node *d;

		tf_check(ft.build(root, opt) == 0, "corrupt: build parent");
		a = ft.node_at("a.txt");
		d = ft.node_at("dir1");
		tf_check(a != nullptr && d != nullptr, "corrupt: nodes present");
		if (a != nullptr && d != nullptr) a->parent = d;
		tf_check(!ft.check(false, issues), "corrupt: detects wrong parent");
	}
	/* missing parent link */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *d;

		tf_check(ft.build(root, opt) == 0, "corrupt: build noparent");
		d = ft.node_at("dir1");
		if (d != nullptr) d->parent = nullptr;
		tf_check(!ft.check(false, issues), "corrupt: detects missing parent");
	}
	/* duplicate root in forest list */
	{
		CfileTree ft;
		FileTreeOptions opt;

		tf_check(ft.build(root, opt) == 0, "corrupt: build roots");
		ft.tree().list.push_back(ft.root());
		tf_check(!ft.check(false, issues), "corrupt: detects extra root");
	}
	/* external rogue child (not owned) */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *rogue = new tree_node(0, "rogue");

		tf_check(ft.build(root, opt) == 0, "corrupt: build rogue");
		tf_check(ft.root()->add_sub_node(rogue), "corrupt: attach rogue");
		tf_check(!ft.check(false, issues), "corrupt: detects unowned child");
		ft.root()->remove_sub_node(rogue);
		delete rogue;
	}
	/* duplicate child edge */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *a;

		tf_check(ft.build(root, opt) == 0, "corrupt: build dup edge");
		a = ft.node_at("a.txt");
		if (a != nullptr) ft.root()->sub_node.push_back(a);
		tf_check(!ft.check(false, issues), "corrupt: detects duplicate edge");
		if (a != nullptr)
		{
			tree_sub_node::iterator it = ft.root()->sub_node.begin();

			while (it != ft.root()->sub_node.end())
			{
				if (*it == a)
				{
					it = ft.root()->sub_node.erase(it);
					break;
				}
				++it;
			}
		}
	}
	/* detached owned node (unreachable) */
	{
		CfileTree ft;
		FileTreeOptions opt;
		tree_node *a;

		tf_check(ft.build(root, opt) == 0, "corrupt: build detached");
		a = ft.node_at("a.txt");
		if (a != nullptr)
		{
			tree_sub_node::iterator it = ft.root()->sub_node.begin();

			while (it != ft.root()->sub_node.end())
			{
				if (*it == a)
				{
					it = ft.root()->sub_node.erase(it);
					break;
				}
				++it;
			}
			a->parent = nullptr;
		}
		tf_check(!ft.check(false, issues), "corrupt: detects unreachable owned node");
	}
}

static void tf_api_errors(const std::string &base)
{
	CfileTree ft;
	FileTreeOptions opt;
	std::string nope = base + "/does-not-exist";
	std::string file = base + "/single.txt";
	std::string empty = base + "/emptydir";
	std::string err;
	std::vector<std::string> issues;

	tf_check(ft.build(nope, opt) == -1, "err: missing root -1");
	tf_check(!ft.built() && ft.root() == nullptr, "err: missing root empty");
	tf_check(!ft.errors().empty(), "err: missing root error recorded");
	tf_check(ft.build("", opt) == -1, "err: empty root -1");
	tf_check(ft.build((const char *)nullptr, opt) == -1, "err: null root -1");

	tf_write(file, "only");
	tf_check(ft.build(file, opt) == 0, "err: file root succeeds");
	tf_check(ft.size() == 1 && ft.root() != nullptr, "err: file root one node");
	tf_check(ft.meta(ft.root())->kind == FileTreeKind::regular, "err: file root kind");
	tf_check(ft.errors().empty(), "err: file root no errors");
	tf_check(ft.remove_path("x", false, &err) == -1, "err: op on file root rejected");

	tf_mkdir(empty);
	tf_check(ft.build(empty, opt) == 0 && ft.size() == 1, "err: empty dir one node");
	tf_check(ft.remove_path(".", false, &err) == -1, "err: empty root remove rejected");
	if (::geteuid() != 0)
	{
		std::string deny = base + "/denyroot";

		tf_mkdir(deny);
		::chmod(deny.c_str(), 0000);
		tf_check(ft.build(deny, opt) == -1, "err: unreadable root fails");
		tf_check(!ft.built() && !ft.errors().empty(), "err: unreadable root error recorded");
		::chmod(deny.c_str(), 0755);
	}
	{
		std::string ro = base + "/readonly";
		std::string inner = ro + "/inner";
		std::string sub = inner + "/sub";

		tf_mkdir(ro);
		tf_mkdir(inner);
		tf_mkdir(sub);
		tf_write(inner + "/x", "x");
		::chmod(inner.c_str(), 0000);
		if (::geteuid() != 0)
		{
			tf_check(ft.build(ro, opt) == 0, "err: unreadable dir build still succeeds");
			tf_check(!ft.errors().empty(), "err: unreadable dir error recorded");
			tf_check(ft.node_at("inner") != nullptr, "err: unreadable dir node present");
			tf_check(ft.node_at("inner/sub") == nullptr, "err: unreadable dir not descended");
			tf_check((ft.meta(ft.node_at("inner"))->flags & file_tree_flag_error) != 0,
				"err: unreadable dir error flag");
			tf_check(!ft.check(false, issues), "err: check reports build error");
		}
		::chmod(inner.c_str(), 0755);
	}
	ft.build(empty, opt);
	{
		CfileTree copy;

		copy = ft;
		tf_check(copy.size() == ft.size(), "err: assignment copies");
		ft.clear();
		tf_check(copy.size() > 0 && ft.size() == 0, "err: clear independent copy");
		tf_check(copy.check(false, issues), "err: copy still valid after clear");
	}
}
#endif

int main(int argc, char *argv[])
{
	if (argc >= 3 && 0 == strcmp(argv[1], "--api-bench"))
	{
		std::string dir = argv[2];
		int reps = (argc >= 4) ? atoi(argv[3]) : 3;
		double best_build = -1.0, best_hash = -1.0, best_find = -1.0, best_copy = -1.0;
		double best_check = -1.0, best_render = -1.0, best_json = -1.0, best_stats = -1.0;
		size_t entries = 0;
		size_t matches = 0;
		size_t json_bytes = 0;

		if (reps < 1) reps = 1;
		for (int r = 0; r < reps; ++r)
		{
			CfileTree ft;
			FileTreeOptions opt;
			FileTreeQuery q;
			std::vector<tree_node *> hits;
			std::vector<std::string> issues;
			unsigned long long h = 0;
			std::string text;
			std::chrono::steady_clock::time_point t0;
			double ms;

			t0 = std::chrono::steady_clock::now();
			if (ft.build(dir, opt) != 0) { printf("BENCH build_failed\n"); return 1; }
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_build < 0 || ms < best_build) best_build = ms;
			entries = ft.stats().entries;

			t0 = std::chrono::steady_clock::now();
			if (!ft.snapshot_hash(h)) { printf("BENCH hash_failed\n"); return 1; }
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_hash < 0 || ms < best_hash) best_hash = ms;

			q.pattern = "*.dat";
			t0 = std::chrono::steady_clock::now();
			hits = ft.find(q);
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_find < 0 || ms < best_find) best_find = ms;
			matches = hits.size();

			t0 = std::chrono::steady_clock::now();
			{
				CfileTree copy(ft);
				if (copy.size() != ft.size()) { printf("BENCH copy_failed\n"); return 1; }
			}
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_copy < 0 || ms < best_copy) best_copy = ms;

			t0 = std::chrono::steady_clock::now();
			if (!ft.check(false, issues) || !issues.empty()) { printf("BENCH check_failed\n"); return 1; }
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_check < 0 || ms < best_check) best_check = ms;

			t0 = std::chrono::steady_clock::now();
			text = ft.render_tree(false);
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_render < 0 || ms < best_render) best_render = ms;

			t0 = std::chrono::steady_clock::now();
			text = ft.to_json();
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_json < 0 || ms < best_json) best_json = ms;
			json_bytes = text.size();

			t0 = std::chrono::steady_clock::now();
			text = ft.render_stats(false);
			ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
			if (best_stats < 0 || ms < best_stats) best_stats = ms;
		}
		printf("BENCH api entries=%zu dirs=0 matches=%zu json_bytes=%zu build_ms=%.3f hash_ms=%.3f find_ms=%.3f copy_ms=%.3f check_ms=%.3f render_ms=%.3f json_ms=%.3f stats_ms=%.3f reps=%d\n",
			entries, matches, json_bytes, best_build, best_hash, best_find, best_copy, best_check,
			best_render, best_json, best_stats, reps);
		return 0;
	}
	if (argc >= 3 && 0 == strcmp(argv[1], "--api-selftest"))
	{
		std::string base = argv[2];

		g_pass = 0;
		g_fail = 0;
#if LINUX_OS
		{
			std::string root = base + "/root";
			std::string copyroot = base + "/copyroot";

			tf_build_fixture(root);
			tf_mkdir(copyroot);
			/* copy fixture via a fresh build is enough for API copy tests */
			{
				CfileTree tmp;
				FileTreeOptions o;

				(void)tmp.build(root, o);
			}
			tf_api_basic(root);
			tf_api_copy_and_hash(root);
			tf_api_options(root);
			tf_api_limits(root);
			tf_api_drift(base);
			tf_api_root_links(base);
			tf_api_operations(base);
			tf_api_edges(root, base);
			tf_api_corrupt(root);
			tf_api_errors(base);
			(void)copyroot;
		}
#else
		printf("TREE_FILE_API skipped (api selftest is POSIX-only)\n");
		return 0;
#endif
		printf("TREE_FILE_API pass=%d fail=%d\n", g_pass, g_fail);
		return (g_fail == 0) ? 0 : 1;
	}
	{
		Cfile f;
		int ret;

		f.deal_cmd(argc, argv);
		if (f.error) fprintf(stderr, "Cfile::error=%d\n", f.error);
		ret = f.main_return_value;
		if (ret < 0) ret = 1;
		return ret;
	}
}
