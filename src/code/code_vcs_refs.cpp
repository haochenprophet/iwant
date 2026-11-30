#include "code_vcs_refs.h"

#include <stdio.h>
#include <string.h>

#define CODE_VCS_ZERO_SHA \
	"0000000000000000" "0000000000000000" "0000000000000000" "0000000000000000"//64 hex zeros

namespace n_code_vcs {

std::string code_vcs_merge_message(const std::string &target, const std::string &oid)
{
	const char *prefix = "refs/heads/";
	size_t len = strlen(prefix);
	size_t slash;

	if (target.size() > len && target.compare(0, len, prefix) == 0)
	{
		return "Merge branch '" + target.substr(len) + "'";
	}
	slash = target.find('/');
	if (!code_vcs_is_sha(target) && slash == std::string::npos)
	{
		return "Merge branch '" + target + "'";
	}
	return "Merge commit '" + oid + "'";
}

bool code_vcs_is_valid_ref_name(const std::string &name)
{
	size_t i;

	if (name.size() < 6 || name.size() > CODE_VCS_MAX_REF - 32) return false;
	if (name.compare(0, 5, "refs/") != 0) return false;
	if (name[name.size() - 1] == '/' || name[name.size() - 1] == '.') return false;
	if (name.find("..") != std::string::npos || name.find("//") != std::string::npos) return false;
	for (i = 0; i < name.size(); ++i)
	{
		unsigned char c = (unsigned char)name[i];
		if (c < 0x20 || c == 0x7f) return false;
		if (c == ' ' || c == '~' || c == '^' || c == ':' || c == '?' ||
			c == '*' || c == '[' || c == '\\') return false;
	}
	if (name.size() >= 5 && name.compare(name.size() - 5, 5, ".lock") == 0) return false;
	return true;
}

bool code_vcs_is_valid_short_ref_name(const std::string &prefix, const std::string &name)
{
	if (name.empty() || name == "HEAD") return false;
	if (name.size() > CODE_VCS_MAX_REF - prefix.size() - 2) return false;
	return code_vcs_is_valid_ref_name(prefix + name);
}

Ccode_vcs_refs::Ccode_vcs_refs()
{
	this->my_init();
}

Ccode_vcs_refs::~Ccode_vcs_refs()
{
}

int Ccode_vcs_refs::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_refs";
	this->alias = "code_vcs_refs";
	this->repo_dir.clear();
	this->odb = nullptr;
	return 0;
}

//path of a repository ref/HEAD: the name is stored directly under <repo>/.code
std::string Ccode_vcs_refs::ref_path(const std::string &ref_name) const
{
	return code_vcs_join(this->repo_dir, ref_name);
}

int Ccode_vcs_refs::resolve_rev(const std::string &rev, std::string &sha)
{
	std::string ref;
	std::string text;
	std::string ref_path;

	if (rev.empty()) return -1;
	if (rev == "HEAD")
	{
		if (this->odb->read_text(this->ref_path("HEAD"), text, CODE_VCS_MAX_REF) != 0) return -1;
		code_vcs_trim(text);
		if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
		{
			ref = text.substr(4);
			code_vcs_trim(ref);
			if (ref.size() <= 5 || ref.compare(0, 5, "refs/") != 0) return -1;
			ref_path = this->ref_path(ref);
		}
		else
		{
			if (!code_vcs_is_sha(text)) return -1;
			sha = code_vcs_lower(text);
			return 0;
		}
	}
	else if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
		return 0;
	}
	else if (rev.size() >= 5 && rev.compare(0, 5, "refs/") == 0)
	{
		ref_path = this->ref_path(rev);
	}
	else if (rev.find('/') == std::string::npos)
	{
		ref_path = code_vcs_join(code_vcs_join(code_vcs_join(this->repo_dir, "refs"), "heads"), rev);
	}
	else
	{
		return -1;//only refs/... and short head names are supported
	}
	if (this->odb->read_text(ref_path, text, CODE_VCS_MAX_REF) != 0) return -1;
	code_vcs_trim(text);
	if (!code_vcs_is_sha(text)) return -1;
	sha = code_vcs_lower(text);
	return 0;
}

