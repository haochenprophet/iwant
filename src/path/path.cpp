#include "path.h"
#include "path_action.i"
#include "path_parse.h"
#include "path_url.h"
#include "path_fs.h"
#include "path_match.h"

#include <string>
#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

#ifndef PATH_TEST
#define PATH_TEST 0//1
#endif

Cpath::Cpath()
{
	this->name = "Cpath";
	this->alias = "path";
	this->win_rules = false;
	this->posix_rules = false;
	this->ci_rules = false;
	this->arg_count = 0;
}

Cpath::Cpath(const Cpath &other)
{
	this->s_url = other.s_url;
	this->s_term = other.s_term;
	this->win_rules = other.win_rules;
	this->posix_rules = other.posix_rules;
	this->ci_rules = other.ci_rules;
}

Cpath &Cpath::operator=(const Cpath &other)
{
	if (this == &other) return *this;
	this->my_clear();
	this->s_url = other.s_url;
	this->s_term = other.s_term;
	this->win_rules = other.win_rules;
	this->posix_rules = other.posix_rules;
	this->ci_rules = other.ci_rules;
	return *this;
}

Cpath &Cpath::operator=(const std::string &path_text)
{
	this->my_clear();
	this->s_url = path_text;
	return *this;
}

Cpath &Cpath::operator=(const char *path_text)
{
	this->my_clear();
	this->s_url = (path_text != nullptr) ? path_text : "";
	return *this;
}

static PathFlavor path_op_flavor(const Cpath &lhs)
{
	if (lhs.posix_rules) return PathFlavor::posix;
	if (lhs.win_rules) return PathFlavor::windows;
	return PathFlavor::auto_detect;
}

static std::string path_op_join(const Cpath &lhs, const std::string &right)
{
	PathFlavor f = path_op_flavor(lhs);

	if (lhs.s_url.empty()) return right;
	if (right.empty()) return lhs.s_url;
	return CpathParse::join(lhs.s_url, right, f);
}

static std::string path_op_strip(const Cpath &lhs, const std::string &right)
{
	PathFlavor f = path_op_flavor(lhs);
	CpathParts bp;
	CpathParts sp;
	std::vector<std::string> comps;
	char sep;
	std::string out;
	size_t keep;
	bool match = true;

	if (lhs.s_url.empty() || right.empty()) return lhs.s_url;
	if (f == PathFlavor::auto_detect) f = CpathParse::detect(lhs.s_url);
	if (!CpathParse::split(lhs.s_url, bp, f) || !CpathParse::split(right, sp, f)) return lhs.s_url;
	if (sp.comps.empty() || sp.absolute) return CpathParse::equal(lhs.s_url, right, f) ? std::string() : lhs.s_url;
	if (bp.comps.size() < sp.comps.size()) return lhs.s_url;
	keep = bp.comps.size() - sp.comps.size();
	for (size_t i = 0; i < sp.comps.size(); ++i)
	{
		const std::string &a = bp.comps[keep + i];
		const std::string &b = sp.comps[i];

		if (f == PathFlavor::windows)
		{
			if (CpathParse::win_normcase(a) != CpathParse::win_normcase(b)) { match = false; break; }
		}
		else if (a != b) { match = false; break; }
	}
	if (!match) return lhs.s_url;
	for (size_t i = 0; i < keep; ++i) comps.push_back(bp.comps[i]);
	if (comps.empty()) return bp.root;
	sep = CpathParse::separator(f);
	out = bp.root;
	for (size_t i = 0; i < comps.size(); ++i)
	{
		if (!out.empty() && out[out.size() - 1] != sep) out.push_back(sep);
		out += comps[i];
	}
	return out;
}

Cpath Cpath::operator+(const Cpath &other) const
{
	Cpath out(*this);

	out.s_url = path_op_join(*this, other.s_url);
	return out;
}

Cpath Cpath::operator+(const std::string &other) const
{
	Cpath out(*this);

	out.s_url = path_op_join(*this, other);
	return out;
}

Cpath Cpath::operator+(const char *other) const
{
	return this->operator+(std::string(other != nullptr ? other : ""));
}

