#ifndef KEYWORDS_H
#define KEYWORDS_H

#include "object/object.h"
#include "keywords_action.h"

#include <string>

namespace n_keyword {

	//Ckeywords: command object of the interpreter package.
	//Pipeline: source -> CcodeLexer -> CcodeParser -> Ckeyword_tree (Ckeyword_node + keyword objects)
	//          -> Ckeyword_exec (scope/context recursion) -> output/results.
	class Ckeywords : public Object
	{
	public:
		std::string s_source;
		std::string s_kdb;
		std::string s_lang;
		int trace;
		int nodes;
		int keyword_nodes;
		int parse_errors;
		long long steps;
		int gaps;
		std::string output;
	public:
		Ckeywords();
		~Ckeywords();
		int my_init(void *p = nullptr);
		int run_file(const char *path, const char *lang, const char *kdb, int trace);
		int run_cmd();
		int eval_cmd();
		int trace_cmd();
		int status_cmd();
		int help(void *p = nullptr);
		int deal_cmd(int argc, char *argv[]);
		int do_action(void *a = nullptr);
		std::string default_kdb(const std::string &lang);
		std::string detect_lang(const std::string &path);
		int write_temp(const std::string &text, std::string &path);
		size_t my_size() { return sizeof(Ckeywords); }
	};
}

using namespace n_keyword;

#endif
