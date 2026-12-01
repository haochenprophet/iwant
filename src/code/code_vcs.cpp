#include "code_vcs.h"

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
	this->status.odb = &this->odb;
	this->status.refs = &this->refs;
	this->status.index = &this->index;
	this->status.tree = &this->tree;
	this->diff.odb = &this->odb;
	this->diff.refs = &this->refs;
	this->diff.tree = &this->tree;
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

//publish the repository location to the odb/refs/index/tree/commit/merge/remote/gc
//components, to the P120 status/diff workers, the P121 pack worker and the P126 gitpack worker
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
	this->status.cwd = this->cwd;
	this->status.repo_root = this->repo_root;
	this->status.repo_dir = this->repo_dir;
	this->diff.cwd = this->cwd;
	this->diff.repo_root = this->repo_root;
	this->diff.repo_dir = this->repo_dir;
	this->pack.cwd = this->cwd;
	this->pack.repo_root = this->repo_root;
	this->pack.repo_dir = this->repo_dir;
	this->gitpack.cwd = this->cwd;
	this->gitpack.repo_root = this->repo_root;
	this->gitpack.repo_dir = this->repo_dir;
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
		else if (cmd == "pack") ret = this->cmd_pack(args);
		else if (cmd == "unpack") ret = this->cmd_unpack(args);
		else if (cmd == "verify") ret = this->cmd_verify(args);
		else if (cmd == "repack") ret = this->cmd_repack(args);
		else if (cmd == "pack-refs") ret = this->cmd_pack_refs(args);
		else if (cmd == "import-git") ret = this->cmd_import_git(args);
		else if (cmd == "export-git") ret = this->cmd_export_git(args);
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
	printf("  branch -d|-D <name>     delete a branch: -d refuses unmerged and both refuse the checked out branch\n");
	printf("  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag\n");
	printf("  tag -d <name>           delete a lightweight or annotated tag (loose + packed-refs)\n");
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
	printf("  fetch <remote> [--tags] [--prune]  copy a local .code remote and update refs/remotes/<name>/<branch>\n");
	printf("                          --tags also syncs refs/tags/* (a conflicting local tag fails the command)\n");
	printf("                          remote objects.pack objects are decoded to loose ones (no unpack needed)\n");
	printf("                          --prune deletes the stale tracking refs (loose + packed-refs) the remote lost\n");
	printf("                          --tags --prune also deletes the local tags the remote no longer has\n");
	printf("  push <remote> <branch>  copy reachable objects, fast-forward only, update the remote branch+HEAD\n");
	printf("                          a missing remote path is initialized with init --bare first\n");
	printf("  push <remote> <branch> --force-with-lease  force update only when the remote old value\n");
	printf("                          equals refs/remotes/<remote>/<branch> (no tracking ref = none);\n");
	printf("                          otherwise \"vcs_error: failed to push some refs (stale info)\" exit 1\n");
	printf("  push <remote> --all     push every local branch; a non-fast-forward ref is refused and the run fails\n");
	printf("  push <remote> --tags    push every refs/tags/* ref (lightweight and annotated tags)\n");
	printf("  clone <path> <dir>      clone a local .code repository and materialize its HEAD tree\n");
	printf("  reflog [show] [--limit N]  print reflog lines vcs_reflog_line <old> <new> <ident> <msg>\n");
	printf("  reset [--soft|--mixed|--hard] [<rev>]  move the current ref to <rev> (default --mixed HEAD)\n");
	printf("                          --soft: ref only; --mixed: ref+index; --hard: ref+index+work tree (overwrites local changes)\n");
	printf("  gc [--dry-run]          prune loose objects unreachable from refs/HEAD/reflogs; --dry-run only reports\n");
	printf("  gc --pack [--dry-run]   prune unreachable loose objects, then rebuild .code/objects.pack with the\n");
	printf("                          reachable objects only (v3 deflate records) and remove the packed loose copies\n");
	printf("  pack [--prune]          write every loose object into .code/objects.pack + objects.pack.idx (v3)\n");
	printf("                          --prune deletes the packed loose files and the empty fan directories\n");
	printf("  unpack [--prune]        restore every packed object as a loose object; --prune deletes pack+index\n");
	printf("  verify [--pack]         verify loose object ids (default) or the pack header/index/records/inflate/adler32/trailer\n");
	printf("  repack [--dry-run]      rebuild .code/objects.pack with only the reachable objects (v3) and remove\n");
	printf("                          the unreachable pack records and the packed loose copies; --dry-run only reports\n");
	printf("  pack-refs [--prune]     write .code/packed-refs from refs/heads + refs/tags; --prune drops the packed loose refs\n");
	printf("  import-git <git-dir> [--dry-run]  read-only translate a git pack (sha1) into .code sha256 objects\n");
	printf("  export-git <dir> [--ref <ref>] [--packed-refs] [--worktree]\n");
	printf("                          write a standard git repository (sha1) from the .code objects: loose\n");
	printf("                          objects, loose or packed refs, HEAD/config and a DIRC v2 .git/index;\n");
	printf("                          --worktree also materializes the HEAD commit tree into <dir>\n");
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
		if (this->status.save_add_index(index, changes) != 0) return 1;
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