Cpath &Cpath::operator+=(const Cpath &other)
{
	this->s_url = path_op_join(*this, other.s_url);
	return *this;
}

Cpath &Cpath::operator+=(const std::string &other)
{
	this->s_url = path_op_join(*this, other);
	return *this;
}

Cpath &Cpath::operator+=(const char *other)
{
	return this->operator+=(std::string(other != nullptr ? other : ""));
}

Cpath Cpath::operator-(const Cpath &other) const
{
	Cpath out(*this);

	out.s_url = path_op_strip(*this, other.s_url);
	return out;
}

Cpath Cpath::operator-(const std::string &other) const
{
	Cpath out(*this);

	out.s_url = path_op_strip(*this, other);
	return out;
}

Cpath Cpath::operator-(const char *other) const
{
	return this->operator-(std::string(other != nullptr ? other : ""));
}

Cpath &Cpath::operator-=(const Cpath &other)
{
	this->s_url = path_op_strip(*this, other.s_url);
	return *this;
}

Cpath &Cpath::operator-=(const std::string &other)
{
	this->s_url = path_op_strip(*this, other);
	return *this;
}

Cpath &Cpath::operator-=(const char *other)
{
	return this->operator-=(std::string(other != nullptr ? other : ""));
}

Cpath::~Cpath()
{
#if PATH_TEST
	std::cout << "Cpath::~Cpath()\n";
#endif
	this->my_clear();
}

// ---------------------------------------------------------------------------
// Round 9: command surface (six-step deal_cmd + BITn action table)
// ---------------------------------------------------------------------------


static PathFlavor path_cli_flavor(bool posix_rules, bool win_rules)
{
	if (posix_rules) return PathFlavor::posix;
	if (win_rules) return PathFlavor::windows;
	return PathFlavor::auto_detect;
}

static void path_cli_missing(const char *what)
{
	printf("error: missing argument <%s>\n", what);
}

int Cpath::set_action_parameter(int argc, char* argv[])
{
	this->arg_count = argc;
	this->win_rules = false;
	this->posix_rules = false;
	this->ci_rules = false;
	this->force_rules = false;
	this->s_arg2.clear();
	this->s_arg3.clear();
	this->s_arg4.clear();
	{
		std::vector<std::string> positional;

		for (int i = 2; i < argc; ++i)
		{
			std::string a = (argv[i] != nullptr) ? argv[i] : "";

			if (a == "--windows") { this->win_rules = true; continue; }
			if (a == "--posix") { this->posix_rules = true; continue; }
			if (a == "--ci") { this->ci_rules = true; continue; }
			if (a == "--force") { this->force_rules = true; continue; }
			positional.push_back(a);
		}
		if (!positional.empty()) this->s_arg2 = positional[0];
		if (positional.size() > 1) this->s_arg3 = positional[1];
		if (positional.size() > 2) this->s_arg4 = positional[2];
		if (positional.size() > 2 && this->action == (ACTION_T)PathAtcion::list) this->s_arg3 = positional[2];
	}
	return 0;
}