int Ccode_vcs_refs::read_head(std::string &ref_name, std::string &sha)
{
	std::string text;
	std::string path = this->ref_path("HEAD");
	std::string ref_path;

	ref_name.clear();
	sha.clear();
	if (this->odb->read_text(path, text, CODE_VCS_MAX_REF) != 0)
	{
		code_vcs_error("can not read HEAD: " + path);
		return -1;
	}
	code_vcs_trim(text);
	if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
	{
		ref_name = text.substr(4);
		code_vcs_trim(ref_name);
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_error("invalid HEAD ref: " + ref_name);
			return -1;
		}
		ref_path = this->ref_path(ref_name);
		if (!code_vcs_file_exists(ref_path)) return 0;//unborn branch: no parent yet
		if (this->odb->read_text(ref_path, text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_error("can not read ref: " + ref_name);
			return -1;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_error("invalid ref value: " + ref_name);
			return -1;
		}
		sha = code_vcs_lower(text);
		return 0;
	}
	if (!code_vcs_is_sha(text))
	{
		code_vcs_error("invalid HEAD: " + path);
		return -1;
	}
	sha = code_vcs_lower(text);
	return 1;//detached HEAD
}

int Ccode_vcs_refs::append_reflog(const std::string &path, const std::string &old_sha,
	const std::string &new_sha, const std::string &ident_line, const std::string &message)
{
	std::string parent = code_vcs_parent(path);
	std::string old_value = old_sha.empty() ? std::string(CODE_VCS_ZERO_SHA) : old_sha;
	std::string subject = code_vcs_first_line(message);
	std::string line = old_value + " " + new_sha + " " + ident_line;
	FILE *fp;

	if (!subject.empty())
	{
		line += "\t";
		line += subject;
	}
	line += "\n";
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create reflog directory: " + parent);
		return 1;
	}
	fp = fopen(path.c_str(), "ab");
	if (!fp)
	{
		code_vcs_error("can not open reflog: " + path);
		return 1;
	}
	if (code_vcs_write_stream(fp, line.data(), line.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write reflog: " + path);
		fclose(fp);
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close reflog: " + path);
		return 1;
	}
	return 0;
}

//reflog identity text is "<name> <email> <unix> <tz>", so it may contain '<'/'>' (the
//name/email validator rejects those); only printable ASCII and a bounded length are checked
static bool code_vcs_is_valid_reflog_ident(const std::string &text)
{
	size_t i;

	if (text.empty() || text.size() > 512) return false;
	for (i = 0; i < text.size(); ++i)
	{
		unsigned char c = (unsigned char)text[i];
		if (c < 0x20 || c == 0x7f) return false;
	}
	return true;
}

//read side of append_reflog: one entry per line "<old> <new> <ident>[\t<subject>]";
//a missing file is an empty reflog (0, not an error); a malformed line is skipped with a
//warning, a file that can not be read is an error so callers (reflog/gc) never act on a
//partially known reflog
int Ccode_vcs_refs::read_reflog(const std::string &path, std::vector<code_vcs_reflog_entry> &entries)
{
	std::string text;
	size_t pos = 0;
	int ret;

	entries.clear();
	if (!code_vcs_file_exists(path)) return 0;
	ret = this->odb->read_text(path, text, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("reflog too large (max 64 MiB): " + path);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read reflog: " + path);
		return 1;
	}
	while (pos < text.size())
	{
		size_t end = text.find('\n', pos);
		std::string line;
		code_vcs_reflog_entry entry;
		size_t sp1;
		size_t sp2;
		std::string rest;
		size_t tab;

		if (end == std::string::npos)
		{
			line = text.substr(pos);
			pos = text.size();
		}
		else
		{
			line = text.substr(pos, end - pos);
			pos = end + 1;
		}
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty()) continue;
		sp1 = line.find(' ');
		sp2 = (sp1 == std::string::npos) ? std::string::npos : line.find(' ', sp1 + 1);
		if (sp1 == std::string::npos || sp2 == std::string::npos)
		{
			code_vcs_warn("invalid reflog line, skipped: " + path);
			continue;
		}
		entry.old_sha = line.substr(0, sp1);
		entry.new_sha = line.substr(sp1 + 1, sp2 - sp1 - 1);
		if (!code_vcs_is_sha(entry.old_sha) || !code_vcs_is_sha(entry.new_sha))
		{
			code_vcs_warn("invalid reflog object name, skipped: " + path);
			continue;
		}
		entry.old_sha = code_vcs_lower(entry.old_sha);
		entry.new_sha = code_vcs_lower(entry.new_sha);
		rest = line.substr(sp2 + 1);
		tab = rest.find('\t');
		if (tab == std::string::npos)
		{
			entry.ident = rest;
		}
		else
		{
			entry.ident = rest.substr(0, tab);
			entry.message = rest.substr(tab + 1);
		}
		code_vcs_trim(entry.ident);
		if (!code_vcs_is_valid_reflog_ident(entry.ident))
		{
			code_vcs_warn("invalid reflog identity, skipped: " + path);
			continue;
		}
		entries.push_back(entry);
	}
	return 0;
}

