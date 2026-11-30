#ifndef CODE_OPTIMIZE_H
#define CODE_OPTIMIZE_H

#include "code_gen.h"
#include <map>
#include <set>
#include <string>

namespace n_code_optimize {

	//CcodeOptimize: rule-gated AST optimization pipeline (algebraic -> control -> dead code),
	//optionally limited to source lines (CLI --range=first:last wins over CODE_OPT_RANGE;
	//CLI --rules=a,b wins over CODE_OPT_RULES / CODE_OPT_RULE_FILE).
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
		int cli_rules;//P85 CLI --rules=... given, wins over CODE_OPT_RULES/CODE_OPT_RULE_FILE
		int cli_range_first;//P85 CLI --range=first:last, 0 = not given
		int cli_range_last;
		std::string cli_rules_text;//P85 raw --rules=... value (after '=')
		int range_first;//P77 CODE_OPT_RANGE="first:last", 0 = range disabled
		int range_last;
		int range_skipped;//nodes left alone because CODE_OPT_RANGE is on and line<=0
	public:
		CcodeOptimize();
		~CcodeOptimize();
		int my_init(void *p = nullptr);
		int load_rules();
		int load_rules_file(const char *path);
		int apply_cli_options(const char *option);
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
