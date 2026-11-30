#include "code_vcs.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if WINDOWS_OS
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#define CODE_VCS_DIFF_MAX ((size_t)(16*1024*1024))//diff skips a file whose side is larger
#define CODE_VCS_DIFF_MAX_LINES 200//changed output lines per file (cap, not counted as result)
#define CODE_VCS_DIFF_SIDE_LINES (CODE_VCS_DIFF_MAX_LINES / 2)//'-' / '+' output lines per file

//emit one simplified unified diff: '--- a/<path>', '+++ b/<path>', one '@@' hunk header,
//then '-' lines (old side) and '+' lines (new side); common prefix/suffix lines are trimmed,
//changed output is capped per file. Returns 0 emitted, 1 skipped (binary or oversized).
static int code_vcs_emit_diff(const std::string &path,
	const std::vector<unsigned char> &old_data, const std::vector<unsigned char> &new_data,
	unsigned long long &added, unsigned long long &removed, unsigned long long &skipped)
{
	std::vector<std::string> old_lines;
	std::vector<std::string> new_lines;
	size_t prefix = 0;
	size_t suffix = 0;
	size_t old_mid;
	size_t new_mid;
	size_t i;
	long long old_start;
	long long new_start;
	unsigned int emitted_neg = 0;
	unsigned int emitted_pos = 0;

	if (old_data.size() > CODE_VCS_DIFF_MAX || new_data.size() > CODE_VCS_DIFF_MAX ||
		code_vcs_payload_binary(old_data) || code_vcs_payload_binary(new_data))
	{
		++skipped;
		return 1;
	}
	code_vcs_split_lines(old_data, old_lines);
	code_vcs_split_lines(new_data, new_lines);
	while (prefix < old_lines.size() && prefix < new_lines.size() &&
		old_lines[prefix] == new_lines[prefix])
	{
		++prefix;
	}
	while (suffix < old_lines.size() - prefix && suffix < new_lines.size() - prefix &&
		old_lines[old_lines.size() - 1 - suffix] == new_lines[new_lines.size() - 1 - suffix])
	{
		++suffix;
	}
	old_mid = old_lines.size() - prefix - suffix;
	new_mid = new_lines.size() - prefix - suffix;
	if (old_mid == 0 && new_mid == 0) return 0;
	added += new_mid;
	removed += old_mid;
	old_start = (long long)prefix + (old_mid > 0 ? 1 : 0);
	new_start = (long long)prefix + (new_mid > 0 ? 1 : 0);
	printf("--- a/%s\n", path.c_str());
	printf("+++ b/%s\n", path.c_str());
	printf("@@ -%lld,%llu +%lld,%llu @@\n", old_start, (unsigned long long)old_mid,
		new_start, (unsigned long long)new_mid);
	for (i = 0; i < old_mid && emitted_neg < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_neg)
	{
		printf("-%s\n", old_lines[prefix + i].c_str());
	}
	for (i = 0; i < new_mid && emitted_pos < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_pos)
	{
		printf("+%s\n", new_lines[prefix + i].c_str());
	}
	return 0;
}

int Ccode_vcs::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs";
	this->alias = "code_vcs";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->refs.odb = &this->odb;
	this->tree.odb = &this->odb;
	this->tree.refs = &this->refs;
	this->tree.index = &this->index;
	this->commit.odb = &this->odb;
	this->merge.odb = &this->odb;
	this->merge.refs = &this->refs;
	this->merge.index = &this->index;
	this->merge.tree = &this->tree;
	this->merge.commit = &this->commit;
	this->remote.odb = &this->odb;
	this->remote.refs = &this->refs;
	this->remote.tree = &this->tree;
	this->remote.commit = &this->commit;
	this->gc.odb = &this->odb;
	this->gc.refs = &this->refs;
	this->odb.cwd.clear();
	this->sync_repo();
	return 0;
}

Ccode_vcs::Ccode_vcs()
{
	this->my_init();
}

Ccode_vcs::~Ccode_vcs()
{
}

//publish the repository location to the odb/refs/index/tree/commit/merge components
void Ccode_vcs::sync_repo()
{
	this->odb.repo_dir = this->repo_dir;
	this->refs.repo_dir = this->repo_dir;
	this->index.cwd = this->cwd;
	this->index.repo_root = this->repo_root;
	this->index.repo_dir = this->repo_dir;
	this->tree.cwd = this->cwd;
	this->tree.repo_root = this->repo_root;
	this->tree.repo_dir = this->repo_dir;
	this->commit.cwd = this->cwd;
	this->commit.repo_root = this->repo_root;
	this->commit.repo_dir = this->repo_dir;
	this->merge.cwd = this->cwd;
	this->merge.repo_root = this->repo_root;
	this->merge.repo_dir = this->repo_dir;
	this->remote.cwd = this->cwd;
	this->remote.repo_root = this->repo_root;
	this->remote.repo_dir = this->repo_dir;
	this->gc.cwd = this->cwd;
	this->gc.repo_root = this->repo_root;
	this->gc.repo_dir = this->repo_dir;
}

