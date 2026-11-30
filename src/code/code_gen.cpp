#include "code_gen.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

CcodeGen::CcodeGen()
{
	this->my_init();
}

CcodeGen::~CcodeGen()
{
}

int CcodeGen::my_init(void *p)
{
	this->name = "CcodeGen";
	this->alias = "code_gen";
	this->out_lines = 0;
	this->style = 0;
	return 0;
}

std::string CcodeGen::indent(int depth, bool py)
{
	std::string s;
	int i;

	for (i = 0; i < depth; ++i) s += py ? "    " : "\t";
	return s;
}

std::string CcodeGen::expr(CodeNode &n)
{
	if (0 != this->style) return this->expr_prec(n, 0);
	if (n.kind == "Binary" && n.kids.size() >= 2)
		return "(" + this->expr(n.kids[0]) + " " + n.value + " " + this->expr(n.kids[1]) + ")";
	if (n.kind == "Unary" && n.kids.size() >= 1)
		return "(" + n.value + this->expr(n.kids[0]) + ")";
	if (n.kind == "Number" || n.kind == "String" || n.kind == "Bool" || n.kind == "Ident")
		return n.value;
	if (n.kind == "Error") return "0";
	return n.value.empty() ? "0" : n.value;
}

std::string CcodeGen::expr_prec(CodeNode &n, int min_prec)
{
	int prec;
	int right;
	std::string out;

	if (n.kind == "Binary" && n.kids.size() >= 2)
	{
		prec = this->knowledge.precedence(n.value.c_str());
		if (prec <= 0) prec = 10;
		right = prec + 1;
		out = this->expr_prec(n.kids[0], prec) + " " + n.value + " " + this->expr_prec(n.kids[1], right);
		if (prec < min_prec) out = "(" + out + ")";
		return out;
	}
	if (n.kind == "Unary" && n.kids.size() >= 1)
	{
		out = n.value + this->expr_prec(n.kids[0], 14);
		if (14 < min_prec) out = "(" + out + ")";
		return out;
	}
	if (n.kind == "Number" || n.kind == "String" || n.kind == "Bool" || n.kind == "Ident")
		return n.value;
	if (n.kind == "Error") return "0";
	return n.value.empty() ? "0" : n.value;
}

void CcodeGen::emit_block(CodeNode &n, std::string &body, int depth, bool py)
{
	size_t i;

	if (n.kind == "Block")
	{
		for (i = 0; i < n.kids.size(); ++i) this->emit_stmt(n.kids[i], body, depth, py);
		if (n.kids.empty() && py) body += this->indent(depth, py) + "pass\n";
		return;
	}
	this->emit_stmt(n, body, depth, py);
}

