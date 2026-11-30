#include "code_vcs_commit.h"
#include "code_vcs.h"

#include <stdio.h>
#include <stdlib.h>

#define CODE_VCS_COMMIT_USAGE \
	"usage: commit -m <message> [--author <name <email>>] [--date \"<unix> <tz>\"] [-a]"
#define CODE_VCS_MERGE_MAX_WALK 1000000//ancestor walk visit cap

//Ccode_vcs_commit (P115): commit identity/payload/history layer split out of Ccode_vcs.
//payload bytes and the commit grammar stay in Ccode_vcs_odb; this worker owns the identity
//priority, the parent chain traversal and the commit/log/rev-list sub commands.

namespace n_code_vcs {

Ccode_vcs_commit::Ccode_vcs_commit()
{
	this->my_init();
}

Ccode_vcs_commit::~Ccode_vcs_commit()
{
}

int Ccode_vcs_commit::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_commit";
	this->alias = "code_vcs_commit";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	return 0;
}

//the commit payload grammar itself lives in the odb; these wrappers keep the commit level
//users (this worker's commands and the merge engine) on one entry point per operation
int Ccode_vcs_commit::parse_commit(const std::string &oid,
	const std::vector<unsigned char> &payload, code_vcs_commit &commit)
{
	return this->odb->parse_commit(oid, payload, commit);
}

int Ccode_vcs_commit::read_commit_files(const std::string &commit_oid,
	std::map<std::string, std::string> &files)
{
	return this->odb->read_commit_files(commit_oid, files);
}

int Ccode_vcs_commit::build_commit_payload(const std::string &tree,
	const std::vector<std::string> &parents, const code_vcs_ident &ident,
	const std::string &message, std::vector<unsigned char> &payload)
{
	return this->odb->build_commit_payload(tree, parents, ident, message, payload);
}

//path of the P113 merge state file: <repo>/.code/MERGE_HEAD holds the target commit oid
std::string code_vcs_merge_head_path(const std::string &repo_dir)
{
	return code_vcs_join(repo_dir, CODE_VCS_MERGE_HEAD_FILE);
}

bool code_vcs_merge_in_progress(const std::string &repo_dir)
{
	return code_vcs_file_exists(code_vcs_merge_head_path(repo_dir));
}

int Ccode_vcs_commit::read_ident(const std::string &author_arg, const std::string &date_arg,
	code_vcs_ident &ident)
{
	const char *env;

	ident.name = "iwant";
	ident.email = "iwant@localhost";
	ident.date = 1700000000;
	ident.tz = "+0800";
	env = getenv("VCS_AUTHOR_NAME");
	if (env && env[0]) ident.name = env;
	env = getenv("VCS_AUTHOR_EMAIL");
	if (env && env[0]) ident.email = env;
	env = getenv("VCS_AUTHOR_DATE");
	if (env && env[0])
	{
		if (!code_vcs_parse_date_text(env, ident.date, ident.tz))
		{
			code_vcs_error("invalid VCS_AUTHOR_DATE: " + std::string(env));
			return 1;
		}
	}
	if (!author_arg.empty())
	{
		std::string name;
		std::string email;

		if (!code_vcs_parse_author_arg(author_arg, name, email))
		{
			code_vcs_error("invalid --author: " + author_arg);
			return 1;
		}
		ident.name = name;
		if (!email.empty()) ident.email = email;
	}
	if (!date_arg.empty())
	{
		if (!code_vcs_parse_date_text(date_arg, ident.date, ident.tz))
		{
			code_vcs_error("invalid --date: " + date_arg);
			return 1;
		}
	}
	if (!code_vcs_is_valid_ident_text(ident.name) || !code_vcs_is_valid_ident_text(ident.email) ||
		ident.email.find(' ') != std::string::npos)
	{
		code_vcs_error("invalid commit identity");
		return 1;
	}
	return 0;
}

//collect every commit reachable from commit_oid (BFS over all parents, self included)
int Ccode_vcs_commit::collect_ancestors(const std::string &commit_oid,
	std::map<std::string, char> &ancestors)
{
	std::vector<std::string> queue;
	size_t head = 0;

	ancestors.clear();
	if (!code_vcs_is_sha(commit_oid))
	{
		code_vcs_error("invalid commit object name: " + commit_oid);
		return 1;
	}
	ancestors[commit_oid] = 1;
	queue.push_back(commit_oid);
	while (head < queue.size())
	{
		std::string current = queue[head++];
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;
		size_t i;

		if (queue.size() > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->odb->read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->parse_commit(current, payload, commit) != 0) return 1;
		for (i = 0; i < commit.parents.size(); ++i)
		{
			if (ancestors.find(commit.parents[i]) != ancestors.end()) continue;
			ancestors[commit.parents[i]] = 1;
			queue.push_back(commit.parents[i]);
		}
	}
	return 0;
}

