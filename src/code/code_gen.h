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
		int style;//0=parenthesize all, 1=minimal parentheses
	public:
		CcodeGen();
		~CcodeGen();
		int my_init(void *p = nullptr);
		int gen_file(char *path, char *target, char *out_path);
		int gen_ast(CodeNode &root, char *target, std::string &text);
		int dump_stats(char *target, char *out_path);
		size_t my_size() { return sizeof(CcodeGen); }
	private:
		std::string expr(CodeNode &n);
		std::string expr_prec(CodeNode &n, int min_prec);
		void emit_function(CodeNode &n, std::string &body, bool py);
		std::string inline_stmt(CodeNode &n, bool py = false);
		int contains_node(CodeNode &n, const char *kind);
		std::string indent(int depth, bool py);
		void emit_stmt(CodeNode &n, std::string &body, int depth, bool py);
		void emit_block(CodeNode &n, std::string &body, int depth, bool py);
	};
}

using namespace n_code_gen;

#endif
