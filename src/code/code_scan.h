#ifndef CODE_SCAN_H
#define CODE_SCAN_H

#include "code_lexer.h"
#include "code_parser.h"
#include <fstream>
#include <string>

namespace n_code_scan {

	//CcodeScan: recursive directory scan + per-file lex/parse statistics.
	class CcodeScan : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		CcodeParser parser;
		std::string language;
		std::string list_path;
		int files;
		long long tokens;
		long long lines;
		long long bytes;
		long long keywords;
		long long identifiers;
		long long numbers;
		long long strings;
		long long operators;
		long long puncts;
		long long comments;
		long long token_errors;
		int parse_errors;
		int failed_files;
	public:
		CcodeScan();
		~CcodeScan();
		int my_init(void *p = nullptr);
		int scan_dir(char *dir, char *language, char *list_out);
		int known_language(const char *lang);
		int match_ext(const std::string &path);
		int walk(const std::string &dir, int depth, std::ofstream *list);
		int scan_file(const std::string &path, std::ofstream *list);
		int run_stats();
		size_t my_size() { return sizeof(CcodeScan); }
	};
}

using namespace n_code_scan;

#endif
