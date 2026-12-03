#include "code_vcs.h"
#include "code_vcs_help.h"

#include <stdio.h>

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
	this->submodule.odb = &this->odb;//P147: .gitmodules reader needs the shared file helper only
	this->transport.odb = &this->odb;//P166: url clone downloads into the shared odb/refs/tree
	this->transport.refs = &this->refs;
	this->transport.tree = &this->tree;
	this->gitfmt.odb = &this->odb;//P172: git style print layer reads the shared workers
	this->gitfmt.refs = &this->refs;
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

//P135: the repository path publication moved into Ccode_vcs_repo; this one line entry
//point stays because the other workers keep calling vcs.sync_repo() after they move the
//repo_root/repo_dir fields themselves (e.g. a remote clone or import-git work tree)
void Ccode_vcs::sync_repo()
{
	this->repo.sync_repo(*this);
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
		else if (cmd == "export-bundle") ret = this->cmd_export_bundle(args);
		else if (cmd == "submodule") ret = this->cmd_submodule(args);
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

//P142: the 81 line usage text moved into the code_vcs_help data table; this entry point
//only streams the rows, so every byte of `vcs help` stays identical
int Ccode_vcs::cmd_help()
{
	size_t i;

	if (this->gitfmt.enabled) return this->gitfmt.git_help(*this);

	for (i = 0; i < code_vcs_help_count; i++) printf("%s\n", code_vcs_help_lines[i]);
	return 0;
}

//P135: repository discovery moved into Ccode_vcs_repo; the workers keep calling
//vcs.find_repo(), so the command object keeps this one line delegate
bool Ccode_vcs::find_repo()
{
	return this->repo.find_repo(*this);
}

//P135: the index-aware (.git or .code) repository finder moved into Ccode_vcs_repo;
//read-tree/ls-files reach it through this delegate
bool Ccode_vcs::find_index_repo()
{
	return this->repo.find_index_repo(*this);
}

//P135: init [--bare] [dir] argument parse, .code skeleton and the frozen
//"vcs_init=ok repo=<root>[ bare=1]" line moved into Ccode_vcs_repo
int Ccode_vcs::cmd_init(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_init(args, *this);
	return this->repo.cmd_init(args, *this);
}

//P138: the three object read/write commands moved into Ccode_vcs_object (object command
//entry worker); the command object keeps one line delegates, so every output line, stderr
//line and exit code stays byte identical
int Ccode_vcs::cmd_hash_object(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_hash_object(args, *this);
	return this->object.cmd_hash_object(args, *this);
}

int Ccode_vcs::cmd_cat_file(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_cat_file(args, *this);
	return this->object.cmd_cat_file(args, *this);
}

//P137: the rev-parse command moved into Ccode_vcs_rev; the revision grammar itself stays
//in Ccode_vcs_refs::resolve_rev, so this entry point is a one line delegate
int Ccode_vcs::cmd_rev_parse(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_rev_parse(args, *this);
	return this->rev.cmd_rev_parse(args, *this);
}

//P141: add/commit/checkout moved into the Ccode_vcs_work worker (see the class comment there)
int Ccode_vcs::cmd_add(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_add(args, *this);
	return this->work.cmd_add(args, *this);
}

int Ccode_vcs::cmd_commit(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_commit(args, *this);
	return this->work.cmd_commit(args, *this);
}

int Ccode_vcs::cmd_checkout(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_checkout(args, *this);
	return this->work.cmd_checkout(args, *this);
}

int Ccode_vcs::cmd_write_tree(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_write_tree(args, *this);
	return this->object.cmd_write_tree(args, *this);
}

//P120: the merge stage bitmask reader moved into Ccode_vcs_status; keep its entry point here
int Ccode_vcs::merge_index_stages(std::map<std::string, unsigned int> &stages)
{
	return this->status.merge_index_stages(stages);
}

//P120: the status computation (legacy walk, --porcelain XY lines, conflict codes) is delegated
int Ccode_vcs::cmd_status(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_status(args, *this);
	return this->status.cmd_status(args, *this);
}

//P120: the line diff writer (unified block, 200 line cap, skip and statistics) is delegated
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_diff(args, *this);
	return this->diff.cmd_diff(args, *this);
}

//P139: the branch/tag command bodies (including the two delete helpers) moved into the
//Ccode_vcs_branch worker; the command object keeps the dispatch entry points only
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_branch(args, *this);
	return this->branch.cmd_branch(args, *this);
}

int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_tag(args, *this);
	return this->branch.cmd_tag(args, *this);
}

int Ccode_vcs::cmd_log(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_log(args, *this);
	return this->rev.cmd_log(args, *this);
}

int Ccode_vcs::cmd_rev_list(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_rev_list(args, *this);
	return this->rev.cmd_rev_list(args, *this);
}

