#include "code_ir.h"
#include <cstdio>

CcodeIR::CcodeIR()
{
	this->my_init();
}

CcodeIR::~CcodeIR()
{
}

int CcodeIR::my_init(void *p)
{
	this->name = "CcodeIR";
	this->alias = "code_ir";
	return 0;
}

static void ir_indent(std::string &s, int depth)
{
	int i;
	for (i = 0; i < depth; ++i) s += "  ";
}

void CcodeIR::emit(CodeNode &n, int depth)
{
	std::string line = "ir:";
	size_t i;

	if (n.kind == "Program")
	{
		for (i = 0; i < n.kids.size(); ++i) this->emit(n.kids[i], depth);
		return;
	}
	ir_indent(line, depth);
	if (n.kind == "VarDecl") line += "var " + n.value;
	else if (n.kind == "Assign") line += "assign " + n.value;
	else if (n.kind == "Binary") line += "binop " + n.value;
	else if (n.kind == "Unary") line += "unop " + n.value;
	else if (n.kind == "Number") line += "const number " + n.value;
	else if (n.kind == "String") line += "const string " + n.value;
	else if (n.kind == "Bool") line += "const bool " + n.value;
	else if (n.kind == "Ident") line += "ident " + n.value;
	else if (n.kind == "Block") line += "block";
	else if (n.kind == "If") line += "if";
	else if (n.kind == "While") line += "while";
	else if (n.kind == "DoWhile") line += "dowhile";
	else if (n.kind == "For") line += "for";
	else if (n.kind == "ForIn") line += "forin " + n.value;
	else if (n.kind == "Switch") line += "switch";
	else if (n.kind == "Case") line += "case " + n.value;
	else if (n.kind == "Default") line += "default";
	else if (n.kind == "Pass") line += "pass";
	else if (n.kind == "Return") line += "return";
	else if (n.kind == "Break") line += "break";
	else if (n.kind == "Continue") line += "continue";
	else if (n.kind == "ExprStmt") line += "exprstmt";
	else if (n.kind == "FunctionDecl") line += "func " + n.value;
	else if (n.kind == "Param") line += "param " + n.value;
	else if (n.kind == "Call") line += "call " + n.value;
	else if (n.kind == "Index") line += "index";
	else if (n.kind == "ArraySize") line += "arraysize";
	else if (n.kind == "Empty") line += "empty";
	else line += "error";
	this->lines.push_back(line);
	for (i = 0; i < n.kids.size(); ++i) this->emit(n.kids[i], depth + 1);
}

int CcodeIR::build_file(char *path)
{
	CcodeLexer lex;
	std::vector<CodeToken> toks;
	int n;

	if (0 != lex.knowledge.load((char *)this->s_term.c_str())) return -1;
	n = lex.scan(path, toks);
	if (n < 0) return -1;
	this->knowledge = lex.knowledge;
	this->parser.knowledge = lex.knowledge;
	this->parser.parse_tokens(toks);
	this->lines.clear();
	this->emit(this->parser.root, 0);
	return this->count();
}

int CcodeIR::dump()
{
	size_t i;

	for (i = 0; i < this->lines.size(); ++i) printf("%s\n", this->lines[i].c_str());
	printf("ir_nodes=%u parse_errors=%d\n", (unsigned int)this->lines.size(), this->parser.errors);
	return 0;
}

#ifndef CODE_IR_TEST
#define CODE_IR_TEST 0//1
#endif

#if CODE_IR_TEST
int main(int argc, char *argv[])
{
	CcodeIR ir;

	if (argc < 3) return -1;
	ir.s_term = argv[1];
	if (ir.build_file(argv[2]) < 0) return -1;
	ir.dump();
	return 0;
}
#endif