int Ccode_vcs_refs::update_ref_atomic(const std::string &ref_name, const std::string &new_sha,
	const std::string &old_sha, const std::string &ident_line, const std::string &message)
{
	std::string path;
	std::string parent;
	std::string lock_path;
	std::string text;
	FILE *fp;

	if (!code_vcs_is_sha(new_sha))
	{
		code_vcs_error("invalid ref value: " + new_sha);
		return 1;
	}
	if (ref_name == "HEAD")
	{
		path = this->ref_path("HEAD");
	}
	else
	{
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_error("invalid ref name: " + ref_name);
			return 1;
		}
		path = this->ref_path(ref_name);
	}
	parent = code_vcs_parent(path);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create ref directory: " + parent);
		return 1;
	}
	lock_path = path + ".lock";
	fp = fopen(lock_path.c_str(), "wbx");//lock: O_CREAT|O_EXCL / CREATE_NEW
	if (!fp)
	{
		code_vcs_error("ref locked: " + ref_name);
		return 1;
	}
	text = new_sha + "\n";
	if (code_vcs_write_stream(fp, text.data(), text.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write ref lock: " + lock_path);
		fclose(fp);
		remove(lock_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close ref lock: " + lock_path);
		remove(lock_path.c_str());
		return 1;
	}
	//reflogs are appended before the rename: a failure leaves the old ref value in place
	if (this->append_reflog(code_vcs_join(this->repo_dir, "logs/HEAD"),
		old_sha, new_sha, ident_line, message) != 0)
	{
		remove(lock_path.c_str());
		return 1;
	}
	if (ref_name != "HEAD" &&
		this->append_reflog(code_vcs_join(this->repo_dir, code_vcs_join("logs", ref_name)),
			old_sha, new_sha, ident_line, message) != 0)
	{
		remove(lock_path.c_str());
		return 1;
	}
	if (code_vcs_rename_replace(lock_path, path) != 0)
	{
		code_vcs_error("can not rename ref lock to: " + path);
		remove(lock_path.c_str());
		return 1;
	}
	return 0;
}

bool Ccode_vcs_refs::ref_exists(const std::string &ref_name)
{
	if (!code_vcs_is_valid_ref_name(ref_name)) return false;
	return code_vcs_file_exists(this->ref_path(ref_name));
}

int Ccode_vcs_refs::create_ref_locked(const std::string &ref_name, const std::string &sha)
{
	std::string path;
	std::string parent;

	if (!code_vcs_is_sha(sha))
	{
		code_vcs_error("invalid ref value: " + sha);
		return 1;
	}
	if (!code_vcs_is_valid_ref_name(ref_name))
	{
		code_vcs_error("invalid ref name: " + ref_name);
		return 1;
	}
	path = this->ref_path(ref_name);
	parent = code_vcs_parent(path);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create ref directory: " + parent);
		return 1;
	}
	return code_vcs_write_file_locked(path, sha + "\n");
}

int Ccode_vcs_refs::write_head_atomic(const std::string &text)
{
	return code_vcs_write_file_locked(this->ref_path("HEAD"), text);
}