void CcodeGen::emit_stmt(CodeNode &n, std::string &body, int depth, bool py)
{
	std::string ind = this->indent(depth, py);
	std::string type;
	std::string name;
	size_t pos;

	if (n.kind == "Program")
	{
		size_t i;
		for (i = 0; i < n.kids.size(); ++i) this->emit_stmt(n.kids[i], body, depth, py);
		return;
	}
	if (n.kind == "Empty") return;
	if (n.kind == "VarDecl")
	{
		pos = n.value.find(' ');
		type = n.value.substr(0, pos);
		name = (pos == std::string::npos) ? n.value : n.value.substr(pos + 1);
		if (py)
		{
			if (!n.kids.empty()) body += ind + name + " = " + this->expr(n.kids[0]) + "\n";
		}
		else
		{
			body += ind + type + " " + name;
			if (!n.kids.empty()) body += " = " + this->expr(n.kids[0]);
			body += ";\n";
		}
		return;
	}
	if (n.kind == "Assign")
	{
		if (!n.kids.empty())
		{
			body += ind + n.value + " = " + this->expr(n.kids[0]);
			body += py ? "\n" : ";\n";
		}
		return;
	}
	if (n.kind == "If" && n.kids.size() >= 2)
	{
		body += ind + "if " + (py ? "" : "(") + this->expr(n.kids[0]) + (py ? ":" : ")") + "\n";
		if (py)
		{
			this->emit_block(n.kids[1], body, depth + 1, py);
			if (n.kids.size() > 2)
			{
				body += ind + "else:\n";
				this->emit_block(n.kids[2], body, depth + 1, py);
			}
		}
		else
		{
			body += ind + "{\n";
			this->emit_block(n.kids[1], body, depth + 1, py);
			body += ind + "}";
			if (n.kids.size() > 2)
			{
				body += " else {\n";
				this->emit_block(n.kids[2], body, depth + 1, py);
				body += ind + "}";
			}
			body += "\n";
		}
		return;
	}
	if (n.kind == "While" && n.kids.size() >= 2)
	{
		body += ind + "while " + (py ? "" : "(") + this->expr(n.kids[0]) + (py ? ":" : ")") + "\n";
		if (py) this->emit_block(n.kids[1], body, depth + 1, py);
		else
		{
			body += ind + "{\n";
			this->emit_block(n.kids[1], body, depth + 1, py);
			body += ind + "}\n";
		}
		return;
	}
	if (n.kind == "Return")
	{
		body += ind + "return";
		if (!n.kids.empty()) body += " " + this->expr(n.kids[0]);
		body += py ? "\n" : ";\n";
		return;
	}
	if (n.kind == "ExprStmt" && !n.kids.empty())
	{
		body += ind + this->expr(n.kids[0]) + (py ? "\n" : ";\n");
		return;
	}
	if (n.kind == "Block")
	{
		if (py) this->emit_block(n, body, depth, py);
		else
		{
			body += ind + "{\n";
			this->emit_block(n, body, depth + 1, py);
			body += ind + "}\n";
		}
		return;
	}
	body += ind + (py ? "# unsupported node " : "// unsupported node ") + n.kind + "\n";
}

int CcodeGen::gen_file(char *path, char *target, char *out_path)
{
	CcodeLexer lex;
	std::vector<CodeToken> toks;
	std::string body;
	std::string text;
	std::string file;
	bool py;
	std::ofstream out;
	size_t i;

	if (nullptr == path || nullptr == target) return -1;
	py = (0 == strcmp(target, "py") || 0 == strcmp(target, "python"));
	if (!py && 0 != strcmp(target, "cpp") && 0 != strcmp(target, "c++"))
	{
		printf("Error:unsupported target:%s (cpp|py)\n", target);
		return -1;
	}
	if (0 != lex.knowledge.load((char *)this->s_term.c_str())) return -1;
	if (lex.scan(path, toks) < 0) return -1;
	this->knowledge = lex.knowledge;
	this->parser.parse_tokens(toks);
	for (i = 0; i < this->parser.root.kids.size(); ++i)
		this->emit_stmt(this->parser.root.kids[i], body, py ? 1 : 1, py);

	if (py)
	{
		text = "def main():\n";
		if (body.empty()) body = "    pass\n";
		text += body;
	}
	else
	{
		text = "int main()\n{\n";
		text += body;
		text += "}\n";
	}
	file = (nullptr != out_path && '\0' != out_path[0]) ? out_path : (py ? "code_gen.py" : "code_gen.cpp");
	out.open(file.c_str());
	if (!out.is_open())
	{
		printf("Error:can not create the output file:%s\n", file.c_str());
		return -1;
	}
	out << text;
	out.close();
	if (!out) return -1;
	this->out_text = text;
	this->out_lines = 1 + (int)std::count(text.begin(), text.end(), '\n');
	this->dump_stats(target, (char *)file.c_str());
	return 0;
}

int CcodeGen::dump_stats(char *target, char *out_path)
{
	printf("gen_target=%s gen_lines=%d parse_errors=%d out=%s\n",
		target ? target : "?", this->out_lines, this->parser.errors, out_path ? out_path : "?");
	return 0;
}

#ifndef CODE_GEN_TEST
#define CODE_GEN_TEST 0//1
#endif

#if CODE_GEN_TEST
int main(int argc, char *argv[])
{
	CcodeGen g;

	if (argc < 5) return -1;
	g.s_term = argv[1];
	return g.gen_file(argv[2], argv[3], argv[4]);
}
#endif
