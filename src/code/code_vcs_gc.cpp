#include "code_vcs_gc.h"
#include "code_vcs.h"
#include "code_vcs_pack.h"

#include <stdio.h>

#if WINDOWS_OS
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

//Ccode_vcs_gc (P119): reachability walk and loose object prune of the vcs engine.
//The roots are the refs (heads/tags/remotes), HEAD and every old/new object name of the
//reflogs; the walk follows commit -> tree/parents, tag -> target and tree -> entries.
//P122 "--pack" then hands the remaining loose objects to the pack worker so the reachable set
//is kept as one objects.pack container and the loose copies disappear. P123 turns that into
//the repack semantics: the container is rebuilt with only the reachable objects (unreachable
//old pack records disappear too) and collect_reachable() is shared with "vcs repack". P124
//stores the rebuilt records as v3 real-deflate frames; the walk/read path is unchanged.

namespace n_code_vcs {

static bool code_vcs_gc_hex_char(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

//the all-zero reflog old value means "no previous object", it is never a root
static bool code_vcs_gc_zero_sha(const std::string &sha)
{
	size_t i;

	if (sha.empty()) return false;
	for (i = 0; i < sha.size(); ++i)
	{
		if (sha[i] != '0') return false;
	}
	return true;
}

//push the old/new object names of one reflog file as reachability roots
static int code_vcs_gc_reflog_roots(Ccode_vcs_refs &refs, const std::string &path,
	std::vector<std::string> &roots)
{
	std::vector<code_vcs_reflog_entry> entries;
	size_t i;

	if (refs.read_reflog(path, entries) != 0) return 1;
	for (i = 0; i < entries.size(); ++i)
	{
		if (!code_vcs_gc_zero_sha(entries[i].old_sha)) roots.push_back(entries[i].old_sha);
		if (!code_vcs_gc_zero_sha(entries[i].new_sha)) roots.push_back(entries[i].new_sha);
	}
	return 0;
}

//walk <repo>/.code/logs/refs recursively and collect every branch/remote reflog root
static int code_vcs_gc_log_dir(Ccode_vcs_refs &refs, const std::string &dir,
	std::vector<std::string> &roots, int depth)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_error("reflog directory too deep: " + dir);
		return 1;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		code_vcs_error("can not open reflog directory: " + dir);
		return 1;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string full = code_vcs_join(dir, names[i]);

		if (is_dir[i])
		{
			if (code_vcs_gc_log_dir(refs, full, roots, depth + 1) != 0) return 1;
			continue;
		}
		if (names[i].size() >= 5 && names[i].compare(names[i].size() - 5, 5, ".lock") == 0) continue;
		if (code_vcs_gc_reflog_roots(refs, full, roots) != 0) return 1;
	}
	return 0;
}

//every ref value of refs/heads, refs/tags and refs/remotes is a root; an annotated tag
//root points at the tag object and the walk follows its "object" target
static int code_vcs_gc_ref_roots(Ccode_vcs_refs &refs, std::vector<std::string> &roots)
{
	static const char *prefixes[] = { "refs/heads", "refs/tags", "refs/remotes" };
	size_t i;

	for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
	{
		std::map<std::string, std::string> refs_map;
		std::map<std::string, std::string>::const_iterator it;

		if (refs.list_refs(prefixes[i], refs_map) != 0) return 1;
		for (it = refs_map.begin(); it != refs_map.end(); ++it)
		{
			roots.push_back(it->second);
		}
	}
	return 0;
}

//tree payload: per entry "<mode> <name>\0<raw 32-byte oid>"; every child object name is
//pushed without looking at the mode, the walk reads the child type when it visits it
static int code_vcs_gc_tree_children(const std::vector<unsigned char> &payload,
	std::vector<std::string> &queue)
{
	size_t pos = 0;

	while (pos < payload.size())
	{
		size_t sp = pos;
		size_t nul;

		while (sp < payload.size() && payload[sp] != ' ') ++sp;
		if (sp >= payload.size() || sp == pos) return 1;
		nul = sp + 1;
		while (nul < payload.size() && payload[nul] != 0) ++nul;
		if (nul >= payload.size() || nul == sp + 1 || nul + 33 > payload.size()) return 1;
		queue.push_back(code_vcs_bytes_to_hex(&payload[nul + 1], 32));
		pos = nul + 33;
	}
	return 0;
}