int Ccode_vcs::run(std::vector<std::string> &args)
{
	int ret;

	this->cwd = code_vcs_get_cwd();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb.cwd = this->cwd;
	this->sync_repo();
	if (this->cwd.empty())
	{
		code_vcs_error("can not get current working directory");
		ret = 1;
	}
	else if (args.empty())
	{
		code_vcs_error("missing subcommand (try: help)");
		ret = 1;
	}
	else
	{
		const std::string cmd = args[0];
		if (cmd == "init") ret = this->cmd_init(args);
		else if (cmd == "hash-object") ret = this->cmd_hash_object(args);
		else if (cmd == "cat-file") ret = this->cmd_cat_file(args);
		else if (cmd == "rev-parse") ret = this->cmd_rev_parse(args);
		else if (cmd == "status") ret = this->cmd_status(args);
		else if (cmd == "write-tree") ret = this->cmd_write_tree(args);
		else if (cmd == "add") ret = this->cmd_add(args);
		else if (cmd == "commit") ret = this->cmd_commit(args);
		else if (cmd == "log") ret = this->cmd_log(args);
		else if (cmd == "diff") ret = this->cmd_diff(args);
		else if (cmd == "rev-list") ret = this->cmd_rev_list(args);
		else if (cmd == "branch") ret = this->cmd_branch(args);
		else if (cmd == "tag") ret = this->cmd_tag(args);
		else if (cmd == "checkout") ret = this->cmd_checkout(args);
		else if (cmd == "merge") ret = this->cmd_merge(args);
		else if (cmd == "cherry-pick") ret = this->cmd_cherry_pick(args);
		else if (cmd == "rebase") ret = this->cmd_rebase(args);
		else if (cmd == "read-tree") ret = this->cmd_read_tree(args);
		else if (cmd == "ls-files") ret = this->cmd_ls_files(args);
		else if (cmd == "remote") ret = this->cmd_remote(args);
		else if (cmd == "fetch") ret = this->cmd_fetch(args);
		else if (cmd == "push") ret = this->cmd_push(args);
		else if (cmd == "clone") ret = this->cmd_clone(args);
		else if (cmd == "reflog") ret = this->cmd_reflog(args);
		else if (cmd == "reset") ret = this->cmd_reset(args);
		else if (cmd == "gc") ret = this->cmd_gc(args);
		else if (cmd == "help" || cmd == "-h" || cmd == "--help" || cmd == "/?") ret = this->cmd_help();
		else
		{
			code_vcs_error("unknown subcommand: " + cmd);
			ret = 1;
		}
	}
	this->main_return_value = ret;
	return ret;
}

int Ccode_vcs::cmd_help()
{
	printf("usage:code_vcs <subcommand> [args]\n");
	printf("subcommands:\n");
	printf("  init [dir]              create the .code repository skeleton\n");
	printf("  init --bare [dir]       create the .code skeleton without a work tree (remote side)\n");
	printf("  hash-object [-w] <file> hash a blob, -w stores it in .code/objects\n");
	printf("  cat-file -t <sha>       print object type\n");
	printf("  cat-file -p <sha>       print object payload to stdout (meta goes to stderr)\n");
	printf("  rev-parse <rev>         resolve HEAD | refs/heads/<name> | <name>\n");
	printf("  status [--short]        compare work tree files with .code/index\n");
	printf("  status --porcelain      three-way HEAD/index/work tree status as XY lines\n");
	printf("                          conflict codes: UU both modified, AA both added, DU deleted by us, UD deleted by them\n");
	printf("  diff [--cached]         simplified line diff: work tree vs index, or index vs HEAD\n");
	printf("  rev-list [--max-count N] walk first-parent commit history from HEAD\n");
	printf("  add <path>...           hash blobs and stage them in .code/index\n");
	printf("  write-tree              build and write tree objects from the index\n");
	printf("  commit -m <msg> [-a]    write-tree + commit object + update refs/heads/master\n");
	printf("                          refused while .code/MERGE_HEAD exists (use merge --continue or --abort)\n");
	printf("                          refused while a cherry-pick or rebase is in progress (continue/abort it first)\n");
	printf("  log                     walk the commit history from HEAD\n");
	printf("  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)\n");
	printf("  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag\n");
	printf("  checkout <branch|commit> switch branch or detach HEAD, overwrite the work tree\n");
	printf("                          refused while a merge, cherry-pick or rebase is in progress\n");
	printf("  merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>] [--no-markers]  fast-forward or three-way merge\n");
	printf("  merge --abort           restore the HEAD tree into work tree/index and drop the merge state\n");
	printf("  merge --continue        commit a resolved merge: stage-0 index, parents HEAD+MERGE_HEAD, reflog\n");
	printf("                          conflict marker style: VCS_MERGE_CONFLICT_STYLE=diff3 adds a \"||||||| base\" section\n");
	printf("  cherry-pick <commit> [--no-commit]  three-way pick of one commit onto HEAD\n");
	printf("                          base = first parent of <commit>, ours = HEAD tree, theirs = <commit> tree\n");
	printf("                          clean: new commit (source author, local committer, parent HEAD) + ref/reflog\n");
	printf("                          --no-commit: stage the merged result only, no commit and no ref move\n");
	printf("  cherry-pick --continue  commit the resolved stage-0 index (author/message from CHERRY_PICK_HEAD)\n");
	printf("  cherry-pick --abort     restore the HEAD tree into work tree/index and drop CHERRY_PICK_* state\n");
	printf("                          a conflict writes markers, index stages 1/2/3 and CHERRY_PICK_HEAD/CHERRY_PICK_MSG\n");
	printf("  rebase <upstream>       up-to-date | fast-forward | replay first-parent commits onto <upstream>\n");
	printf("                          each replayed commit keeps its author; the current ref moves per pick (reflog)\n");
	printf("  rebase --continue       commit the resolved index, then replay the remaining REBASE_TODO commits\n");
	printf("  rebase --abort          restore ORIG_HEAD into work tree/index and drop the rebase state\n");
	printf("                          a conflict writes markers, index stages 1/2/3 and REBASE_HEAD/REBASE_UPSTREAM/\n");
	printf("                          REBASE_TODO/ORIG_HEAD state (VCS_MERGE_CONFLICT_STYLE selects the markers)\n");
	printf("  read-tree [--index <path>]  read a git index (v2/v3) or the text .code/index, print the entry count\n");
	printf("  ls-files [--stage]      list index entries as mode oid [stage] path\n");
	printf("  remote                  list remotes: vcs_remote_line <name> <path>, then vcs_remote=ok remotes=N\n");
	printf("  remote add <name> <path>    record remote.<name>.url=<path> in .code/config (atomic write)\n");
	printf("  remote remove <name>    drop a configured remote\n");
	printf("  fetch <remote>          copy a local .code remote object store and update refs/remotes/<name>/<branch>\n");
	printf("  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD\n");
	printf("                          a missing remote path is initialized with init --bare first\n");
	printf("  clone <path> <dir>      clone a local .code repository and materialize its HEAD tree\n");
	printf("  reflog [show] [--limit N]  print reflog lines vcs_reflog_line <old> <new> <ident> <msg>\n");
	printf("  reset [--soft|--mixed|--hard] [<rev>]  move the current ref to <rev> (default --mixed HEAD)\n");
	printf("                          --soft: ref only; --mixed: ref+index; --hard: ref+index+work tree (overwrites local changes)\n");
	printf("  gc [--dry-run]          prune loose objects unreachable from refs/HEAD/reflogs; --dry-run only reports\n");
	printf("  help                    print this help\n");
	return 0;
}

