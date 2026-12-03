// path-class validation CLI: path_test <action> <path...>
// Prints stable machine lines consumed by smoke.py.
#include "path/path_parse.h"
#include "path/path_url.h"
#include "path/path_fs.h"
#include "path/path_match.h"
#include "path/path.h"

#include <stdio.h>
#include <string.h>

static int print_split(const std::string &path)
{
	CpathParts parts;

	if (!CpathParse::split(path, parts)) return 1;
	printf("root=%s\n", parts.root.c_str());
	printf("drive=%s\n", parts.drive.c_str());
	printf("unc=%d\n", parts.unc ? 1 : 0);
	printf("extended=%d\n", parts.extended ? 1 : 0);
	printf("absolute=%d\n", parts.absolute ? 1 : 0);
	printf("base=%s\n", parts.base.c_str());
	printf("ext=%s\n", parts.ext.c_str());
	printf("comps=");
	for (size_t i = 0; i < parts.comps.size(); ++i)
	{
		if (i) printf("|");
		printf("%s", parts.comps[i].c_str());
	}
	printf("\n");
	return 0;
}

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		fprintf(stderr, "usage: path_test <action> [path] [args...]\n");
		return 2;
	}
	{
		std::string action = argv[1];
		std::string path = argc > 2 ? argv[2] : "";
		bool no_path = (action == "cwd" || action == "home" || action == "temp");

		if (!no_path && argc < 3)
		{
			fprintf(stderr, "usage: path_test <action> <path> [args...]\n");
			return 2;
		}

		if (action == "detect") { printf("%s\n", CpathParse::flavor_name(CpathParse::detect(path)).c_str()); return 0; }
		if (action == "isurl") { printf("%d\n", CpathParse::is_url(path) ? 1 : 0); return 0; }
		if (action == "abs") { printf("%d\n", CpathParse::is_absolute(path) ? 1 : 0); return 0; }
		if (action == "rel") { printf("%d\n", CpathParse::is_relative(path) ? 1 : 0); return 0; }
		if (action == "root") { printf("%s\n", CpathParse::root(path).c_str()); return 0; }
		if (action == "split") return print_split(path);
		if (action == "comps")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc > 3) { if (0 == strcmp(argv[3], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[3], "posix")) flavor = PathFlavor::posix; }
			std::vector<std::string> comps = CpathParse::components(path, flavor);
			for (size_t i = 0; i < comps.size(); ++i) printf("%s\n", comps[i].c_str());
			return 0;
		}
		if (action == "dirname") { printf("%s\n", CpathParse::dirname(path).c_str()); return 0; }
		if (action == "basename") { printf("%s\n", CpathParse::basename(path).c_str()); return 0; }
		if (action == "ext") { printf("%s\n", CpathParse::ext(path).c_str()); return 0; }
		if (action == "stem") { printf("%s\n", CpathParse::stem(path).c_str()); return 0; }
		if (action == "cli")
		{
			Cpath p;

			if (p.deal_cmd(argc - 1, argv + 1) != 0) return 1;
			{
				int ret = p.main_return_value;

				return ret < 0 ? 1 : ret;
			}
		}
		if (action == "opadd" || action == "opsub" || action == "opset" || action == "opchain" || action == "opcopy")
		{
			Cpath a;
			Cpath r;

			if (argc < 4 && action != "opset") return 2;
			a = path;
			if (action == "opadd") { a += argv[3]; printf("%s\n", a.path_text().c_str()); return 0; }
			if (action == "opsub") { a -= argv[3]; printf("%s\n", a.path_text().c_str()); return 0; }
			if (action == "opset") { a = argv[3]; printf("%s\n", a.path_text().c_str()); return 0; }
			if (action == "opchain")
			{
				if (argc < 5) return 2;
				r = a + argv[3] + argv[4];
				printf("%s\n", r.path_text().c_str());
				return 0;
			}
			{
				Cpath b;

				if (argc < 4) return 2;
				b = argv[3];
				a = b;
				printf("%s\n", a.path_text().c_str());
				return 0;
			}
		}
		if (action == "match" || action == "matchpath")
		{
			bool ci = false;
			bool windows = true;
			std::string text;

			if (action == "match")
			{
				if (argc < 4) return 2;
				text = argv[3];
				if (argc > 4 && 0 == strcmp(argv[4], "ci")) ci = true;
				printf("%d\n", CpathMatch::match(path, text, ci) ? 1 : 0);
				return 0;
			}
			if (argc < 4) return 2;
			text = argv[3];
			if (argc > 4 && 0 == strcmp(argv[4], "posix")) windows = false;
			if (argc > 5 && 0 == strcmp(argv[5], "ci")) ci = true;
			printf("%d\n", CpathMatch::match_path(path, text, windows, ci) ? 1 : 0);
			return 0;
		}
		if (action == "hasext")
		{
			if (argc < 4) return 2;
			printf("%d\n", CpathMatch::has_extension(path, argv[3]) ? 1 : 0);
			return 0;
		}
		if (action == "list")
		{
			std::string dir = path;
			std::string term;
			bool has_term = (argc > 3 && argv[3][0] != 0);
			int recursive = (argc > 4) ? atoi(argv[4]) : 0;
			Cpath p;

			if (has_term) term = argv[3];
			if (p.list(&dir, has_term ? &term : nullptr, 0, 1, recursive) != 0)
			{
				printf("error=list\n");
				return 1;
			}
			p.display();
			return 0;
		}
		if (action == "cwd") { std::string out; printf("%d\n", CpathFs::getcwd(out)); printf("%s\n", out.c_str()); return 0; }
		if (action == "home") { printf("%s\n", CpathFs::home_dir().c_str()); return 0; }
		if (action == "temp") { printf("%s\n", CpathFs::temp_dir().c_str()); return 0; }
		if (action == "abspath")
		{
			std::string out; std::string err;
			if (CpathFs::absolute(path, out, &err) != 0) { printf("error=%s\n", err.c_str()); return 1; }
			printf("%s\n", out.c_str()); return 0;
		}
		if (action == "canon")
		{
			std::string out; std::string err;
			if (CpathFs::canonical(path, out, &err) != 0) { printf("error=%s\n", err.c_str()); return 1; }
			printf("%s\n", out.c_str()); return 0;
		}
		if (action == "exists") { printf("%d\n", CpathFs::exists(path) ? 1 : 0); return 0; }
		if (action == "isfile") { printf("%d\n", CpathFs::is_file(path) ? 1 : 0); return 0; }
		if (action == "isdir") { printf("%d\n", CpathFs::is_dir(path) ? 1 : 0); return 0; }
		if (action == "expanduser") { printf("%s\n", CpathFs::expand_user(path).c_str()); return 0; }
		if (action == "expandenv") { printf("%s\n", CpathFs::expand_env(path).c_str()); return 0; }
		if (action == "expand") { printf("%s\n", CpathFs::expand(path).c_str()); return 0; }
		if (action == "within" || action == "same")
		{
			if (argc < 4) return 2;
			if (action == "within") printf("%d\n", CpathFs::is_within(path, argv[3]) ? 1 : 0);
			else printf("%d\n", CpathFs::is_same(path, argv[3]) ? 1 : 0);
			return 0;
		}
		if (action == "ftppath") { printf("%s\n", CpathUrl::ftp_path_of(path).c_str()); return 0; }
		if (action == "ftpnorm") { printf("%s\n", CpathUrl::ftp_normalize(path).c_str()); return 0; }
		if (action == "ftpparent") { printf("%s\n", CpathUrl::ftp_parent(path).c_str()); return 0; }
		if (action == "ftpabs") { printf("%d\n", CpathUrl::ftp_is_absolute(path) ? 1 : 0); return 0; }
		if (action == "httppath") { printf("%s\n", CpathUrl::http_path_of(path).c_str()); return 0; }
		if (action == "httpnorm") { printf("%s\n", CpathUrl::http_normalize_path(path).c_str()); return 0; }
		if (action == "withquery") { printf("%s\n", CpathUrl::url_with_query(path).c_str()); return 0; }
		if (action == "urlfs2")
		{
			bool windows = (argc > 3 && 0 == strcmp(argv[3], "posix")) ? false : true;
			std::string out;
			std::string err;

			if (CpathUrl::url_path_to_fs_path_ex(path, windows, true, out, &err) != 0)
			{
				printf("error=%s\n", err.c_str());
				return 1;
			}
			printf("%s\n", out.c_str());
			return 0;
		}
		if (action == "urlpath")
		{
			printf("scheme=%s\n", CpathUrl::scheme_of(path).c_str());
			printf("authority=%s\n", CpathUrl::authority_of(path).c_str());
			printf("path=%s\n", CpathUrl::path_of(path).c_str());
			printf("decoded=%s\n", CpathUrl::path_of(path, true).c_str());
			printf("strip=%s\n", CpathUrl::strip_query_fragment(path).c_str());
			return 0;
		}
		if (action == "urlfile" || action == "fspath")
		{
			bool windows = (argc > 3 && 0 == strcmp(argv[3], "posix")) ? false : true;
			std::string out;
			std::string err;
			bool whole = (action == "urlfile");
			int ret = whole ? CpathUrl::file_url_to_fs_path(path, windows, out, &err)
				: CpathUrl::url_path_to_fs_path(path, windows, out, &err);

			if (ret != 0)
			{
				printf("error=%s\n", err.c_str());
				return 1;
			}
			printf("%s\n", out.c_str());
			return 0;
		}
		if (action == "fileurl" || action == "urlpathfrom")
		{
			bool windows = (argc > 3 && 0 == strcmp(argv[3], "posix")) ? false : true;
			std::string out;
			std::string err;
			bool whole = (action == "fileurl");
			int ret = whole ? CpathUrl::fs_path_to_file_url(path, windows, out, &err)
				: CpathUrl::fs_path_to_url_path(path, windows, out, &err);

			if (ret != 0)
			{
				printf("error=%s\n", err.c_str());
				return 1;
			}
			printf("%s\n", out.c_str());
			return 0;
		}
		if (action == "resolve")
		{
			std::string out;
			std::string err;

			if (argc < 4) return 2;
			if (CpathUrl::resolve(path, argv[3], out, &err) != 0)
			{
				printf("error=%s\n", err.c_str());
				return 1;
			}
			printf("%s\n", out.c_str());
			return 0;
		}
		if (action == "count")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc > 3) { if (0 == strcmp(argv[3], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[3], "posix")) flavor = PathFlavor::posix; }
			printf("%d\n", CpathParse::component_count(path, flavor));
			return 0;
		}
		if (action == "at")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc < 4) return 2;
			if (argc > 4) { if (0 == strcmp(argv[4], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[4], "posix")) flavor = PathFlavor::posix; }
			printf("%s\n", CpathParse::component_at(path, atoi(argv[3]), flavor).c_str());
			return 0;
		}
		if (action == "parent")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc > 3) { if (0 == strcmp(argv[3], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[3], "posix")) flavor = PathFlavor::posix; }
			printf("%s\n", CpathParse::parent(path, flavor).c_str());
			return 0;
		}
		if (action == "ancestors")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc > 3) { if (0 == strcmp(argv[3], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[3], "posix")) flavor = PathFlavor::posix; }
			std::vector<std::string> out = CpathParse::ancestors(path, flavor);
			for (size_t i = 0; i < out.size(); ++i) printf("%s\n", out[i].c_str());
			return 0;
		}
		if (action == "hasdrive") { printf("%d\n", CpathParse::has_drive(path) ? 1 : 0); return 0; }
		if (action == "drive") { printf("%s\n", CpathParse::drive(path).c_str()); return 0; }
		if (action == "rooted") { printf("%d\n", CpathParse::is_rooted(path) ? 1 : 0); return 0; }
		if (action == "unc") { printf("%d\n", CpathParse::is_unc(path) ? 1 : 0); return 0; }
		if (action == "extended") { printf("%d\n", CpathParse::is_extended(path) ? 1 : 0); return 0; }
		if (action == "device") { printf("%d\n", CpathParse::is_device(path) ? 1 : 0); return 0; }
		if (action == "driverel") { printf("%d\n", CpathParse::is_drive_relative(path) ? 1 : 0); return 0; }
		if (action == "normcase") { printf("%s\n", CpathParse::win_normcase(path).c_str()); return 0; }
		if (action == "equal")
		{
			if (argc < 4) return 2;
			printf("%d\n", CpathParse::equal(path, argv[3]) ? 1 : 0);
			return 0;
		}
		if (action == "trim") { printf("%s\n", CpathParse::win_trim_trailing(path).c_str()); return 0; }
		if (action == "norm")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc > 3) { if (0 == strcmp(argv[3], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[3], "posix")) flavor = PathFlavor::posix; }
			printf("%s\n", CpathParse::normalize(path, flavor).c_str());
			return 0;
		}
		if (action == "join")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc < 4) return 2;
			if (argc > 4) { if (0 == strcmp(argv[4], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[4], "posix")) flavor = PathFlavor::posix; }
			printf("%s\n", CpathParse::join(path, argv[3], flavor).c_str());
			return 0;
		}
		if (action == "relpath")
		{
			PathFlavor flavor = PathFlavor::auto_detect;
			if (argc < 4) return 2;
			if (argc > 4) { if (0 == strcmp(argv[4], "windows")) flavor = PathFlavor::windows; else if (0 == strcmp(argv[4], "posix")) flavor = PathFlavor::posix; }
			printf("%s\n", CpathParse::relative(path, argv[3], flavor).c_str());
			return 0;
		}
		if (action == "sep")
		{
			char sep = (argc > 3 && argv[3][0] == '/') ? '/' : '\\';
			PathFlavor flavor = PathFlavor::auto_detect;

			if (argc > 4)
			{
				if (0 == strcmp(argv[4], "posix")) flavor = PathFlavor::posix;
				else if (0 == strcmp(argv[4], "windows")) flavor = PathFlavor::windows;
			}
			printf("%s\n", CpathParse::to_separator(path, sep, flavor).c_str());
			return 0;
		}
		{
			// Fallback: forward unknown actions to the real Cpath command object.
			std::vector<char *> args;
			Cpath p;
			int ret;

			args.push_back((char *)"path");
			for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
			if (p.deal_cmd((int)args.size(), &args[0]) != 0) return 1;
			ret = p.main_return_value;
			return ret < 0 ? 1 : ret;
		}
	}
}
