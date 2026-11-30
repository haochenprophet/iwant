#ifndef CODE_OPTIMIZE_H
#define CODE_OPTIMIZE_H

#include "code_gen.h"
#include <map>
#include <string>

namespace n_code_optimize {

	//CcodeOptimize: AST-level optimizations (constant folding, if/while simplification, identity ops).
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
	public:
		CcodeOptimize();
		~CcodeOptimize();
		int my_init(void *p = nullptr);
		CodeNode optimize(CodeNode n);
		int optimize_file(char *path);
		int run(char *path, char *target, char *out_path);
		int dump_stats();
		size_t my_size() { return sizeof(CcodeOptimize); }
	};
}

using namespace n_code_optimize;

#endif