bool Ccode_vcs::find_repo()
{
	std::string dir = this->cwd;
	int depth = 0;

	this->repo_root.clear();
	this->repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;
		if (code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			this->repo_root = dir;
			this->repo_dir = code_vcs_join(dir, ".code");
			this->sync_repo();
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
}

//index-aware repository finder (P112): read-tree/ls-files must work in a plain
//git repository, so .git counts as a repository root here; find_repo() keeps the
//.code-only behavior every other subcommand relies on
bool Ccode_vcs::find_index_repo()
{
	std::string dir = this->cwd;
	int depth = 0;

	this->repo_root.clear();
	this->repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;

		if (code_vcs_dir_exists(code_vcs_join(dir, ".git")) ||
			code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			this->repo_root = dir;
			this->repo_dir = code_vcs_join(dir, ".code");
			this->sync_repo();
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
}

int Ccode_vcs::cmd_init(std::vector<std::string> &args)
{
	std::string root;
	std::string err;
	int bare = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--bare") bare = 1;
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else if (root.empty()) root = args[i];
		else
		{
			code_vcs_error("usage: init [--bare] [dir]");
			return 1;
		}
	}
	if (root.empty()) root = this->cwd;
	if (!code_vcs_is_abs(root)) root = code_vcs_join(this->cwd, root);
	root = code_vcs_normalize(root);
	//the bare skeleton is the same file layout as a work tree repository; --bare only
	//documents that the directory is meant to stay a remote side without a work tree
	if (code_vcs_init_bare_repo(root, err) != 0)
	{
		code_vcs_error(err);
		return 1;
	}
	this->repo_root = root;
	this->repo_dir = code_vcs_join(root, ".code");
	this->sync_repo();
	if (bare) printf("vcs_init=ok repo=%s bare=1\n", root.c_str());
	else printf("vcs_init=ok repo=%s\n", root.c_str());
	return 0;
}

int Ccode_vcs::cmd_hash_object(std::vector<std::string> &args)
{
	int write_object = 0;
	std::string file;
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	std::string sha;
	size_t i;
	int ret;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];
		if (a == "-w" || a == "--write") write_object = 1;
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (file.empty()) file = a;
		else
		{
			code_vcs_error("usage: hash-object [-w] <file>");
			return 1;
		}
	}
	if (file.empty())
	{
		code_vcs_error("usage: hash-object [-w] <file>");
		return 1;
	}
	ret = this->odb.read_file(file, payload, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("file too large (max 64 MiB): " + file);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + file);
		return 1;
	}
	if (this->odb.build_blob(payload, blob) != 0 || this->odb.hash_blob(blob, sha) != 0) return 1;
	if (write_object)
	{
		if (!this->find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
			return 1;
		}
		if (this->odb.store_object(sha, blob) != 0) return 1;
		printf("vcs_hash=ok sha256=%s stored=1\n", sha.c_str());
	}
	else
	{
		printf("vcs_hash=ok sha256=%s stored=0\n", sha.c_str());
	}
	return 0;
}

