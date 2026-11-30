#ifndef CODE_ACTIONGEN_H
#define CODE_ACTIONGEN_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_code_actiongen {

	struct CodeActionSpec
	{
		std::string word;
		int bit;
		std::string help;
	};

	//CcodeActionGen: bootstrap B3 -- generate code_action_gen.h/.i + compile check from actions.kdb.
	class CcodeActionGen : public Object
	{
	public:
		std::vector<CodeActionSpec> actions;
		std::string out_dir;
		int generated;
	public:
		CcodeActionGen();
		~CcodeActionGen();
		int my_init(void *p = nullptr);
		int load_spec(char *path);
		int validate();
		int gen_all(char *dir);
		int gen_compat(char *dir);
		int gen_header(char *path);
		int gen_table(char *path);
		int gen_check(char *path);
		int compile_check(char *path);
		int make_dir(const char *dir);
		int exists(const char *path);
		int run_stats();
		size_t my_size() { return sizeof(CcodeActionGen); }
	};
}

using namespace n_code_actiongen;

#endif
