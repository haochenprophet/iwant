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
	if (n.kind == "Call" || n.kind == "Index") return this->expr_prec(n, 0);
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
	size_t i;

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
	if (n.kind == "Call")
	{
		out = n.value + "(";
		for (i = 0; i < n.kids.size(); ++i)
		{
			if (i) out += ", ";
			out += this->expr_prec(n.kids[i], 0);
		}
		out += ")";
		return out;
	}
	if (n.kind == "Index" && n.kids.size() >= 2)
		return this->expr_prec(n.kids[0], 16) + "[" + this->expr_prec(n.kids[1], 0) + "]";
	if (n.kind == "Number" || n.kind == "String" || n.kind == "Bool" || n.kind == "Ident")
		return n.value;
	if (n.kind == "Error") return "0";
	return n.value.empty() ? "0" : n.value;
}

void CcodeGen::emit_function(CodeNode &n, std::string &body, bool py)
{
	size_t i;
	size_t block_index = n.kids.size();
	std::string params;
	std::string type;
	std::string name;
	size_t pos;
	size_t k;

	for (i = 0; i < n.kids.size(); ++i)
	{
		if (n.kids[i].kind == "Block") { block_index = i; break; }
	}
	for (i = 0; i < block_index; ++i)
	{
		if (n.kids[i].kind != "Param") continue;
		if (!params.empty()) params += ", ";
		if (py)
		{
			pos = n.kids[i].value.find(' ');
			params += (pos == std::string::npos) ? n.kids[i].value : n.kids[i].value.substr(pos + 1);
		}
		else params += n.kids[i].value;
	}
	pos = n.value.find(' ');
	type = n.value.substr(0, pos);
	name = (pos == std::string::npos) ? n.value : n.value.substr(pos + 1);
	if (py)
	{
		body += "def " + name + "(" + params + "):\n";
		if (block_index < n.kids.size()) this->emit_block(n.kids[block_index], body, 1, py);
		else body += "    pass\n";
	}
	else
	{
		body += type + " " + name + "(" + params + ")\n{\n";
		if (block_index < n.kids.size()) this->emit_block(n.kids[block_index], body, 1, py);
		body += "}\n\n";
	}
	(void)k;
}

std::string CcodeGen::inline_stmt(CodeNode &n, bool py)
{
	std::string type;
	std::string name;
	size_t pos;

	if (n.kind == "Empty") return "";
	if (n.kind == "VarDecl")
	{
		pos = n.value.find(' ');
		type = n.value.substr(0, pos);
		name = (pos == std::string::npos) ? n.value : n.value.substr(pos + 1);
		if (py) return name + (n.kids.empty() ? "" : " = " + this->expr(n.kids[0]));
		return type + " " + name + (n.kids.empty() ? "" : " = " + this->expr(n.kids[0]));
	}
	if (n.kind == "Assign")
	{
		if (n.kids.size() >= 2) return this->expr(n.kids[0]) + " = " + this->expr(n.kids[1]);
		if (n.kids.size() == 1) return n.value + " = " + this->expr(n.kids[0]);
		return "";
	}
	if (n.kind == "ExprStmt" && !n.kids.empty()) return this->expr(n.kids[0]);
	return "";
}