int Ccode_vcs::cmd_cat_file(std::vector<std::string> &args)
{
	const char *mode = nullptr;
	std::string rev;
	std::string sha;
	std::vector<unsigned char> blob;
	std::string type;
	unsigned long long payload_size = 0;
	size_t offset = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "-t") mode = "t";
		else if (args[i] == "-p") mode = "p";
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else if (rev.empty()) rev = args[i];
		else
		{
			code_vcs_error("usage: cat-file -t|-p <sha>");
			return 1;
		}
	}
	if (!mode || rev.empty())
	{
		code_vcs_error("usage: cat-file -t|-p <sha>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
	}
	else if (this->refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	if (this->odb.read_object(sha, blob) != 0) return 1;
	if (code_vcs_parse_header(blob, type, payload_size, offset) != 0)
	{
		code_vcs_error("corrupt object: " + sha);
		return 1;
	}
	if (0 == strcmp(mode, "t"))
	{
		printf("vcs_type=%s\n", type.c_str());
		return 0;
	}
#if WINDOWS_OS
	//payload is raw bytes: switch stdout to binary so '\n' is not translated to CRLF
	if (_setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		code_vcs_error("can not set stdout to binary mode");
		return 1;
	}
#endif
	if (payload_size > 0)
	{
		if (fwrite(&blob[offset], 1, (size_t)payload_size, stdout) != (size_t)payload_size)
		{
			code_vcs_error("can not write object payload to stdout");
			return 1;
		}
	}
	if (fflush(stdout) != 0)
	{
		code_vcs_error("can not flush stdout");
		return 1;
	}
	fprintf(stderr, "vcs_cat=ok type=%s size=%llu\n", type.c_str(), payload_size);
	return 0;
}

int Ccode_vcs::cmd_rev_parse(std::vector<std::string> &args)
{
	std::string rev;
	std::string sha;

	if (args.size() != 2 || args[1].empty())
	{
		code_vcs_error("usage: rev-parse <rev>");
		return 1;
	}
	rev = args[1];
	code_vcs_trim(rev);
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	printf("vcs_rev=%s\n", sha.c_str());
	return 0;
}

int Ccode_vcs::add_path(const std::string &arg, std::map<std::string, std::string> &changes)
{
	std::string full;
	std::string rel;
	bool is_dir;
	int ret;

	if (arg.empty())
	{
		code_vcs_error("path not found: " + arg);
		return 1;
	}
	if (code_vcs_is_abs(arg)) full = code_vcs_normalize(arg);
	else full = code_vcs_normalize(code_vcs_join(this->cwd, arg));
	is_dir = code_vcs_dir_exists(full);
	if (!is_dir && !code_vcs_file_exists(full))
	{
		code_vcs_error("path not found: " + arg);
		return 1;
	}
	if (code_vcs_link_exists(full))
	{
		code_vcs_error("can not add symbolic link: " + arg);
		return 1;
	}
	if (this->tree.rel_from_root(full, rel) != 0)
	{
		code_vcs_error("path is outside repository: " + arg);
		return 1;
	}
	if (rel == ".code" || (rel.size() >= 6 && rel.compare(0, 6, ".code/") == 0))
	{
		code_vcs_error("can not add repository internals: " + rel);
		return 1;
	}
	if (!rel.empty())
	{
		//reject a path that reaches the work tree through any symlink/reparse component
		std::vector<std::string> parts;
		std::string check = this->repo_root;
		size_t i;

		if (!code_vcs_path_split(rel, parts))
		{
			code_vcs_error("invalid index path: " + rel);
			return 1;
		}
		for (i = 0; i < parts.size(); ++i)
		{
			check = code_vcs_join(check, parts[i]);
			if (code_vcs_link_exists(check))
			{
				code_vcs_error("can not add symbolic link: " + rel);
				return 1;
			}
		}
	}
	if (is_dir) return this->tree.walk_add(full, rel, 0, changes);
	ret = this->tree.add_file(full, rel, changes);
	return ret;
}

int Ccode_vcs::cmd_add(std::vector<std::string> &args)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> changes;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> targets;
	size_t i;

	if (args.size() < 2)
	{
		code_vcs_error("usage: add <path>...");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	for (i = 1; i < args.size(); ++i)
	{
		std::string full;

		if (args[i].empty())
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		full = code_vcs_is_abs(args[i]) ? code_vcs_normalize(args[i]) :
			code_vcs_normalize(code_vcs_join(this->cwd, args[i]));
		if (!code_vcs_file_exists(full) && !code_vcs_dir_exists(full))
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		targets.push_back(args[i]);
	}
	if (this->tree.load_index(index) != 0) return 1;
	for (i = 0; i < targets.size(); ++i)
	{
		if (this->add_path(targets[i], changes) != 0) return 1;
	}
	if (!changes.empty())
	{
		std::map<std::string, unsigned int> stages;

		for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
		if (this->merge_index_stages(stages) != 0) return 1;
		if (stages.empty())
		{
			if (this->tree.save_index(index) != 0) return 1;
		}
		else
		{
			//P114: resolving one path of a multi-path conflict must not drop the stages of
			//the other paths; keep every entry of another path and write stage 0 for the
			//added paths, so merge --continue still refuses until all conflicts are resolved
			std::string index_path = code_vcs_join(this->repo_dir, "index");
			std::vector<code_vcs_index_entry> entries;
			std::vector<code_vcs_index_entry> saved;
			std::string source;
			bool keep_stage = false;
			size_t k;

			if (this->index.read_index(index_path, entries, source) != 0) return 1;
			for (k = 0; k < entries.size(); ++k)
			{
				if (changes.find(entries[k].path) != changes.end()) continue;
				saved.push_back(entries[k]);
			}
			for (it = changes.begin(); it != changes.end(); ++it)
			{
				code_vcs_index_entry entry;

				entry.path = it->first;
				entry.oid = it->second;
				entry.mode = 0100644u;
				entry.stage = 0;
				saved.push_back(entry);
			}
			for (k = 0; k < saved.size(); ++k)
			{
				if (saved[k].stage != 0) keep_stage = true;
			}
			if (keep_stage)
			{
				if (this->index.save_binary_index(index_path, saved) != 0) return 1;
			}
			else if (this->tree.save_index(index) != 0) return 1;//last conflict resolved: L1 text again
		}
	}
	for (it = changes.begin(); it != changes.end(); ++it)
	{
		printf("vcs_add_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	printf("vcs_add=ok added=%u\n", (unsigned int)changes.size());
	return 0;
}

int Ccode_vcs::cmd_write_tree(std::vector<std::string> &args)
{
	std::string oid;
	size_t files = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: write-tree");		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->tree.write_index_tree(oid, files) != 0) return 1;
	printf("vcs_write_tree=ok tree=%s entries=%llu\n", oid.c_str(),
		(unsigned long long)files);
	return 0;
}

//read the merge stages of .code/index: path -> bitmask 1<<stage (bit 1 base stage 1,
//bit 2 ours stage 2, bit 3 theirs stage 3); a missing index or one with only stage-0
//entries yields an empty map, i.e. there is no merge conflict to report
int Ccode_vcs::merge_index_stages(std::map<std::string, unsigned int> &stages)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::vector<code_vcs_index_entry> entries;
	std::string source;
	size_t i;

	stages.clear();
	if (!code_vcs_file_exists(path)) return 0;
	if (this->index.read_index(path, entries, source) != 0) return 1;
	for (i = 0; i < entries.size(); ++i)
	{
		if (entries[i].stage == 0) continue;
		stages[entries[i].path] |= 1u << entries[i].stage;
	}
	return 0;
}

//three-way status (HEAD commit tree vs .code/index vs work tree); output is one
//'vcs_status_line <XY> <path>' line per changed path, '_' marks an empty column:
//X = index vs HEAD: 'A' added, 'M' modified, 'D' deleted, '_' same;
//Y = work tree vs index: 'M' modified, 'D' deleted, '_' same;
//"??" untracked; deleted files keep the other column empty ("D_", "_D");
//an unmerged path (index stage 1/2/3) prints the git conflict code UU (both
//modified), AA (both added), DU (deleted by us) or UD (deleted by them) instead of
//the two columns and is counted only in the summary's conflicts=<n> field, which is
//appended only when n > 0 so a conflict-free summary stays byte-identical
int Ccode_vcs::status_porcelain()
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, unsigned int> stages;
	std::map<std::string, std::string> conflict_codes;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::string>::const_iterator cit;
	std::map<std::string, unsigned int>::const_iterator sit;
	std::vector<std::string> paths;
	unsigned int staged = 0;
	unsigned int unstaged = 0;
	unsigned int untracked = 0;
	unsigned int conflicts = 0;
	size_t i;

	if (this->tree.load_index(index) != 0) return 1;
	if (this->merge_index_stages(stages) != 0) return 1;
	if (this->refs.head_tree_files(head) != 0) return 1;
	if (this->tree.walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (sit = stages.begin(); sit != stages.end(); ++sit)
	{
		conflict_codes[sit->first] = code_vcs_conflict_code(sit->second);
	}
	for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	for (it = worktree.begin(); it != worktree.end(); ++it) paths.push_back(it->first);
	for (cit = conflict_codes.begin(); cit != conflict_codes.end(); ++cit)
	{
		paths.push_back(cit->first);//an unmerged path may be in none of the three sides
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator ci = conflict_codes.find(path);
		std::map<std::string, std::string>::const_iterator hi;
		std::map<std::string, std::string>::const_iterator ii;
		std::map<std::string, std::string>::const_iterator wi;
		bool in_head;
		bool in_index;
		bool in_work;
		char x = '_';
		char y = '_';

		if (ci != conflict_codes.end())
		{
			printf("vcs_status_line %s %s\n", ci->second.c_str(), path.c_str());
			++conflicts;
			continue;
		}
		hi = head.find(path);
		ii = index.find(path);
		wi = worktree.find(path);
		in_head = hi != head.end();
		in_index = ii != index.end();
		in_work = wi != worktree.end();
		if (!in_head && !in_index)
		{
			printf("vcs_status_line ?? %s\n", path.c_str());
			++untracked;
			continue;
		}
		if (!in_head && in_index) x = 'A';
		else if (in_head && !in_index) x = 'D';
		else if (code_vcs_lower(hi->second) != code_vcs_lower(ii->second)) x = 'M';
		if (in_index)
		{
			if (!in_work) y = 'D';
			else if (!wi->second.empty() && code_vcs_lower(wi->second) != code_vcs_lower(ii->second)) y = 'M';
		}
		if (x == 'A' || x == 'M' || x == 'D') ++staged;
		if (y == 'M' || y == 'D') ++unstaged;
		if (x == '_' && y == '_') continue;//tracked and unchanged: nothing to report
		printf("vcs_status_line %c%c %s\n", x, y, path.c_str());
	}
	if (conflicts > 0)
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u conflicts=%u\n",
			staged, unstaged, untracked, conflicts);
	}
	else
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u\n", staged, unstaged, untracked);
	}
	return 0;
}