//tag payload starts with "object <64 hex>\n<type> ..."; returns the target object name
static int code_vcs_gc_tag_target(const std::vector<unsigned char> &payload, std::string &target)
{
	std::string text;
	size_t end;

	target.clear();
	if (!payload.empty()) text.assign((const char *)&payload[0], payload.size());
	if (text.size() < 7 || text.compare(0, 7, "object ") != 0) return 1;
	end = text.find('\n', 7);
	if (end == std::string::npos) end = text.size();
	target = code_vcs_lower(text.substr(7, end - 7));
	return code_vcs_is_sha(target) ? 0 : 1;
}

//mark every object reachable from the roots; a missing object is warned about (a ref or
//reflog may outlive a hand-deleted object file) and does not abort the walk, but a corrupt
//object aborts it, so the prune never runs on a partially known graph
static int code_vcs_gc_walk(Ccode_vcs_odb &odb, const std::vector<std::string> &roots,
	std::map<std::string, char> &reachable)
{
	std::vector<std::string> queue;
	size_t head = 0;
	size_t i;

	reachable.clear();
	for (i = 0; i < roots.size(); ++i)
	{
		if (code_vcs_is_sha(roots[i])) queue.push_back(code_vcs_lower(roots[i]));
	}
	while (head < queue.size())
	{
		std::string oid = queue[head++];
		std::string type;
		std::vector<unsigned char> payload;

		if (reachable.find(oid) != reachable.end()) continue;
		if (!odb.has_object(oid))
		{
			code_vcs_warn("missing object referenced by the repository: " + oid);
			continue;
		}
		if (odb.read_object_any(oid, type, payload) != 0) return 1;
		reachable[oid] = 1;
		if (type == "commit")
		{
			code_vcs_commit commit;
			size_t k;

			if (odb.parse_commit(oid, payload, commit) != 0) return 1;
			queue.push_back(commit.tree);
			for (k = 0; k < commit.parents.size(); ++k)
			{
				queue.push_back(commit.parents[k]);
			}
		}
		else if (type == "tree")
		{
			if (code_vcs_gc_tree_children(payload, queue) != 0)
			{
				code_vcs_error("corrupt tree object: " + oid);
				return 1;
			}
		}
		else if (type == "tag")
		{
			std::string target;

			if (code_vcs_gc_tag_target(payload, target) != 0)
			{
				code_vcs_error("corrupt tag object: " + oid);
				return 1;
			}
			queue.push_back(target);
		}
		else if (type != "blob")
		{
			code_vcs_warn("unknown object type, kept: " + type);
		}
	}
	return 0;
}

static int code_vcs_gc_remove_dir(const std::string &dir)
{
#if WINDOWS_OS
	if (RemoveDirectoryA(dir.c_str()) != 0) return 0;
#else
	if (rmdir(dir.c_str()) == 0) return 0;
#endif
	return -1;
}