//vcs merge <branch|oid> ...: the three-way merge engine, the conflict marker writer
//and the merge state (MERGE_HEAD/MERGE_MSG/MERGE_NAME, abort/continue) live in the
//Ccode_vcs_merge worker (P116); the command object only delegates.
int Ccode_vcs::cmd_merge(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_merge(args, *this);
	return this->merge.cmd_merge(args, *this);
}

//vcs cherry-pick <commit> [--no-commit] | --continue | --abort: the P117 pick engine
//(three-way merge against the first parent, CHERRY_PICK_* state) lives in the merge worker
int Ccode_vcs::cmd_cherry_pick(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_cherry_pick(args, *this);
	return this->merge.cmd_cherry_pick(args, *this);
}

//vcs rebase <upstream> | --continue | --abort: the P117 replay engine (REBASE_* state,
//ORIG_HEAD, per-pick ref moves) lives in the merge worker
int Ccode_vcs::cmd_rebase(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_rebase(args, *this);
	return this->merge.cmd_rebase(args, *this);
}

//P118: the local path remote protocol (remote/fetch/push/clone) lives in Ccode_vcs_remote;
//the command object only delegates, so the existing commands and their guards stay unchanged
int Ccode_vcs::cmd_remote(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_remote(args, *this);
	return this->remote.cmd_remote(args, *this);
}

int Ccode_vcs::cmd_fetch(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_fetch(args, *this);
	return this->remote.cmd_fetch(args, *this);
}

int Ccode_vcs::cmd_push(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_push(args, *this);
	return this->remote.cmd_push(args, *this);
}

int Ccode_vcs::cmd_clone(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_clone(args, *this);
	return this->remote.cmd_clone(args, *this);
}

//P135: read-tree [--index <path>] option parsing and the .git/index/.code/index path
//resolution moved into Ccode_vcs_repo; the index bytes are still read by Ccode_vcs_index
int Ccode_vcs::cmd_read_tree(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_read_tree(args, *this);
	return this->repo.cmd_read_tree(args, *this);
}

//P135: ls-files [--stage] default index path resolution and delegation to
//Ccode_vcs_index::read_index moved into Ccode_vcs_repo
int Ccode_vcs::cmd_ls_files(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_ls_files(args, *this);
	return this->repo.cmd_ls_files(args, *this);
}

//P140: the reflog/reset command bodies and their file-local reflog entry key helper moved
//into the Ccode_vcs_history worker; the command object keeps the two dispatch entry points
//only, so every output line, stderr line and exit code stays unchanged
int Ccode_vcs::cmd_reflog(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_reflog(args, *this);
	return this->history.cmd_reflog(args, *this);
}

int Ccode_vcs::cmd_reset(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_reset(args, *this);
	return this->history.cmd_reset(args, *this);
}

//P119: "gc [--dry-run]" is implemented by the Ccode_vcs_gc worker (reachability walk over
//refs/HEAD/reflogs and prune of the unreachable loose object files)
int Ccode_vcs::cmd_gc(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_gc(args, *this);
	return this->gc.cmd_gc(args, *this);
}

//P121/P123/P124: "pack [--prune]", "unpack [--prune]", "verify [--pack]" and
//"repack [--dry-run]" are implemented by the Ccode_vcs_pack worker (self-developed VSPK/VSPI
//container, see code_vcs_pack.h; version 3 payloads are real zlib deflate streams)
int Ccode_vcs::cmd_pack(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_pack(args, *this);
	return this->pack.cmd_pack(args, *this);
}

int Ccode_vcs::cmd_unpack(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_unpack(args, *this);
	return this->pack.cmd_unpack(args, *this);
}

int Ccode_vcs::cmd_verify(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_verify(args, *this);
	return this->pack.cmd_verify(args, *this);
}

int Ccode_vcs::cmd_repack(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_repack(args, *this);
	return this->pack.cmd_repack(args, *this);
}

//P139: "pack-refs [--prune]" (option parse + Ccode_vcs_refs::pack_refs) moved into the
//Ccode_vcs_branch worker; the command object keeps the dispatch entry point only
int Ccode_vcs::cmd_pack_refs(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_pack_refs(args, *this);
	return this->branch.cmd_pack_refs(args, *this);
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
//the command object only delegates. P144 adds the index stat policy option --no-stat (see
//Ccode_vcs_gitpack::cmd_export_git)
int Ccode_vcs::cmd_export_git(std::vector<std::string> &args)
{
	return this->gitpack.cmd_export_git(args, *this);
}

//P147: "submodule" is the read-only .gitmodules listing worker Ccode_vcs_submodule
//(one vcs_submodule_line per [submodule "<name>"] section, then vcs_submodule=ok count=N);
//the command object only delegates
int Ccode_vcs::cmd_export_bundle(std::vector<std::string> &args)
{
	return this->transport.cmd_export_bundle(args, *this);
}

int Ccode_vcs::cmd_submodule(std::vector<std::string> &args)
{
	if (this->gitfmt.enabled) return this->gitfmt.git_submodule(args, *this);
	return this->submodule.cmd_submodule(args, *this);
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