//P120: the merge stage bitmask reader moved into Ccode_vcs_status; keep its entry point here
int Ccode_vcs::merge_index_stages(std::map<std::string, unsigned int> &stages)
{
	return this->status.merge_index_stages(stages);
}

//P120: the status computation (legacy walk, --porcelain XY lines, conflict codes) is delegated
int Ccode_vcs::cmd_status(std::vector<std::string> &args)
{
	return this->status.cmd_status(args, *this);
}

//P120: the line diff writer (unified block, 200 line cap, skip and statistics) is delegated
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
	return this->diff.cmd_diff(args, *this);
}

//P131: "branch -d|-D <name>" - delete refs/heads/<name>. The checked out branch is always
//refused; -d additionally refuses a tip that is not an ancestor of HEAD (git "not fully
//merged"), -D skips that check and still refuses the checked out branch. The merge test
//uses the same collect_ancestors walk as merge/rev-list, so a tip equal to HEAD or reachable
//from it counts as merged; a detached HEAD has no checked out branch, so any branch may be
//deleted. The ref store change is Ccode_vcs_refs::delete_ref (loose + packed-refs).
static int code_vcs_branch_delete(Ccode_vcs &vcs, const std::string &name, bool force)
{
	std::string ref_name = "refs/heads/" + name;
	std::string head_ref;
	std::string head_sha;
	std::string oid;
	bool found = false;
	bool deleted = false;

	if (!code_vcs_is_valid_short_ref_name("refs/heads/", name))
	{
		code_vcs_error("invalid branch name: " + name);
		return 1;
	}
	if (vcs.refs.read_head(head_ref, head_sha) < 0) return 1;
	if (vcs.refs.read_ref_value(ref_name, oid, found) != 0) return 1;
	if (!found)
	{
		code_vcs_error("branch not found: " + name);
		return 1;
	}
	if (!head_ref.empty() && head_ref == ref_name)
	{
		code_vcs_error("can not delete the checked out branch");
		return 1;
	}
	if (!force)
	{
		bool merged = false;

		if (!head_sha.empty())
		{
			std::map<std::string, char> ancestors;

			if (vcs.commit.collect_ancestors(head_sha, ancestors) != 0) return 1;
			merged = ancestors.find(oid) != ancestors.end();
		}
		if (!merged)
		{
			code_vcs_error("branch not fully merged: " + name);
			code_vcs_warn("use -D to force delete: " + name);
			return 1;
		}
	}
	if (vcs.refs.delete_ref(ref_name, deleted) != 0) return 1;
	if (!deleted)
	{
		code_vcs_error("branch not found: " + name);
		return 1;
	}
	printf("vcs_branch_delete=ok name=%s\n", name.c_str());
	return 0;
}

//P131: "tag -d <name>" - delete refs/tags/<name>, lightweight or annotated. The ref store
//change goes through Ccode_vcs_refs::delete_ref (loose + packed-refs entry and its
//"^<peeled>" line). The tag object stays in the object store, exactly like git only removes
//the ref; a missing tag is a "tag not found" error, not a silent success.
static int code_vcs_tag_delete(Ccode_vcs &vcs, const std::string &name)
{
	std::string ref_name = "refs/tags/" + name;
	bool found = false;

	if (!code_vcs_is_valid_short_ref_name("refs/tags/", name))
	{
		code_vcs_error("invalid tag name: " + name);
		return 1;
	}
	if (vcs.refs.delete_ref(ref_name, found) != 0) return 1;
	if (!found)
	{
		code_vcs_error("tag not found: " + name);
		return 1;
	}
	printf("vcs_tag_delete=ok name=%s\n", name.c_str());
	return 0;
}

