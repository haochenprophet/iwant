#ifndef CODE_IR_H
#define CODE_IR_H

#include "code_parser.h"
#include <string>
#include <vector>

namespace n_code_ir {

	//CcodeIR: AST -> normalized IR lines (target-language independent)
	class CcodeIR : public Object
	{
	public:
		CcodeKnowledge knowledge;
		CcodeParser parser;
		std::vector<std::string> lines;
	public:
		CcodeIR();
		~CcodeIR();
		int my_init(void *p = nullptr);
		int build_file(char *path);
		int dump();
		int count() { return (int)this->lines.size(); }
		size_t my_size() { return sizeof(CcodeIR); }
	private:
		void emit(CodeNode &n, int depth);
	};
}

using namespace n_code_ir;

#endif
