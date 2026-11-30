#ifndef CODE_GEN_H
#define CODE_GEN_H

#include "code_parser.h"
#include <string>

namespace n_code_gen {

	//CcodeGen: AST -> target source (cpp / py) for the C-like subset.
	class CcodeGen : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeParser parser;
		std::string out_text;
		int out_lines;
	public:
		CcodeGen();
		~CcodeGen();
		int my_init(void *p = nullptr);
		int gen_file(char *path, char *target, char *out_path);
		int dump_stats(char *target, char *out_path);
		size_t my_size() { return sizeof(CcodeGen); }
	private:
		std::string expr(CodeNode &n);
		std::string indent(int depth, bool py);
		void emit_stmt(CodeNode &n, std::string &body, int depth, bool py);
		void emit_block(CodeNode &n, std::string &body, int depth, bool py);
	};
}

using namespace n_code_gen;

#endif
