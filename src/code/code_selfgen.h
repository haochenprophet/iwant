#ifndef CODE_SELFGEN_H
#define CODE_SELFGEN_H

#include "code_knowledge.h"
#include <string>
#include <vector>

namespace n_code_selfgen {

	//CcodeSelfGen: generate iwant-style Ccode_<word> classes from a word list,
	//then compile each generated class (B1 bootstrap step).
	class CcodeSelfGen : public Object
	{
	public:
		std::vector<std::string> words;
		std::string out_dir;
		int generated;
		int compiled;
	public:
		CcodeSelfGen();
		~CcodeSelfGen();
		int my_init(void *p = nullptr);
		int load_words(char *path);
		int gen_all(char *out_dir);
		int gen_one(const std::string &word);
		int compile_one(const std::string &word);
		int make_dir(const char *dir);
		int exists(const char *path);
		int run_stats();
		size_t my_size() { return sizeof(CcodeSelfGen); }
	};
}

using namespace n_code_selfgen;

#endif