//nearest common ancestor along the first-parent chain of ours: the first chain commit
//that is reachable from theirs. A chain walk yields one base, so the multiple-base case
//of criss-cross merges is not resolved here; unrelated histories return an empty base.
int Ccode_vcs_commit::find_merge_base(const std::string &ours,
	const std::map<std::string, char> &theirs_ancestors, std::string &base)
{
	std::string current = ours;
	std::map<std::string, char> seen;
	int depth = 0;

	base.clear();
	while (!current.empty())
	{
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;

		if (seen.find(current) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + current);
			return 1;
		}
		seen[current] = 1;
		if (theirs_ancestors.find(current) != theirs_ancestors.end())
		{
			base = current;
			return 0;
		}
		if (++depth > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->odb->read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->parse_commit(current, payload, commit) != 0) return 1;
		if (commit.parents.empty()) break;
		current = commit.parents[0];
	}
	return 0;//empty base: the two histories are unrelated
}

int Ccode_vcs_commit::cmd_commit(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string message;
	std::string author_arg;
	std::string date_arg;
	std::string head_ref;
	std::string old_sha;
	std::string tree_oid;
	std::string commit_oid;
	std::vector<std::string> parents;
	code_vcs_ident ident;
	std::vector<unsigned char> payload;
	size_t files = 0;
	bool have_message = false;
	bool stage_all = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (a == "-a" || a == "--all")
		{
			stage_all = true;
		}
		else if (a == "--author")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			author_arg = args[++i];
		}
		else if (a == "--date")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			date_arg = args[++i];
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error(CODE_VCS_COMMIT_USAGE);
			return 1;
		}
	}
	if (!have_message)
	{
		code_vcs_error(CODE_VCS_COMMIT_USAGE);
		return 1;
	}
	if (message.size() > CODE_VCS_MAX_MESSAGE)
	{
		code_vcs_error("commit message too long (max 1 MiB)");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_merge_in_progress(vcs.repo_dir))
	{
		code_vcs_error("merge in progress (use merge --continue or --abort)");
		return 1;
	}
	if (vcs.refs.read_head(head_ref, old_sha) < 0) return 1;
	if (stage_all)
	{
		std::map<std::string, std::string> index;
		std::map<std::string, std::string> changes;
		std::map<std::string, std::string>::const_iterator it;

		if (vcs.tree.load_index(index) != 0) return 1;
		if (vcs.tree.walk_add(vcs.repo_root, "", 0, changes) != 0) return 1;
		if (!changes.empty())
		{
			for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
			if (vcs.tree.save_index(index) != 0) return 1;
		}
	}
	if (this->read_ident(author_arg, date_arg, ident) != 0) return 1;
	code_vcs_strip_trailing_newlines(message);
	if (vcs.tree.write_index_tree(tree_oid, files) != 0) return 1;
	if (!old_sha.empty())
	{
		std::string parent_type;
		std::vector<unsigned char> parent_payload;

		if (this->odb->read_object_any(old_sha, parent_type, parent_payload) != 0) return 1;
		if (parent_type != "commit")
		{
			code_vcs_error("HEAD is not a commit: " + old_sha);
			return 1;
		}
		parents.push_back(old_sha);
	}
	if (this->build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
	if (this->odb->write_object("commit", payload, commit_oid) != 0) return 1;
	{
		std::string ident_line = code_vcs_ident_text(ident);
		std::string ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;

		if (vcs.refs.update_ref_atomic(ref_name, commit_oid, old_sha, ident_line, message) != 0)
		{
			return 1;
		}
	}
	printf("vcs_commit=ok sha=%s tree=%s parent=%s\n", commit_oid.c_str(),
		tree_oid.c_str(), parents.empty() ? "none" : parents[0].c_str());
	return 0;
}

int Ccode_vcs_commit::cmd_log(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned int commits = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: log");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (vcs.refs.resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty())
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->odb->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_log sha=%s tree=%s parents=%u author=%s <%s> date=%lld subject=%s\n",
			commit.oid.c_str(), commit.tree.c_str(),
			(unsigned int)commit.parents.size(), commit.author_name.c_str(),
			commit.author_email.c_str(), commit.author_date, commit.subject.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//linear history: only the first parent is walked
	}
	printf("vcs_log=ok commits=%u\n", commits);
	return 0;
}

//first-parent history from HEAD: one 'vcs_rev_list_line <oid>' per commit; --max-count N caps it
int Ccode_vcs_commit::cmd_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	long long max_count = -1;
	size_t i;
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned long long commits = 0;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--max-count")
		{
			std::string value;

			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: rev-list [--max-count N]");
				return 1;
			}
			value = args[++i];
			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (a.size() >= 12 && a.compare(0, 12, "--max-count=") == 0)
		{
			std::string value = a.substr(12);

			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error("usage: rev-list [--max-count N]");
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (vcs.refs.resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty() && (max_count < 0 || commits < (unsigned long long)max_count))
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->odb->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_rev_list_line %s\n", sha.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//first parent only, same as log
	}
	printf("vcs_rev_list=ok commits=%llu\n", commits);
	return 0;
}

}

#ifndef CODE_VCS_COMMIT_TEST
#define CODE_VCS_COMMIT_TEST 0//1
#endif

#if CODE_VCS_COMMIT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