//vcs branch [<name> [<rev>]]: no name lists refs/heads (current branch gets a " *" suffix);
//a name creates refs/heads/<name> at <rev> (default HEAD) through ref lock file + rename.
//P131: "branch -d|-D <name>" deletes one branch instead (see code_vcs_branch_delete).
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string ref_name;
	std::string oid;
	std::string head_ref;
	std::string head_sha;
	bool delete_mode = false;
	bool force = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-d" || a == "-D")
		{
			if (delete_mode)
			{
				code_vcs_error("usage: branch -d|-D <name>");
				return 1;
			}
			delete_mode = true;
			force = (a == "-D");
			continue;
		}
		if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		if (name.empty()) name = a;
		else if (!delete_mode && rev.empty()) rev = a;
		else
		{
			if (delete_mode) code_vcs_error("usage: branch -d|-D <name>");
			else code_vcs_error("usage: branch [<name> [<rev>]]");
			return 1;
		}
	}
	if (delete_mode && (name.empty() || !rev.empty()))
	{
		code_vcs_error("usage: branch -d|-D <name>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (delete_mode) return code_vcs_branch_delete(*this, name, force);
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
//-m writes a git-format "tag" object, otherwise the ref points at the commit directly.
//P131: "tag -d <name>" deletes one tag instead (see code_vcs_tag_delete).
int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string message;
	std::string ref_name;
	std::string oid;
	bool have_message = false;
	bool delete_mode = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-d")
		{
			if (delete_mode || have_message)
			{
				code_vcs_error("usage: tag -d <name>");
				return 1;
			}
			delete_mode = true;
		}
		else if (a == "-m" || a == "--message")
		{
			if (delete_mode)
			{
				code_vcs_error("usage: tag -d <name>");
				return 1;
			}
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
		else if (!delete_mode && rev.empty()) rev = a;
		else
		{
			if (delete_mode) code_vcs_error("usage: tag -d <name>");
			else code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
	}
	if (delete_mode && (name.empty() || !rev.empty() || have_message))
	{
		code_vcs_error("usage: tag -d <name>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (delete_mode) return code_vcs_tag_delete(*this, name);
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

//P121/P123/P124: "pack [--prune]", "unpack [--prune]", "verify [--pack]" and
//"repack [--dry-run]" are implemented by the Ccode_vcs_pack worker (self-developed VSPK/VSPI
//container, see code_vcs_pack.h; version 3 payloads are real zlib deflate streams)
int Ccode_vcs::cmd_pack(std::vector<std::string> &args)
{
	return this->pack.cmd_pack(args, *this);
}

int Ccode_vcs::cmd_unpack(std::vector<std::string> &args)
{
	return this->pack.cmd_unpack(args, *this);
}

int Ccode_vcs::cmd_verify(std::vector<std::string> &args)
{
	return this->pack.cmd_verify(args, *this);
}

int Ccode_vcs::cmd_repack(std::vector<std::string> &args)
{
	return this->pack.cmd_repack(args, *this);
}

//P129: "pack-refs [--prune]" is implemented by Ccode_vcs_refs::pack_refs (git style
//.code/packed-refs writer + reader merge, temporary file + atomic rename, prune of the
//packed loose ref files and empty directories); the command object only parses the option
int Ccode_vcs::cmd_pack_refs(std::vector<std::string> &args)
{
	bool prune = false;
	int packed_count = 0;
	int pruned_count = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--prune") prune = true;
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else
		{
			code_vcs_error("usage: pack-refs [--prune]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.pack_refs(prune, packed_count, pruned_count) != 0) return 1;
	printf("vcs_pack_refs=ok refs=%d pruned=%d\n", packed_count, pruned_count);
	return 0;
}

//P126: "import-git <git-dir> [--dry-run]" is the read-only git pack -> SHA-256 .code
//translation layer implemented by Ccode_vcs_gitpack (the .git side is never written);
//the command object only delegates
int Ccode_vcs::cmd_import_git(std::vector<std::string> &args)
{
	return this->gitpack.cmd_import_git(args, *this);
}

//P127: "export-git <dir> [--ref <ref>]" is the reverse git translation layer implemented by
//Ccode_vcs_gitpack (writes a fresh standard git repository; the .code side is only read);
//the command object only delegates
int Ccode_vcs::cmd_export_git(std::vector<std::string> &args)
{
	return this->gitpack.cmd_export_git(args, *this);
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