int CcodeGen::contains_node(CodeNode &n, const char *kind)
{
	size_t i;

	if (0 == n.kind.compare(kind)) return 1;
	for (i = 0; i < n.kids.size(); ++i)
		if (this->contains_node(n.kids[i], kind)) return 1;
	return 0;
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
		if (!n.kids.empty() && n.kids[0].kind == "ArraySize")
		{
			std::string size_expr = n.kids[0].kids.empty() ? "0" : this->expr(n.kids[0].kids[0]);
			if (py) body += ind + name + " = [0] * (" + size_expr + ")\n";
			else body += ind + type + " " + name + "[" + size_expr + "];\n";
			return;
		}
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
		std::string lhs;
		std::string rhs;
		if (n.kids.size() >= 2) { lhs = this->expr(n.kids[0]); rhs = this->expr(n.kids[1]); }
		else if (n.kids.size() == 1) { lhs = n.value; rhs = this->expr(n.kids[0]); }
		else return;
		body += ind + lhs + " = " + rhs;
		body += py ? "\n" : ";\n";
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
	if (n.kind == "DoWhile" && n.kids.size() >= 2)
	{
		std::string cond = this->expr(n.kids[1]);
		if (py)
		{
			body += ind + "while True:\n";
			this->emit_block(n.kids[0], body, depth + 1, py);
			body += this->indent(depth + 1, py) + "if not " + cond + ":\n";
			body += this->indent(depth + 2, py) + "break\n";
		}
		else
		{
			body += ind + "do\n";
			body += ind + "{\n";
			this->emit_block(n.kids[0], body, depth + 1, py);
			body += ind + "}\n";
			body += ind + "while (" + cond + ");\n";
		}
		return;
	}
	if (n.kind == "ForIn" && n.kids.size() >= 2)
	{
		if (!py) return;
		body += ind + "for " + n.value + " in " + this->expr(n.kids[0]) + ":\n";
		this->emit_block(n.kids[1], body, depth + 1, py);
		return;
	}
	if (n.kind == "Pass")
	{
		body += ind + (py ? "pass\n" : ";\n");
		return;
	}
	if (n.kind == "Switch")
	{
		size_t ci;
		size_t start;
		if (py) return;
		body += ind + "switch (" + (n.kids.empty() ? "" : this->expr(n.kids[0])) + ")\n";
		body += ind + "{\n";
		for (ci = 1; ci < n.kids.size(); ++ci)
		{
			CodeNode &c = n.kids[ci];
			start = 1;
			if (c.kind == "Case")
				body += ind + "case " + (c.kids.empty() ? "" : this->expr(c.kids[0])) + ":\n";
			else if (c.kind == "Default")
			{
				body += ind + "default:\n";
				start = 0;
			}
			else continue;
			for (size_t k = start; k < c.kids.size(); ++k)
				this->emit_stmt(c.kids[k], body, depth + 1, py);
		}
		body += ind + "}\n";
		return;
	}
	if (n.kind == "For" && n.kids.size() >= 4)
	{
		std::string init_s = this->inline_stmt(n.kids[0], py);
		std::string cond_s = (n.kids[1].kind == "Empty") ? "" : this->expr(n.kids[1]);
		std::string step_s = this->inline_stmt(n.kids[2], py);
		if (py)
		{
			if (!init_s.empty()) body += ind + init_s + "\n";
			body += ind + "while " + (cond_s.empty() ? "True" : cond_s) + ":\n";
			this->emit_block(n.kids[3], body, depth + 1, py);
			if (!step_s.empty()) body += this->indent(depth + 1, py) + step_s + "\n";
		}
		else
		{
			body += ind + "for (" + init_s + "; " + cond_s + "; " + step_s + ")\n";
			body += ind + "{\n";
			this->emit_block(n.kids[3], body, depth + 1, py);
			body += ind + "}\n";
		}
		return;
	}
	if (n.kind == "Break" || n.kind == "Continue")
	{
		std::string kw = (n.kind == "Break") ? "break" : "continue";
		body += ind + kw + (py ? "\n" : ";\n");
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

int CcodeGen::gen_ast(CodeNode &root, char *target, std::string &text)
{
	bool py;
	std::string funcs;
	std::string main_body;
	size_t i;

	if (nullptr == target) return -1;
	py = (0 == strcmp(target, "py") || 0 == strcmp(target, "python"));
	if (!py && 0 != strcmp(target, "cpp") && 0 != strcmp(target, "c++"))
	{
		printf("Error:unsupported target:%s (cpp|py)\n", target);
		return -1;
	}
	for (i = 0; i < root.kids.size(); ++i)
	{
		if (root.kids[i].kind == "FunctionDecl")
			this->emit_function(root.kids[i], funcs, py);
		else
			this->emit_stmt(root.kids[i], main_body, 1, py);
	}
	if (py)
	{
		text = funcs + "def main():\n";
		text += main_body.empty() ? "    pass\n" : main_body;
	}
	else
	{
		text = funcs + "int main()\n{\n" + main_body + "}\n";
	}
	return 0;
}

int CcodeGen::gen_file(char *path, char *target, char *out_path)
{
	CcodeLexer lex;
	std::vector<CodeToken> toks;
	std::string body;
	std::string funcs;
	std::string main_body;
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
	this->parser.knowledge = lex.knowledge;
	if ((0 == this->knowledge.language.compare("py") || 0 == this->knowledge.language.compare("python")) && !py)
	{
		printf("Error:python source requires py target\n");
		return -1;
	}
	this->parser.parse_tokens(toks);
	if (py && this->contains_node(this->parser.root, "Switch"))
	{
		printf("Error:switch is not supported for py target\n");
		return -1;
	}
	for (i = 0; i < this->parser.root.kids.size(); ++i)
	{
		if (this->parser.root.kids[i].kind == "FunctionDecl")
			this->emit_function(this->parser.root.kids[i], funcs, py);
		else
			this->emit_stmt(this->parser.root.kids[i], main_body, 1, py);
	}

	if (py)
	{
		text = funcs;
		text += "def main():\n";
		if (main_body.empty()) main_body = "    pass\n";
		text += main_body;
	}
	else
	{
		text = funcs;
		text += "int main()\n{\n";
		text += main_body;
		text += "}\n";
	}
	body = main_body;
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