//delete every loose object file objects/<2 hex>/<62 hex> that is not reachable; a file
//whose name is not an object name (leftover temporary file) is never touched and the fan
//directory is removed once it is empty. --dry-run only counts what would be pruned.
//loose_objects counts every loose object file seen, so "gc --pack" can derive how many
//objects remain (= loose_objects - pruned) without a second directory scan.
static int code_vcs_gc_prune(const std::string &objects_dir,
	const std::map<std::string, char> &reachable, bool dry_run, unsigned long long &pruned,
	unsigned long long *loose_objects)
{
	std::vector<std::string> fans;
	std::vector<int> fan_is_dir;
	size_t i;

	pruned = 0;
	if (loose_objects) *loose_objects = 0;
	if (code_vcs_list_dir(objects_dir, fans, fan_is_dir) != 0)
	{
		code_vcs_error("can not open object store: " + objects_dir);
		return 1;
	}
	for (i = 0; i < fans.size(); ++i)
	{
		std::string fan_dir;
		std::vector<std::string> names;
		std::vector<int> name_is_dir;
		size_t j;

		if (!fan_is_dir[i]) continue;
		if (fans[i].size() != 2 ||
			!code_vcs_gc_hex_char(fans[i][0]) || !code_vcs_gc_hex_char(fans[i][1])) continue;
		fan_dir = code_vcs_join(objects_dir, fans[i]);
		if (code_vcs_list_dir(fan_dir, names, name_is_dir) != 0)
		{
			code_vcs_error("can not open object directory: " + fan_dir);
			return 1;
		}
		for (j = 0; j < names.size(); ++j)
		{
			std::string oid;
			std::string full;
			size_t k;
			bool hex = true;

			if (name_is_dir[j]) continue;
			if (names[j].size() != 62) continue;//not an object name
			for (k = 0; k < names[j].size(); ++k)
			{
				if (!code_vcs_gc_hex_char(names[j][k]))
				{
					hex = false;
					break;
				}
			}
			if (!hex) continue;
			if (loose_objects) ++(*loose_objects);
			oid = code_vcs_lower(fans[i] + names[j]);
			if (reachable.find(oid) != reachable.end()) continue;
			++pruned;//counted even in --dry-run: the caller decides whether to report it
			if (dry_run) continue;
			full = code_vcs_join(fan_dir, names[j]);
			if (remove(full.c_str()) != 0)
			{
				code_vcs_error("can not remove unreachable object: " + oid);
				return 1;
			}
		}
		if (!dry_run) code_vcs_gc_remove_dir(fan_dir);//fails (ignored) while objects remain
	}
	return 0;
}

//gc --pack runs the P123 repack worker (reachable-only rebuild of objects.pack), but the
//command owns exactly one summary line: the worker's stdout is pointed at the null device for
//the duration of the call (its errors still go to stderr), so "vcs_repack=ok ..." never mixes
//with the gc line. When the redirect can not be set up the worker runs normally: the gc
//counters stay correct, only an extra stdout line would appear.
static int code_vcs_gc_repack_quiet(Ccode_vcs_pack &pack, Ccode_vcs &vcs)
{
	std::vector<std::string> args;
	int saved = -1;
	int null_fd = -1;
	int ret;

	args.push_back("repack");
	fflush(stdout);
#if WINDOWS_OS
	saved = _dup(_fileno(stdout));
	if (saved >= 0) null_fd = _open("NUL", _O_WRONLY);
	if (null_fd >= 0) (void)_dup2(null_fd, _fileno(stdout));
#else
	saved = dup(fileno(stdout));
	if (saved >= 0) null_fd = open("/dev/null", O_WRONLY);
	if (null_fd >= 0) (void)dup2(null_fd, fileno(stdout));
#endif
	ret = pack.cmd_repack(args, vcs);
	fflush(stdout);
	if (saved >= 0)
	{
#if WINDOWS_OS
		(void)_dup2(saved, _fileno(stdout));
		(void)_close(saved);
#else
		(void)dup2(saved, fileno(stdout));
		(void)close(saved);
#endif
	}
	if (null_fd >= 0)
	{
#if WINDOWS_OS
		(void)_close(null_fd);
#else
		(void)close(null_fd);
#endif
	}
	return ret;
}

Ccode_vcs_gc::Ccode_vcs_gc()
{
	this->my_init();
}

Ccode_vcs_gc::~Ccode_vcs_gc()
{
}

int Ccode_vcs_gc::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_gc";
	this->alias = "code_vcs_gc";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	return 0;
}

//P123: collect every reachability root (refs/heads, refs/tags, refs/remotes, HEAD, the old/new
//object names of logs/HEAD and logs/refs/...) and walk the object graph; every visited object
//is marked reachable. Shared by cmd_gc and the repack worker so both use exactly the same set.
int Ccode_vcs_gc::collect_reachable(std::map<std::string, char> &reachable)
{
	std::string head_ref;
	std::string head_sha;
	std::string logs_dir;
	std::vector<std::string> roots;

	reachable.clear();
	if (code_vcs_gc_ref_roots(*this->refs, roots) != 0) return 1;
	if (this->refs->read_head(head_ref, head_sha) < 0) return 1;
	if (!head_sha.empty()) roots.push_back(head_sha);
	if (code_vcs_gc_reflog_roots(*this->refs, code_vcs_join(this->repo_dir, "logs/HEAD"),
		roots) != 0)
	{
		return 1;
	}
	logs_dir = code_vcs_join(this->repo_dir, "logs/refs");
	if (code_vcs_dir_exists(logs_dir))
	{
		if (code_vcs_gc_log_dir(*this->refs, logs_dir, roots, 0) != 0) return 1;
	}
	return code_vcs_gc_walk(*this->odb, roots, reachable);
}