int Ccode_vcs::walk_status(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
	int &untracked, int &modified)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("work tree too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open work tree: " + dir);
			return 1;
		}
		code_vcs_warn("can not open directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string child_rel = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);

		if (depth == 0 && names[i] == ".code") continue;//never report the repository itself
		if (full.size() > CODE_VCS_MAX_PATH)
		{
			code_vcs_warn("path too long, skipped: " + full);
			continue;
		}
		if (is_dir[i])
		{
			if (this->walk_status(full, child_rel, depth + 1, index, hits, untracked, modified) != 0) return 1;
			continue;
		}
		{
			std::map<std::string, std::string>::const_iterator it = index.find(child_rel);
			if (it == index.end())
			{
				hits[child_rel] = "??";
				++untracked;
				continue;
			}
			{
				std::string sha;
				int ret = this->odb.hash_file_blob(full, sha);
				if (ret == 1)
				{
					code_vcs_warn("file too large, skipped: " + child_rel);
					continue;
				}
				if (ret != 0)
				{
					code_vcs_warn("can not read file: " + child_rel);
					continue;
				}
				if (code_vcs_lower(it->second) != sha)
				{
					hits[child_rel] = "M";
					++modified;
				}
			}
		}
	}
	return 0;
}

int Ccode_vcs::cmd_status(std::vector<std::string> &args)
{
	int short_mode = 0;
	int porcelain = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> hits;
	std::map<std::string, std::string>::const_iterator it;
	int untracked = 0;
	int modified = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--short" || args[i] == "-s") short_mode = 1;
		else if (args[i] == "--porcelain") porcelain = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (porcelain) return this->status_porcelain();//new three-way XY mode
	if (this->tree.load_index(index) != 0) return 1;
	if (this->walk_status(this->repo_root, "", 0, index, hits, untracked, modified) != 0) return 1;
	if (!short_mode) printf("vcs_status=ok untracked=%d modified=%d\n", untracked, modified);
	for (it = hits.begin(); it != hits.end(); ++it)
	{
		printf("vcs_status_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	return 0;
}

//line diff: default compares work tree vs index, --cached compares index vs HEAD;
//output per changed text file: '--- a/<path>', '+++ b/<path>', '@@ ... @@', '-'/'+' lines;
//binary or oversized sides are skipped and counted; no changes => files=0 exit 0
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
	int cached = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	const std::map<std::string, std::string> *old_map = nullptr;
	const std::map<std::string, std::string> *new_map = nullptr;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> paths;
	std::string head_ref;
	std::string head_sha;
	unsigned long long added = 0;
	unsigned long long removed = 0;
	unsigned long long skipped = 0;
	unsigned int files = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--cached") cached = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->tree.load_index(index) != 0) return 1;
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (!cached && head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (cached)
	{
		if (this->refs.head_tree_files(head) != 0) return 1;
		old_map = &head;
		new_map = &index;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
		for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	}
	else
	{
		if (this->tree.walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
		old_map = &index;
		new_map = &worktree;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator oi = old_map->find(path);
		std::map<std::string, std::string>::const_iterator ni = new_map->find(path);
		bool in_old = oi != old_map->end();
		bool in_new = ni != new_map->end();
		std::vector<unsigned char> old_payload;
		std::vector<unsigned char> new_payload;

		if (in_old && in_new &&
			code_vcs_lower(oi->second) == code_vcs_lower(ni->second)) continue;
		if (!cached && in_new && ni->second.empty())
		{
			code_vcs_warn("file content unknown, skipped: " + path);
			++skipped;
			continue;
		}
		if (in_old)
		{
			if (this->odb.read_blob_payload(code_vcs_lower(oi->second), old_payload) != 0) return 1;
		}
		if (in_new)
		{
			if (cached)
			{
				if (this->odb.read_blob_payload(code_vcs_lower(ni->second), new_payload) != 0) return 1;
			}
			else
			{
				int ret = this->odb.read_file(code_vcs_native_path(this->repo_root, path),
					new_payload, CODE_VCS_DIFF_MAX);

				if (ret == 1)
				{
					++skipped;
					continue;
				}
				if (ret != 0)
				{
					code_vcs_error("can not read file: " + path);
					return 1;
				}
			}
		}
		if (code_vcs_emit_diff(path, old_payload, new_payload, added, removed, skipped) == 0)
		{
			++files;
		}
	}
	printf("vcs_diff=ok files=%u added=%llu removed=%llu skipped=%llu\n", files, added, removed, skipped);
	return 0;
}

//vcs branch [<name> [<rev>]]: no name lists refs/heads (current branch gets a " *" suffix);
//a name creates refs/heads/<name> at <rev> (default HEAD) through ref lock file + rename
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string ref_name;
	std::string oid;
	std::string head_ref;
	std::string head_sha;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		if (name.empty()) name = a;
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: branch [<name> [<rev>]]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int branches = 0;

		if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
		if (this->refs.list_refs("refs/heads", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/heads/"));
			const char *marker = (!head_ref.empty() && head_ref == it->first) ? " *" : "";

			printf("vcs_branch_line %s %s%s\n", short_name.c_str(), it->second.c_str(), marker);
			++branches;
		}
		printf("vcs_branch=ok branches=%u\n", branches);
		return 0;
	}
	if (!code_vcs_is_valid_short_ref_name("refs/heads/", name))
	{
		code_vcs_error("invalid branch name: " + name);
		return 1;
	}
	if (this->refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/heads/" + name;
	if (this->refs.ref_exists(ref_name))
	{
		code_vcs_error("branch already exists: " + name);
		return 1;
	}
	if (this->refs.create_ref_locked(ref_name, oid) != 0) return 1;
	printf("vcs_branch=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
	return 0;
}

//vcs tag [<name> [<rev>]] [-m <msg>]: no name lists refs/tags (annotated tags are peeled);
//-m writes a git-format "tag" object, otherwise the ref points at the commit directly
int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string message;
	std::string ref_name;
	std::string oid;
	bool have_message = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (name.empty()) name = a;
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int tags = 0;

		if (have_message)
		{
			code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
		if (this->refs.list_refs("refs/tags", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/tags/"));
			std::string peeled;

			if (this->refs.peel_tag(it->second, peeled) != 0)
			{
				code_vcs_error("can not peel tag: " + short_name);
				return 1;
			}
			printf("vcs_tag_line %s %s\n", short_name.c_str(), peeled.c_str());
			++tags;
		}
		printf("vcs_tag=ok tags=%u\n", tags);
		return 0;
	}
	if (!code_vcs_is_valid_short_ref_name("refs/tags/", name))
	{
		code_vcs_error("invalid tag name: " + name);
		return 1;
	}
	if (this->refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/tags/" + name;
	if (this->refs.ref_exists(ref_name))
	{
		code_vcs_error("tag already exists: " + name);
		return 1;
	}
	if (!have_message)
	{
		if (this->refs.create_ref_locked(ref_name, oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
		return 0;
	}
	{
		std::string tag_oid;
		std::string text;
		std::string ident_text;
		std::vector<unsigned char> payload;
		code_vcs_ident ident;

		if (message.size() > CODE_VCS_MAX_MESSAGE)
		{
			code_vcs_error("tag message too long (max 1 MiB)");
			return 1;
		}
		code_vcs_strip_trailing_newlines(message);
		if (this->commit.read_ident("", "", ident) != 0) return 1;
		ident_text = code_vcs_ident_text(ident);
		//git tag object payload: object/type/tag/tagger headers, blank line, message + '\n'
		//(an empty message ends at the blank line, which is what git writes as well)
		text = "object " + oid + "\n" + "type commit\n" + "tag " + name + "\n" +
			"tagger " + ident_text + "\n" + "\n";
		payload.assign(text.begin(), text.end());
		if (!message.empty())
		{
			payload.insert(payload.end(), message.begin(), message.end());
			payload.push_back((unsigned char)'\n');
		}
		if (this->odb.write_object("tag", payload, tag_oid) != 0) return 1;
		if (this->refs.create_ref_locked(ref_name, tag_oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s object=%s\n", name.c_str(), tag_oid.c_str(), oid.c_str());
	}
	return 0;
}

//P115: the commit/history commands and checkout now live in the Ccode_vcs_commit and
//Ccode_vcs_tree workers; the command object keeps the dispatch entry point only.
//P117: the commit/checkout guards for a stopped cherry-pick or rebase are checked here,
//so the merge/commit/tree workers stay unchanged (merge in progress keeps its own guard).
int Ccode_vcs::cmd_commit(std::vector<std::string> &args)
{
	if (this->find_repo())
	{
		if (code_vcs_cherry_pick_in_progress(this->repo_dir))
		{
			code_vcs_error("cherry-pick in progress (use cherry-pick --continue or --abort)");
			return 1;
		}
		if (code_vcs_rebase_in_progress(this->repo_dir))
		{
			code_vcs_error("rebase in progress (use rebase --continue or --abort)");
			return 1;
		}
	}
	return this->commit.cmd_commit(args, *this);
}

int Ccode_vcs::cmd_log(std::vector<std::string> &args)
{
	return this->commit.cmd_log(args, *this);
}

int Ccode_vcs::cmd_rev_list(std::vector<std::string> &args)
{
	return this->commit.cmd_rev_list(args, *this);
}

//vcs checkout <branch|commit>: materialize the target commit tree (tree worker, P115);
//P117 refuses the switch while a cherry-pick or rebase is stopped
int Ccode_vcs::cmd_checkout(std::vector<std::string> &args)
{
	if (this->find_repo())
	{
		if (code_vcs_cherry_pick_in_progress(this->repo_dir))
		{
			code_vcs_error("cherry-pick in progress (use cherry-pick --continue or --abort)");
			return 1;
		}
		if (code_vcs_rebase_in_progress(this->repo_dir))
		{
			code_vcs_error("rebase in progress (use rebase --continue or --abort)");
			return 1;
		}
	}
	return this->tree.cmd_checkout(args, *this);
}

//vcs merge <branch|oid> ...: the three-way merge engine, the conflict marker writer
//and the merge state (MERGE_HEAD/MERGE_MSG/MERGE_NAME, abort/continue) live in the
//Ccode_vcs_merge worker (P116); the command object only delegates.
int Ccode_vcs::cmd_merge(std::vector<std::string> &args)
{
	return this->merge.cmd_merge(args, *this);
}

//vcs cherry-pick <commit> [--no-commit] | --continue | --abort: the P117 pick engine
//(three-way merge against the first parent, CHERRY_PICK_* state) lives in the merge worker
int Ccode_vcs::cmd_cherry_pick(std::vector<std::string> &args)
{
	return this->merge.cmd_cherry_pick(args, *this);
}

//vcs rebase <upstream> | --continue | --abort: the P117 replay engine (REBASE_* state,
//ORIG_HEAD, per-pick ref moves) lives in the merge worker
int Ccode_vcs::cmd_rebase(std::vector<std::string> &args)
{
	return this->merge.cmd_rebase(args, *this);
}

//P118: the local path remote protocol (remote/fetch/push/clone) lives in Ccode_vcs_remote;
//the command object only delegates, so the existing commands and their guards stay unchanged
int Ccode_vcs::cmd_remote(std::vector<std::string> &args)
{
	return this->remote.cmd_remote(args, *this);
}

int Ccode_vcs::cmd_fetch(std::vector<std::string> &args)
{
	return this->remote.cmd_fetch(args, *this);
}

int Ccode_vcs::cmd_push(std::vector<std::string> &args)
{
	return this->remote.cmd_push(args, *this);
}

int Ccode_vcs::cmd_clone(std::vector<std::string> &args)
{
	return this->remote.cmd_clone(args, *this);
}

//vcs read-tree [--index <path>]: read a git index (DIRC v2/v3, sha1 or sha256
//object names) or the native text L1 .code/index and report the entry count;
//default file is <repo_root>/.git/index, falling back to <repo_root>/.code/index
int Ccode_vcs::cmd_read_tree(std::vector<std::string> &args)
{
	std::string index_path;
	int explicit_path = 0;
	size_t i;
	std::vector<code_vcs_index_entry> entries;
	std::string source;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--index")
		{
			if (i + 1 >= args.size() || args[i + 1].empty())
			{
				code_vcs_error("usage: read-tree [--index <path>]");
				return 1;
			}
			index_path = args[++i];
			explicit_path = 1;
		}
		else if (a.size() > 8 && a.compare(0, 8, "--index=") == 0)
		{
			index_path = a.substr(8);
			explicit_path = 1;
			if (index_path.empty())
			{
				code_vcs_error("usage: read-tree [--index <path>]");
				return 1;
			}
		}
		else
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: read-tree [--index <path>]");
			return 1;
		}
	}
	if (!explicit_path)
	{
		if (!this->find_index_repo())
		{
			code_vcs_error("not a repository (no .git or .code directory from " + this->cwd + ")");
			return 1;
		}
		index_path = this->index.default_index_path();
		if (index_path.empty())
		{
			code_vcs_error("invalid index: no index file (.git/index or .code/index)");
			return 1;
		}
	}
	else
	{
		if (!code_vcs_is_abs(index_path)) index_path = code_vcs_join(this->cwd, index_path);
		index_path = code_vcs_normalize(index_path);
	}
	if (this->index.read_index(index_path, entries, source) != 0) return 1;
	printf("vcs_read_tree=ok entries=%u source=%s\n",
		(unsigned int)entries.size(), source.c_str());
	return 0;
}

//vcs ls-files [--stage]: list the entries of the default index
//(.git/index first, then .code/index); --stage adds the merge stage column
int Ccode_vcs::cmd_ls_files(std::vector<std::string> &args)
{
	int with_stage = 0;
	size_t i;
	std::vector<code_vcs_index_entry> entries;
	std::string source;
	std::string index_path;
	size_t k;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--stage") with_stage = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			code_vcs_error("usage: ls-files [--stage]");
			return 1;
		}
	}
	if (!this->find_index_repo())
	{
		code_vcs_error("not a repository (no .git or .code directory from " + this->cwd + ")");
		return 1;
	}
	index_path = this->index.default_index_path();
	if (index_path.empty())
	{
		code_vcs_error("invalid index: no index file (.git/index or .code/index)");
		return 1;
	}
	if (this->index.read_index(index_path, entries, source) != 0) return 1;
	for (k = 0; k < entries.size(); ++k)
	{
		if (with_stage)
		{
			printf("vcs_ls_files_line %o %s %u %s\n", entries[k].mode,
				entries[k].oid.c_str(), entries[k].stage, entries[k].path.c_str());
		}
		else
		{
			printf("vcs_ls_files_line %o %s %s\n", entries[k].mode,
				entries[k].oid.c_str(), entries[k].path.c_str());
		}
	}
	printf("vcs_ls_files=ok files=%u\n", (unsigned int)entries.size());
	return 0;
}

//P119: key of one reflog entry, used to merge the HEAD and branch reflogs without
//printing the same line twice (update_ref_atomic appends the line to both files)
static std::string code_vcs_reflog_entry_key(const code_vcs_reflog_entry &entry)
{
	return entry.old_sha + " " + entry.new_sha + " " + entry.ident + "\t" + entry.message;
}

//P119: "reflog [show] [--limit N]" prints "<old> <new> <ident> <msg>" reflog lines.
//The HEAD reflog is the primary source; when it is missing the current branch reflog is
//used instead and a branch reflog only supplies lines the HEAD reflog does not hold.
//Lines are printed oldest first and --limit keeps the newest N lines; a missing reflog
//is "no reflog entries" (exit 1), a malformed line is skipped by read_reflog.
int Ccode_vcs::cmd_reflog(std::vector<std::string> &args)
{
	int show = 0;
	int have_limit = 0;
	long long limit = -1;
	size_t i;
	std::string head_ref;
	std::string head_sha;
	std::vector<code_vcs_reflog_entry> entries;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "show")
		{
			if (show)
			{
				code_vcs_error("usage: reflog [show] [--limit N]");
				return 1;
			}
			show = 1;
		}
		else if (a == "--limit")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: reflog [show] [--limit N]");
				return 1;
			}
			if (!code_vcs_parse_count(args[i + 1], limit))
			{
				code_vcs_error("invalid --limit: " + args[i + 1]);
				return 1;
			}
			++i;
			have_limit = 1;
		}
		else if (a.size() >= 8 && a.compare(0, 8, "--limit=") == 0)
		{
			std::string value = a.substr(8);

			if (!code_vcs_parse_count(value, limit))
			{
				code_vcs_error("invalid --limit: " + value);
				return 1;
			}
			have_limit = 1;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: reflog [show] [--limit N]");
			return 1;
		}
		else
		{
			code_vcs_error("usage: reflog [show] [--limit N]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (this->refs.read_reflog(code_vcs_join(this->repo_dir, "logs/HEAD"), entries) != 0) return 1;
	if (!head_ref.empty())
	{
		std::vector<code_vcs_reflog_entry> branch_entries;

		if (this->refs.read_reflog(code_vcs_join(code_vcs_join(this->repo_dir, "logs"), head_ref),
			branch_entries) != 0)
		{
			return 1;
		}
		if (entries.empty())
		{
			entries = branch_entries;
		}
		else
		{
			std::map<std::string, char> seen;
			size_t k;

			for (k = 0; k < entries.size(); ++k)
			{
				seen[code_vcs_reflog_entry_key(entries[k])] = 1;
			}
			for (k = 0; k < branch_entries.size(); ++k)
			{
				std::string key = code_vcs_reflog_entry_key(branch_entries[k]);

				if (seen.find(key) != seen.end()) continue;
				seen[key] = 1;
				entries.push_back(branch_entries[k]);
			}
		}
	}
	if (entries.empty())
	{
		code_vcs_error("no reflog entries");
		return 1;
	}
	{
		size_t start = 0;

		if (have_limit && (unsigned long long)limit < entries.size())
		{
			start = entries.size() - (size_t)limit;
		}
		for (i = start; i < entries.size(); ++i)
		{
			const code_vcs_reflog_entry &entry = entries[i];

			if (entry.message.empty())
			{
				printf("vcs_reflog_line %s %s %s\n", entry.old_sha.c_str(),
					entry.new_sha.c_str(), entry.ident.c_str());
			}
			else
			{
				printf("vcs_reflog_line %s %s %s %s\n", entry.old_sha.c_str(),
					entry.new_sha.c_str(), entry.ident.c_str(), entry.message.c_str());
			}
		}
		printf("vcs_reflog=ok entries=%llu\n", (unsigned long long)(entries.size() - start));
	}
	return 0;
}

//P119: "reset [--soft|--mixed|--hard] [<rev>]" moves the current branch ref (or a detached
//HEAD) to <rev> (default HEAD). --soft keeps index/work tree, --mixed rewrites the index
//from the target tree (stage 0, L1 text index) and --hard also materializes the target tree
//into the work tree, overwriting uncommitted changes and deleting the tracked files that
//left the tree (untracked files stay, like git reset --hard). The ref moves last through
//the atomic update, so the reflog line "reset: moving to <rev>" is appended only after the
//index/work tree are done. Refused while MERGE_HEAD/CHERRY_PICK_HEAD/REBASE_HEAD exists.
int Ccode_vcs::cmd_reset(std::vector<std::string> &args)
{
	int mode = 1;//0 soft / 1 mixed / 2 hard
	int have_mode = 0;
	const char *mode_name;
	std::string rev;
	size_t i;
	std::string head_ref;
	std::string head_sha;
	std::string target_oid;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit target_commit;
	std::map<std::string, std::string> target_files;
	std::map<std::string, std::string> old_files;
	code_vcs_ident ident;
	std::string ident_text;
	std::string ref_name;
	std::string message;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--soft" || a == "--mixed" || a == "--hard")
		{
			if (have_mode)
			{
				code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
				return 1;
			}
			mode = a == "--soft" ? 0 : (a == "--mixed" ? 1 : 2);
			have_mode = 1;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
			return 1;
		}
		else if (rev.empty())
		{
			rev = a;
		}
		else
		{
			code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_merge_in_progress(this->repo_dir) ||
		code_vcs_cherry_pick_in_progress(this->repo_dir) ||
		code_vcs_rebase_in_progress(this->repo_dir))
	{
		code_vcs_error("merge state in progress");
		return 1;
	}
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (this->refs.resolve_commit(rev, target_oid) != 0) return 1;
	if (this->odb.read_object_any(target_oid, type, payload) != 0) return 1;
	if (this->commit.parse_commit(target_oid, payload, target_commit) != 0) return 1;
	if (this->odb.flatten_tree(target_commit.tree, "", target_files, 0) != 0) return 1;
	if (code_vcs_filter_tree_files(target_files) != 0) return 1;
	if (mode == 2)
	{
		if (this->refs.head_tree_files(old_files) != 0) return 1;
		if (this->tree.materialize_files(old_files, target_files) != 0) return 1;
	}
	else if (mode == 1)
	{
		if (this->tree.save_index(target_files) != 0) return 1;
	}
	if (this->commit.read_ident("", "", ident) != 0) return 1;
	ident_text = code_vcs_ident_text(ident);
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	mode_name = mode == 0 ? "soft" : (mode == 1 ? "mixed" : "hard");
	message = "reset: moving to " + (rev.empty() ? std::string("HEAD") : rev);
	if (this->refs.update_ref_atomic(ref_name, target_oid, head_sha, ident_text, message) != 0)
	{
		return 1;
	}
	printf("vcs_reset=ok mode=%s target=%s from=%s\n", mode_name, target_oid.c_str(),
		head_sha.empty() ? "-" : head_sha.c_str());
	return 0;
}

//P119: "gc [--dry-run]" is implemented by the Ccode_vcs_gc worker (reachability walk over
//refs/HEAD/reflogs and prune of the unreachable loose object files)
int Ccode_vcs::cmd_gc(std::vector<std::string> &args)
{
	return this->gc.cmd_gc(args, *this);
}

#ifndef CODE_VCS_TEST
#define CODE_VCS_TEST 0//1
#endif

#if CODE_VCS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
