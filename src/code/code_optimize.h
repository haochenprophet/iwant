#ifndef CODE_OPTIMIZE_H
#define CODE_OPTIMIZE_H

#include "code_gen.h"
#include <map>
#include <set>
#include <string>

namespace n_code_optimize {

	//CcodeOptimize: rule-gated AST optimization pipeline (algebraic -> control -> dead code),
	//optionally limited to source lines [CODE_OPT_RANGE first:last].
	class CcodeOptimize : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeLexer lexer;
		CcodeParser parser;
		CcodeGen gen;
		int folded;
		int if_removed;
		int identities;
		int dead_removed;
		int nodes_before;
		int nodes_after;
		std::map<std::string, int> rule_counts;
		std::set<std::string> enabled_rules;
		int rules_explicit;
		int range_first;//P77 CODE_OPT_RANGE="first:last", 0 = range disabled
		int range_last;
		int range_skipped;//nodes left alone because CODE_OPT_RANGE is on and line<=0
	public:
		CcodeOptimize();
		~CcodeOptimize();
		int my_init(void *p = nullptr);
		int load_rules();
		int load_rules_file(const char *path);
		int rule_on(const char *code);
		bool in_range(const CodeNode &n);
		CodeNode pass_algebraic(CodeNode n);
		CodeNode pass_control(CodeNode n);
		CodeNode pass_dead(CodeNode n);
		CodeNode optimize(CodeNode n);
		int optimize_file(char *path);
		int run(char *path, char *target, char *out_path);
		int dump_stats();
		size_t my_size() { return sizeof(CcodeOptimize); }
	};
}

using namespace n_code_optimize;

#endif