int Cpath::do_action(void *a)
{
	PathFlavor flavor = path_cli_flavor(this->posix_rules, this->win_rules);
	bool windows = !this->posix_rules;
	std::string out;
	std::string err;

	if (this->action == (ACTION_T)PathAtcion::help)
	{
		this->action_help(path_action, (int)PATH_ACTION_COUNT);
		printf("path: windows/posix analysis, normalization, URL/FTP/HTTP bridge, filesystem facts\n");
		printf("usage: path_cli <action> <path> [second] [--windows|--posix] [--ci]\n");
		return this->set_main_ret(0);
	}
	if (this->s_arg2.empty())
	{
		path_cli_missing("path");
		return this->set_main_ret(-1);
	}
	if (this->action == (ACTION_T)PathAtcion::detect)
	{
		printf("%s\n", CpathParse::flavor_name(CpathParse::detect(this->s_arg2)).c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::is_abs || this->action == (ACTION_T)PathAtcion::is_rel ||
		this->action == (ACTION_T)PathAtcion::is_url)
	{
		bool value = (this->action == (ACTION_T)PathAtcion::is_abs) ? CpathParse::is_absolute(this->s_arg2, flavor) :
			((this->action == (ACTION_T)PathAtcion::is_rel) ? CpathParse::is_relative(this->s_arg2, flavor) :
				CpathParse::is_url(this->s_arg2));
		printf("%d\n", value ? 1 : 0);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::root) { printf("%s\n", CpathParse::root(this->s_arg2, flavor).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::dirname) { printf("%s\n", CpathParse::dirname(this->s_arg2, flavor).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::basename) { printf("%s\n", CpathParse::basename(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::ext) { printf("%s\n", CpathParse::ext(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::stem) { printf("%s\n", CpathParse::stem(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::parent) { printf("%s\n", CpathParse::parent(this->s_arg2, flavor).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::normalize) { printf("%s\n", CpathParse::normalize(this->s_arg2, flavor).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::components || this->action == (ACTION_T)PathAtcion::ancestors)
	{
		std::vector<std::string> list;

		if (this->action == (ACTION_T)PathAtcion::components) list = CpathParse::components(this->s_arg2, flavor);
		else list = CpathParse::ancestors(this->s_arg2, flavor);
		for (size_t i = 0; i < list.size(); ++i) printf("%s\n", list[i].c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::split)
	{
		CpathParts parts;

		if (!CpathParse::split(this->s_arg2, parts, flavor)) { printf("error: split failed\n"); return this->set_main_ret(-1); }
		printf("root=%s\n", parts.root.c_str());
		printf("drive=%s\n", parts.drive.c_str());
		printf("unc=%d\n", parts.unc ? 1 : 0);
		printf("extended=%d\n", parts.extended ? 1 : 0);
		printf("absolute=%d\n", parts.absolute ? 1 : 0);
		printf("base=%s\n", parts.base.c_str());
		printf("ext=%s\n", parts.ext.c_str());
		printf("comps=");
		for (size_t i = 0; i < parts.comps.size(); ++i) printf("%s%s", i ? "|" : "", parts.comps[i].c_str());
		printf("\n");
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::join || this->action == (ACTION_T)PathAtcion::relpath ||
		this->action == (ACTION_T)PathAtcion::equal || this->action == (ACTION_T)PathAtcion::within ||
		this->action == (ACTION_T)PathAtcion::same || this->action == (ACTION_T)PathAtcion::match ||
		this->action == (ACTION_T)PathAtcion::hasext || this->action == (ACTION_T)PathAtcion::resolve)
	{
		if (this->s_arg3.empty() && this->action != (ACTION_T)PathAtcion::hasext)
		{
			path_cli_missing("second");
			return this->set_main_ret(-1);
		}
		if (this->action == (ACTION_T)PathAtcion::join) printf("%s\n", CpathParse::join(this->s_arg2, this->s_arg3, flavor).c_str());
		else if (this->action == (ACTION_T)PathAtcion::relpath) printf("%s\n", CpathParse::relative(this->s_arg2, this->s_arg3, flavor).c_str());
		else if (this->action == (ACTION_T)PathAtcion::equal) printf("%d\n", (windows ? CpathParse::equal(this->s_arg2, this->s_arg3, PathFlavor::windows) : CpathParse::equal(this->s_arg2, this->s_arg3, PathFlavor::posix)) ? 1 : 0);
		else if (this->action == (ACTION_T)PathAtcion::within) printf("%d\n", CpathFs::is_within(this->s_arg2, this->s_arg3) ? 1 : 0);
		else if (this->action == (ACTION_T)PathAtcion::same) printf("%d\n", CpathFs::is_same(this->s_arg2, this->s_arg3) ? 1 : 0);
		else if (this->action == (ACTION_T)PathAtcion::match) printf("%d\n", CpathMatch::match_path(this->s_arg2, this->s_arg3, windows, this->ci_rules) ? 1 : 0);
		else if (this->action == (ACTION_T)PathAtcion::hasext) printf("%d\n", CpathMatch::has_extension(this->s_arg2, this->s_arg3) ? 1 : 0);
		else if (CpathUrl::resolve(this->s_arg2, this->s_arg3, out, &err) != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		else printf("%s\n", out.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::urlparse)
	{
		printf("scheme=%s\n", CpathUrl::scheme_of(this->s_arg2).c_str());
		printf("authority=%s\n", CpathUrl::authority_of(this->s_arg2).c_str());
		printf("path=%s\n", CpathUrl::path_of(this->s_arg2).c_str());
		printf("decoded=%s\n", CpathUrl::path_of(this->s_arg2, true).c_str());
		printf("strip=%s\n", CpathUrl::strip_query_fragment(this->s_arg2).c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::url_to_path || this->action == (ACTION_T)PathAtcion::path_to_url)
	{
		int ret = (this->action == (ACTION_T)PathAtcion::url_to_path) ?
			CpathUrl::file_url_to_fs_path(this->s_arg2, windows, out, &err) :
			CpathUrl::fs_path_to_file_url(this->s_arg2, windows, out, &err);

		if (ret != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		printf("%s\n", out.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::ftp_norm) { printf("%s\n", CpathUrl::ftp_normalize(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::ftp_parent) { printf("%s\n", CpathUrl::ftp_parent(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::http_norm) { printf("%s\n", CpathUrl::http_normalize_path(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::absolute || this->action == (ACTION_T)PathAtcion::canonical)
	{
		int ret = (this->action == (ACTION_T)PathAtcion::absolute) ?
			CpathFs::absolute(this->s_arg2, out, &err) : CpathFs::canonical(this->s_arg2, out, &err);

		if (ret != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		printf("%s\n", out.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::expand) { printf("%s\n", CpathFs::expand(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::exists) { printf("%d\n", CpathFs::exists(this->s_arg2) ? 1 : 0); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::isfile) { printf("%d\n", CpathFs::is_file(this->s_arg2) ? 1 : 0); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::isdir) { printf("%d\n", CpathFs::is_dir(this->s_arg2) ? 1 : 0); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::list)
	{
		std::string term = this->s_arg3;
		int recursive = (!term.empty() && (term == "1" || term == "true")) ? 1 : 0;
		int rc;

		if (!term.empty() && term != "1" && term != "true") this->s_term = term; else this->s_term.clear();
		rc = this->list(&this->s_arg2, this->s_term.empty() ? nullptr : &this->s_term, 0, 1, recursive);
		if (rc != 0) { printf("error: list failed\n"); return this->set_main_ret(-1); }
		this->display();
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::find || this->action == (ACTION_T)PathAtcion::tree ||
		this->action == (ACTION_T)PathAtcion::du || this->action == (ACTION_T)PathAtcion::list_detail)
	{
		std::string err;
		std::vector<std::string> lines;

		if (this->action == (ACTION_T)PathAtcion::find)
		{
			if (this->s_arg3.empty()) { path_cli_missing("pattern"); return this->set_main_ret(-1); }
			if (CpathFs::find(this->s_arg2, this->s_arg3, this->ci_rules, lines, &err) != 0)
			{
				printf("error=%s\n", err.c_str());
				return this->set_main_ret(-1);
			}
			for (size_t i = 0; i < lines.size(); ++i) printf("%s\n", lines[i].c_str());
			return this->set_main_ret(0);
		}
		if (this->action == (ACTION_T)PathAtcion::tree)
		{
			int depth = this->s_arg3.empty() ? 3 : atoi(this->s_arg3.c_str());

			if (CpathFs::tree(this->s_arg2, depth, lines, &err) != 0)
			{
				printf("error=%s\n", err.c_str());
				return this->set_main_ret(-1);
			}
			for (size_t i = 0; i < lines.size(); ++i) printf("%s\n", lines[i].c_str());
			return this->set_main_ret(0);
		}
		if (this->action == (ACTION_T)PathAtcion::du)
		{
			unsigned long long bytes = 0;
			unsigned long long files = 0;

			if (CpathFs::du(this->s_arg2, bytes, files, &err) != 0)
			{
				printf("error=%s\n", err.c_str());
				return this->set_main_ret(-1);
			}
			printf("bytes=%llu\n", bytes);
			printf("files=%llu\n", files);
			return this->set_main_ret(0);
		}
		if (CpathFs::list_detail(this->s_arg2, lines, &err) != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		for (size_t i = 0; i < lines.size(); ++i) printf("%s\n", lines[i].c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::rename ||
		this->action == (ACTION_T)PathAtcion::set_readonly ||
		this->action == (ACTION_T)PathAtcion::set_hidden ||
		this->action == (ACTION_T)PathAtcion::set_times ||
		this->action == (ACTION_T)PathAtcion::symlink)
	{
		std::string err;
		int ret = 0;

		if (this->action == (ACTION_T)PathAtcion::rename)
		{
			if (this->s_arg3.empty()) { path_cli_missing("destination"); return this->set_main_ret(-1); }
			ret = CpathFs::rename_path(this->s_arg2, this->s_arg3, this->force_rules, &err);
		}
		else if (this->action == (ACTION_T)PathAtcion::set_readonly || this->action == (ACTION_T)PathAtcion::set_hidden)
		{
			bool value = (this->s_arg3.empty() || this->s_arg3 == "1" || this->s_arg3 == "true");
			int kind = (this->action == (ACTION_T)PathAtcion::set_readonly) ? 0 : 1;

			ret = CpathFs::set_attribute(this->s_arg2, kind, value, &err);
		}
		else if (this->action == (ACTION_T)PathAtcion::set_times)
		{
			long long mtime;
			long long atime = -1;
			char *end = nullptr;

			if (this->s_arg3.empty()) { path_cli_missing("mtime"); return this->set_main_ret(-1); }
			errno = 0;
			mtime = strtoll(this->s_arg3.c_str(), &end, 10);
			if (end == this->s_arg3.c_str() || *end != '\0' || errno == ERANGE ||
				mtime < 0 || mtime > 253402300799LL)
			{
				printf("error=invalid mtime\n");
				return this->set_main_ret(-1);
			}
			if (!this->s_arg4.empty())
			{
				errno = 0;
				atime = strtoll(this->s_arg4.c_str(), &end, 10);
				if (end == this->s_arg4.c_str() || *end != '\0' || errno == ERANGE ||
					atime < 0 || atime > 253402300799LL)
				{
					printf("error=invalid atime\n");
					return this->set_main_ret(-1);
				}
			}
			ret = CpathFs::set_times(this->s_arg2, mtime, atime, &err);
		}
		else
		{
			if (this->s_arg3.empty()) { path_cli_missing("link"); return this->set_main_ret(-1); }
			ret = CpathFs::create_symlink(this->s_arg2, this->s_arg3, &err);
		}
		if (ret != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		printf("ok=%s\n", this->s_arg2.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::remove_file ||
		this->action == (ACTION_T)PathAtcion::remove_dir ||
		this->action == (ACTION_T)PathAtcion::remove_tree)
	{
		std::string err;
		int ret;

		if (this->action == (ACTION_T)PathAtcion::remove_file) ret = CpathFs::remove_file(this->s_arg2, &err);
		else if (this->action == (ACTION_T)PathAtcion::remove_dir) ret = CpathFs::remove_dir(this->s_arg2, &err);
		else ret = CpathFs::remove_tree(this->s_arg2, &err);
		if (ret != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		printf("ok=%s\n", this->s_arg2.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::mkdir || this->action == (ACTION_T)PathAtcion::mkdirs)
	{
		bool recursive = (this->action == (ACTION_T)PathAtcion::mkdirs);
		std::string err;

		if (CpathFs::make_dir(this->s_arg2, recursive, recursive, &err) != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		printf("ok=%s\n", this->s_arg2.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::touch || this->action == (ACTION_T)PathAtcion::create_empty)
	{
		std::string err;
		int ret = (this->action == (ACTION_T)PathAtcion::touch) ?
			CpathFs::touch(this->s_arg2, &err) : CpathFs::create_empty(this->s_arg2, &err);

		if (ret != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		printf("ok=%s\n", this->s_arg2.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::temp_path)
	{
		std::string err;
		std::string out;

		if (CpathFs::temp_path(this->s_arg2, this->s_arg3, out, &err) != 0)
		{
			printf("error=%s\n", err.c_str());
			return this->set_main_ret(-1);
		}
		printf("%s\n", out.c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::stat || this->action == (ACTION_T)PathAtcion::show)
	{
		CpathInfo st;
		std::string err;

		if (CpathFs::info(this->s_arg2, st, &err) != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		if (this->action == (ACTION_T)PathAtcion::show)
		{
			std::string abs;
			std::string can;
			std::string url;

			CpathFs::absolute(this->s_arg2, abs, nullptr);
			CpathFs::canonical(this->s_arg2, can, nullptr);
			CpathUrl::fs_path_to_file_url(can.empty() ? abs : can, windows, url, nullptr);
			printf("path=%s\n", this->s_arg2.c_str());
			printf("absolute=%s\n", abs.c_str());
			printf("canonical=%s\n", can.c_str());
			printf("url=%s\n", url.c_str());
			printf("volume=%s\n", CpathFs::volume_root(this->s_arg2).c_str());
		}
		printf("exists=%d\n", st.exists ? 1 : 0);
		printf("type=%s\n", CpathFs::type_name(st).c_str());
		printf("size=%lld\n", st.size);
		printf("mtime=%lld\n", st.mtime);
		printf("atime=%lld\n", st.atime);
		printf("ctime=%lld\n", st.ctime);
		printf("attributes=0x%llx\n", st.attributes);
		printf("readonly=%d\n", st.readonly ? 1 : 0);
		printf("hidden=%d\n", st.hidden ? 1 : 0);
		printf("system=%d\n", st.system ? 1 : 0);
		printf("link=%d\n", st.is_link ? 1 : 0);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::size || this->action == (ACTION_T)PathAtcion::mtime || this->action == (ACTION_T)PathAtcion::atime)
	{
		CpathInfo st;
		std::string err;

		if (CpathFs::info(this->s_arg2, st, &err) != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		if (this->action == (ACTION_T)PathAtcion::size) printf("%lld\n", st.size);
		else if (this->action == (ACTION_T)PathAtcion::mtime) printf("%lld\n", st.mtime);
		else printf("%lld\n", st.atime);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::type)
	{
		CpathInfo st;

		if (CpathFs::info(this->s_arg2, st, nullptr) != 0) printf("missing\n");
		else printf("%s\n", CpathFs::type_name(st).c_str());
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::attrs)
	{
		CpathInfo st;
		std::string err;

		if (CpathFs::info(this->s_arg2, st, &err) != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		printf("0x%llx\n", st.attributes);
		return this->set_main_ret(0);
	}
	if (this->action == (ACTION_T)PathAtcion::volume) { printf("%s\n", CpathFs::volume_root(this->s_arg2).c_str()); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::disk_free) { printf("%llu\n", CpathFs::disk_free(this->s_arg2)); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::is_link) { printf("%d\n", CpathFs::is_link(this->s_arg2) ? 1 : 0); return this->set_main_ret(0); }
	if (this->action == (ACTION_T)PathAtcion::readlink)
	{
		std::string err;
		std::string target;

		if (CpathFs::readlink(this->s_arg2, target, &err) != 0) { printf("error=%s\n", err.c_str()); return this->set_main_ret(-1); }
		printf("%s\n", target.c_str());
		return this->set_main_ret(0);
	}
	printf("error: action not implemented\n");
	return this->set_main_ret(-1);
}

int Cpath::deal_cmd(int argc, char *argv[])
{
	if (argc < 2)
	{
		this->action_help(path_action, (int)PATH_ACTION_COUNT);
		return -1;
	}
	this->cmd.argc = argc;
	this->cmd.argv = argv;
	if (this->get_cmd(argc, argv, (char *)"silent") >= 0) this->silent = 1;
	{
		ACTION_T found = this->get_action(path_action, (int)PATH_ACTION_COUNT, argv[1]);

		if (found == 0)
		{
			printf("error: unknown action: %s\n", argv[1]);
			this->action_help(path_action, (int)PATH_ACTION_COUNT);
			return -1;
		}
		this->action = found;
	}
	if (this->set_action_parameter(argc, argv) != 0) return -1;
	this->do_action();
	return 0;
}


// ---------------------------------------------------------------------------
// POSIX branch
// ---------------------------------------------------------------------------
#if LINUX_OS

int Cpath::push_back(dir_t *dir_name, file_t *file_name, int display)
{
	DIR_T *p_name;
	size_t size;

	if (dir_name == nullptr || file_name == nullptr) return -1;
	size = strlen(dir_name) + 1 + strlen(file_name) + 1;
	if ((size_t)this->allot((int)size, (void **)&p_name) < size) return -1;
	snprintf(p_name, size, "%s/%s", dir_name, file_name);
	this->name_list.push_back(p_name);
	if (display) printf("%s\n", p_name);
	return 0;
}

int Cpath::list(DIR_T *dir_name, DIR_T *term, int display, int to_list, int recursive)
{
	DIR *p_dir;
	struct dirent *p_dirent;

	if (dir_name == nullptr) return -1;
	if ((p_dir = opendir(dir_name)) == nullptr) return -1;

	while ((p_dirent = readdir(p_dir)) != nullptr)
	{
		if (strcmp(p_dirent->d_name, ".") == 0 || strcmp(p_dirent->d_name, "..") == 0) continue;
		if (p_dirent->d_type & DT_DIR)
		{
			if (display) printf(" %s   <DIR>\n", p_dirent->d_name);
			if (recursive)
			{
				std::string sub = std::string(dir_name) + "/" + p_dirent->d_name;

				this->list((DIR_T *)sub.c_str(), term, display, to_list, recursive);
			}
			continue;//directories are traversed, not added to name_list
		}
		if (term != nullptr && term[0] != 0 && strstr(p_dirent->d_name, term) == nullptr) continue;
		if (to_list) this->push_back(dir_name, p_dirent->d_name, display);
	}

	closedir(p_dir);
	return 0;
}

#endif//LINUX_OS

// ---------------------------------------------------------------------------
// Windows branch
// ---------------------------------------------------------------------------
#if WINDOWS_OS

int Cpath::push_back(dir_t *dir_name, file_t *file_name, int display)
{
	DIR_T *p_name;
	size_t chars;

	if (dir_name == nullptr || file_name == nullptr) return -1;
	chars = wcslen(dir_name) + 1 + wcslen(file_name) + 1;
	if ((size_t)this->allot((int)(chars * sizeof(DIR_T)), (void **)&p_name) < chars * sizeof(DIR_T)) return -1;
	wcscpy(p_name, dir_name);
	wcscat(p_name, TEXT("\\"));
	wcscat(p_name, file_name);
	this->name_list.push_back(p_name);
	if (display) _tprintf(TEXT("%s\n"), p_name);
	return 0;
}

int Cpath::list(DIR_T *dir_name, DIR_T *term, int display, int to_list, int recursive)
{
	WIN32_FIND_DATA ffd;
	HANDLE hFind;
	std::wstring dir = (dir_name != nullptr) ? dir_name : L"";
	std::wstring pattern;

	if (dir.empty()) return -1;
	while (dir.size() > 3 && (dir[dir.size() - 1] == L'\\' || dir[dir.size() - 1] == L'/'))
		dir.erase(dir.size() - 1);
	pattern = dir + TEXT("\\*");
	hFind = FindFirstFile(pattern.c_str(), &ffd);
	if (hFind == INVALID_HANDLE_VALUE) return -1;

	do
	{
		if (wcscmp(ffd.cFileName, TEXT(".")) == 0 || wcscmp(ffd.cFileName, TEXT("..")) == 0) continue;
		if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (display) _tprintf(TEXT("  %s/   <DIR>\n"), ffd.cFileName);
			if (recursive)
			{
				std::wstring sub = dir + TEXT("\\") + ffd.cFileName;

				this->list((DIR_T *)sub.c_str(), term, display, to_list, recursive);
			}
			continue;//directories are traversed, not added to name_list
		}
		if (term != nullptr && term[0] != 0 && wcsstr(ffd.cFileName, term) == nullptr) continue;
		if (to_list) this->push_back((dir_t *)dir.c_str(), ffd.cFileName, display);
	} while (FindNextFile(hFind, &ffd) != 0);

	FindClose(hFind);
	return 0;
}

#endif //WINDOWS_OS

int Cpath::list(string *dir_name, string *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr || dir_name->empty()) return -1;
#if WINDOWS_OS
	this->ws_url = this->s_ws(dir_name);
	this->ws_term = (term != nullptr) ? this->s_ws(term) : std::wstring();
	return this->list((DIR_T *)this->ws_url.c_str(), (DIR_T *)this->ws_term.c_str(), display, to_list, recursive);
#endif
#if LINUX_OS
	return this->list((DIR_T *)dir_name->c_str(),
		(term != nullptr) ? (DIR_T *)term->c_str() : nullptr, display, to_list, recursive);
#endif
}

int Cpath::list(wstring *dir_name, wstring *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr || dir_name->empty()) return -1;
#if WINDOWS_OS
	return this->list((DIR_T *)dir_name->c_str(),
		(term != nullptr) ? (DIR_T *)term->c_str() : nullptr, display, to_list, recursive);
#endif
#if LINUX_OS
	this->s_url = this->ws_s(dir_name);
	this->s_term = (term != nullptr) ? this->ws_s(term) : string();
	return this->list((DIR_T *)this->s_url.c_str(),
		term != nullptr ? (DIR_T *)this->s_term.c_str() : nullptr, display, to_list, recursive);
#endif
}

#if WINDOWS_OS
int Cpath::list(char *dir_name, char *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr) return -1;

	this->s_url = dir_name;
	this->s_term = (term != nullptr) ? term : "";
	if (this->s_url.empty()) return -1;
	this->ws_url = this->s_ws(&this->s_url);
	this->ws_term = this->s_ws(&this->s_term);
	return this->list((DIR_T *)this->ws_url.c_str(), (DIR_T *)this->ws_term.c_str(), display, to_list, recursive);
}
#endif

int Cpath::list_s(int display, int to_list, int recursive)//get list to name_list
{
	return this->list((string *)&this->s_url, (string *)&this->s_term, display, to_list, recursive);
}

int Cpath::list_ws(int display, int to_list, int recursive)//get list to name_list
{
	return this->list((std::wstring *)&this->ws_url, (std::wstring *)&this->ws_term, display, to_list, recursive);
}

int Cpath::display(void *p)
{
	if (!p) return -1;
#if WINDOWS_OS
	_tprintf(TEXT("%s\n"), (TCHAR *)p);
#endif
#if LINUX_OS
	std::cout << (DIR_T *)p << endl;
#endif
	return 0;
}

int Cpath::display()
{
	if (this->name_list.empty()) return -1;
	{
		NAME_LIST::iterator it;

		for (it = this->name_list.begin(); it != this->name_list.end(); ++it) this->display((void *)*it);
	}
	return 0;
}

int Cpath::my_clear(void *p)
{
	DIR_T *i;

	while (!name_list.empty())
	{
		i = name_list.back();
		if (PATH_TEST) this->display(i);
		if (i) this->delete_allot((void **)&i);
		name_list.pop_back();
	}
	this->name_list.clear();
	return 0;
}

int Cpath::execute(Object *o) //execute input func
{
	if (this->name_list.empty()) return -1;
	{
		NAME_LIST::iterator it;
		int ret = -1;

		for (it = this->name_list.begin(); it != this->name_list.end(); ++it)
		{
			ret = o->execute((void *)*it);
			if (ret != 0) break;
		}
		return ret;
	}
}

#if PATH_TEST
#include "all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "PATH_TEST\n\n";
#if WINDOWS_OS
	DIR_T *dir = L"../../src";
	DIR_T *term = L"";
#endif
#if LINUX_OS
	DIR_T *dir = (DIR_T *)".";
	DIR_T *term = (char *)".cpp";
#endif
	Cpath p;
	p.list(dir, term, 1);
	return 0;
}
#endif