int Ccode_vcs_refs::resolve_commit(const std::string &rev, std::string &oid)
{
	std::string use = rev.empty() ? std::string("HEAD") : rev;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;

	oid.clear();
	if (use == "HEAD")
	{
		std::string head_ref;
		std::string head_sha;
		int ret = this->read_head(head_ref, head_sha);

		if (ret < 0) return 1;
		if (head_sha.empty())
		{
			code_vcs_error("no commits yet");
			return 1;
		}
		oid = head_sha;
	}
	else if (this->resolve_rev(use, oid) != 0)
	{
		code_vcs_error("unknown revision: " + use);
		return 1;
	}
	if (!this->odb->has_object(oid))
	{
		code_vcs_error("unknown revision: " + use);
		return 1;
	}
	if (this->odb->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	return this->odb->parse_commit(oid, payload, commit);
}

int Ccode_vcs_refs::list_refs(const std::string &prefix, std::map<std::string, std::string> &refs)
{
	std::string dir = code_vcs_join(this->repo_dir, prefix);

	refs.clear();
	if (!code_vcs_dir_exists(dir)) return 0;//no branch/tag yet is not an error
	return this->walk_refs(dir, prefix, refs, 0);
}

int Ccode_vcs_refs::walk_refs(const std::string &dir, const std::string &prefix,
	std::map<std::string, std::string> &refs, int depth)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("ref directory too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open ref directory: " + dir);
			return 1;
		}
		code_vcs_warn("can not open ref directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string ref_name = prefix + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);
		std::string text;
		std::string sha;

		if (names[i].size() >= 5 && names[i].compare(names[i].size() - 5, 5, ".lock") == 0) continue;
		if (is_dir[i])
		{
			if (this->walk_refs(full, ref_name, refs, depth + 1) != 0) return 1;
			continue;
		}
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_warn("invalid ref name, skipped: " + ref_name);
			continue;
		}
		if (this->odb->read_text(full, text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_warn("can not read ref, skipped: " + ref_name);
			continue;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_warn("invalid ref value, skipped: " + ref_name);
			continue;
		}
		refs[ref_name] = code_vcs_lower(text);
	}
	return 0;
}

int Ccode_vcs_refs::peel_tag(const std::string &oid, std::string &peeled)
{
	std::string current = oid;
	int depth = 0;

	peeled.clear();
	while (depth++ < 32)
	{
		std::string type;
		std::vector<unsigned char> payload;
		std::string text;
		size_t end;

		if (this->odb->read_object_any(current, type, payload) != 0) return 1;
		if (type != "tag")
		{
			peeled = current;
			return 0;
		}
		if (!payload.empty()) text.assign((const char *)&payload[0], payload.size());
		if (text.compare(0, 7, "object ") != 0) return 1;
		end = text.find('\n', 7);
		if (end == std::string::npos) end = text.size();
		current = code_vcs_lower(text.substr(7, end - 7));
		if (!code_vcs_is_sha(current)) return 1;
	}
	return 1;
}

int Ccode_vcs_refs::head_tree_files(std::map<std::string, std::string> &files)
{
	std::string ref_name;
	std::string sha;
	std::string type;
	code_vcs_commit commit;

	files.clear();
	if (this->read_head(ref_name, sha) < 0) return 1;
	if (sha.empty()) return 0;//unborn branch: HEAD has no tree yet
	{
		std::vector<unsigned char> payload;

		if (this->odb->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			//a hand-written ref may point at a blob (P106 smoke does this): treat as unborn
			code_vcs_warn("HEAD is not a commit, treated as unborn: " + sha);
			return 0;
		}
		if (this->odb->parse_commit(sha, payload, commit) != 0) return 1;
	}
	return this->odb->flatten_tree(commit.tree, "", files, 0);
}

int Ccode_vcs_refs::resolve_checkout_target(const std::string &target, std::string &oid,
	std::string &branch, bool &detached)
{
	std::string ref_name;
	std::string text;

	oid.clear();
	branch.clear();
	detached = false;
	if (code_vcs_is_sha(target))
	{
		oid = code_vcs_lower(target);
		detached = true;
	}
	else
	{
		if (target.size() > strlen("refs/heads/") &&
			target.compare(0, strlen("refs/heads/"), "refs/heads/") == 0)
		{
			branch = target.substr(strlen("refs/heads/"));
		}
		else
		{
			branch = target;
		}
		ref_name = "refs/heads/" + branch;
		if (!code_vcs_is_valid_ref_name(ref_name) ||
			!code_vcs_file_exists(this->ref_path(ref_name)))
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		if (this->odb->read_text(this->ref_path(ref_name), text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		oid = code_vcs_lower(text);
	}
	if (!this->odb->has_object(oid))
	{
		code_vcs_error("unknown revision: " + target);
		return 1;
	}
	return 0;
}

}

#ifndef CODE_VCS_REFS_TEST
#define CODE_VCS_REFS_TEST 0//1
#endif

#if CODE_VCS_REFS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
