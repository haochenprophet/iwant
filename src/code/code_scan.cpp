#include "code_scan.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

#if WINDOWS_OS
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#define CODE_SCAN_DEPTH_MAX 64

CcodeScan::CcodeScan()
{
	this->my_init();
}

CcodeScan::~CcodeScan()
{
}

int CcodeScan::my_init(void *p)
{
	this->name = "CcodeScan";
	this->alias = "code_scan";
	this->files = 0;
	this->tokens = 0;
	this->lines = 0;
	this->bytes = 0;
	this->parse_errors = 0;
	this->failed_files = 0;
	this->keywords = 0;
	this->identifiers = 0;
	this->numbers = 0;
	this->strings = 0;
	this->operators = 0;
	this->puncts = 0;
	this->comments = 0;
	this->token_errors = 0;
	return 0;
}

int CcodeScan::known_language(const char *lang)
{
	if (!lang) return 0;
	if (0 == strcmp(lang, "cpp") || 0 == strcmp(lang, "c") || 0 == strcmp(lang, "c++")) return 1;
	if (0 == strcmp(lang, "py") || 0 == strcmp(lang, "python")) return 1;
	return 0;
}

int CcodeScan::match_ext(const std::string &path)
{
	size_t dot = path.find_last_of('.');
	std::string ext;

	if (dot == std::string::npos) return 0;
	ext = path.substr(dot);
	if (this->language == "cpp" || this->language == "c" || this->language == "c++")
		return ext == ".cpp" || ext == ".h" || ext == ".hpp" || ext == ".c";
	if (this->language == "py" || this->language == "python") return ext == ".py";
	return 0;
}

int CcodeScan::scan_file(const std::string &path, std::ofstream *list)
{
	std::ifstream in(path.c_str(), std::ios::binary);
	std::vector<CodeToken> toks;
	long long file_bytes = 0;
	long long file_lines = 0;
	int errs;

	if (!in.is_open())
	{
		printf("scan-warning: can not open %s\n", path.c_str());
		++this->failed_files;
		return -1;
	}
	{
		char buf[4096];
		while (in.read(buf, sizeof(buf)) || in.gcount() > 0)
		{
			std::streamsize n = in.gcount();
			file_bytes += n;
			for (std::streamsize k = 0; k < n; ++k) if (buf[k] == '\n') ++file_lines;
		}
	}
	in.close();
	if (this->lexer.scan((char *)path.c_str(), toks) < 0)
	{
		++this->failed_files;
		return -1;
	}
	this->parser.parse_tokens(toks);
	errs = this->parser.errors;
	++this->files;
	this->tokens += (long long)toks.size();
	this->lines += file_lines;
	this->bytes += file_bytes;
	this->parse_errors += errs;
	{
		size_t ti;
		for (ti = 0; ti < toks.size(); ++ti)
		{
			switch (toks[ti].kind)
			{
			case code_keyword: ++this->keywords; break;
			case code_identifier: ++this->identifiers; break;
			case code_number: ++this->numbers; break;
			case code_string: ++this->strings; break;
			case code_operator: ++this->operators; break;
			case code_punct: ++this->puncts; break;
			case code_comment: ++this->comments; break;
			case code_error: ++this->token_errors; break;
			default: break;
			}
		}
	}
	if (list)
		(*list) << "file=" << path << " lines=" << file_lines << " bytes=" << file_bytes
			<< " tokens=" << toks.size() << " errors=" << errs << "\n";
	return 0;
}

int CcodeScan::walk(const std::string &dir, int depth, std::ofstream *list)
{
	if (depth > CODE_SCAN_DEPTH_MAX) return 0;
#if WINDOWS_OS
	{
		WIN32_FIND_DATAA data;
		HANDLE h;
		std::string pattern = dir + "\\*";

		h = FindFirstFileA(pattern.c_str(), &data);
		if (INVALID_HANDLE_VALUE == h)
		{
			printf("Error:can not open the directory:%s\n", dir.c_str());
			return -1;
		}
		do
		{
			std::string name = data.cFileName;
			std::string full;
			if (name == "." || name == "..") continue;
			full = dir + "\\" + name;
			if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
				if (this->walk(full, depth + 1, list) < 0) continue;
			}
			else if (this->match_ext(full))
			{
				this->scan_file(full, list);
			}
		} while (FindNextFileA(h, &data));
		FindClose(h);
	}
#else
	{
		DIR *d = opendir(dir.c_str());
		struct dirent *ent;

		if (!d)
		{
			printf("Error:can not open the directory:%s\n", dir.c_str());
			return -1;
		}
		while ((ent = readdir(d)))
		{
			std::string name = ent->d_name;
			std::string full;
			struct stat st;
			if (name == "." || name == "..") continue;
			full = dir + "/" + name;
			if (lstat(full.c_str(), &st) != 0) continue;
			if (S_ISDIR(st.st_mode))
			{
				if (this->walk(full, depth + 1, list) < 0) continue;
			}
			else if (S_ISREG(st.st_mode) && this->match_ext(full))
			{
				this->scan_file(full, list);
			}
		}
		closedir(d);
	}
#endif
	return 0;
}

int CcodeScan::scan_dir(char *dir, char *lang, char *list_out)
{
	std::ofstream list;
	const char *kdb = getenv("CODE_KDB");

	if (nullptr == dir || nullptr == lang) return -1;
	this->language = lang;
	if (!this->known_language(lang))
	{
		printf("Error:unsupported language:%s (cpp|py)\n", lang);
		return -1;
	}
	if (kdb && '\0' != kdb[0]) this->lexer.knowledge.load((char *)kdb);
	this->files = 0;
	this->tokens = 0;
	this->lines = 0;
	this->bytes = 0;
	this->parse_errors = 0;
	this->failed_files = 0;
	this->keywords = 0;
	this->identifiers = 0;
	this->numbers = 0;
	this->strings = 0;
	this->operators = 0;
	this->puncts = 0;
	this->comments = 0;
	this->token_errors = 0;
	if (nullptr != list_out && '\0' != list_out[0])
	{
		list.open(list_out);
		if (!list.is_open())
		{
			printf("Error:can not create the list file:%s\n", list_out);
			return -1;
		}
		this->list_path = list_out;
	}
	if (0 != this->walk(dir, 0, list.is_open() ? &list : nullptr))
	{
		if (list.is_open()) list.close();
		return -1;
	}
	if (list.is_open()) list.close();
	this->run_stats();
	return this->failed_files > 0 ? 1 : 0;
}

int CcodeScan::run_stats()
{
	printf("scan_language=%s scan_files=%d scan_tokens=%lld scan_lines=%lld scan_bytes=%lld "
		"scan_errors=%d scan_keywords=%lld scan_identifiers=%lld scan_numbers=%lld scan_strings=%lld "
		"scan_operators=%lld scan_puncts=%lld scan_comments=%lld scan_token_errors=%lld list=%s\n",
		this->language.c_str(), this->files, this->tokens, this->lines, this->bytes,
		this->parse_errors, this->keywords, this->identifiers, this->numbers, this->strings,
		this->operators, this->puncts, this->comments, this->token_errors,
		this->list_path.empty() ? "" : this->list_path.c_str());
	return 0;
}

#ifndef CODE_SCAN_TEST
#define CODE_SCAN_TEST 0//1
#endif

#if CODE_SCAN_TEST
int main(int argc, char *argv[])
{
	CcodeScan s;

	if (argc < 3) return -1;
	return s.scan_dir(argv[1], argv[2], nullptr);
}
#endif