//vcs gc [--dry-run] [--pack]: walk refs + HEAD + reflogs, then prune the unreachable loose
//objects. Output is one summary line:
//  gc [--dry-run]       vcs_gc=ok reachable=N pruned=M[ dry_run=1]  (pruned=0 on dry-run)
//  gc --pack            vcs_gc=ok reachable=N pruned=M packed=K
//  gc --pack --dry-run  vcs_gc=ok reachable=N pruned=M packed=K dry_run=1
//--pack (P123) rebuilds objects.pack with the repack semantics after the reachable prune: only
//the reachable objects stay in the container (unreachable old pack records disappear), the
//reachable loose objects are packed and their loose copies and empty fan directories are
//removed. The packed objects stay readable through the odb loose-first/pack-fallback read path,
//so cat-file/log/checkout/verify keep working. --pack --dry-run writes nothing and reports the
//counts a real run would prune/pack; the plain P119 --dry-run keeps its fixed pruned=0 contract.
int Ccode_vcs_gc::cmd_gc(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	bool dry_run = false;
	bool use_pack = false;
	size_t i;
	std::string objects_dir;
	std::map<std::string, char> reachable;
	unsigned long long pruned = 0;
	unsigned long long loose_objects = 0;
	unsigned long long packed = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--dry-run")
		{
			dry_run = true;
		}
		else if (args[i] == "--pack")
		{
			use_pack = true;
		}
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			code_vcs_error("usage: gc [--dry-run] [--pack]");
			return 1;
		}
		else
		{
			code_vcs_error("usage: gc [--dry-run] [--pack]");
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	objects_dir = code_vcs_join(this->repo_dir, "objects");
	if (!code_vcs_dir_exists(objects_dir))
	{
		code_vcs_error("object store not found: " + objects_dir);
		return 1;
	}
	if (this->collect_reachable(reachable) != 0) return 1;
	if (use_pack)
	{
		if (code_vcs_gc_prune(objects_dir, reachable, dry_run, pruned, &loose_objects) != 0)
		{
			return 1;
		}
		packed = loose_objects - pruned;
		if (!dry_run &&
			(packed > 0 || code_vcs_file_exists(code_vcs_join(this->repo_dir, "objects.pack"))))
		{
			//P123: the pack is rebuilt with only the reachable objects (repack semantics); this
			//also removes the unreachable records an older cumulative pack may still hold
			if (code_vcs_gc_repack_quiet(vcs.pack, vcs) != 0) return 1;
		}
		if (dry_run)
		{
			printf("vcs_gc=ok reachable=%llu pruned=%llu packed=%llu dry_run=1\n",
				(unsigned long long)reachable.size(), pruned, packed);
		}
		else
		{
			printf("vcs_gc=ok reachable=%llu pruned=%llu packed=%llu\n",
				(unsigned long long)reachable.size(), pruned, packed);
		}
		return 0;
	}
	if (code_vcs_gc_prune(objects_dir, reachable, dry_run, pruned, nullptr) != 0) return 1;
	if (dry_run)
	{
		//P119 contract: a plain --dry-run always reports pruned=0 (it never counts the
		//would-be deletions), only gc --pack --dry-run reports the simulated counters
		printf("vcs_gc=ok reachable=%llu pruned=0 dry_run=1\n",
			(unsigned long long)reachable.size());
	}
	else
	{
		printf("vcs_gc=ok reachable=%llu pruned=%llu\n",
			(unsigned long long)reachable.size(), pruned);
	}
	return 0;
}

}

#ifndef CODE_VCS_GC_TEST
#define CODE_VCS_GC_TEST 0//1
#endif

#if CODE_VCS_GC_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
