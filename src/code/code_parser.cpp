#include "code_parser.h"
#include <cstdio>
#include <cstdlib>

CcodeParser::CcodeParser()
{
	this->my_init();
}

CcodeParser::~CcodeParser()
{
}

int CcodeParser::my_init(void *p)
{
	this->name = "CcodeParser";
	this->alias = "code_parser";
	this->pos = 0;
	this->errors = 0;
	this->cur_class.clear();
	this->seen_classes.clear();
	return 0;
}

const CodeToken *CcodeParser::peek()
{
	while (this->pos < this->tokens.size() && this->tokens[this->pos].kind == code_comment) ++this->pos;
	if (this->pos >= this->tokens.size()) return nullptr;
	return &this->tokens[this->pos];
}

int CcodeParser::accept_punct(const char *text)
{
	const CodeToken *t = this->peek();
	if (t && (t->kind == code_punct || t->kind == code_operator) && 0 == t->text.compare(text))
	{
		++this->pos;
		return 1;
	}
	return 0;
}

int CcodeParser::accept_word(const char *text)
{
	const CodeToken *t = this->peek();
	if (t && (t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare(text))
	{
		++this->pos;
		return 1;
	}
	return 0;
}

int CcodeParser::is_type_word(const char *text)
{
	return 0 == strcmp(text, "int") || 0 == strcmp(text, "char") || 0 == strcmp(text, "float") ||
		0 == strcmp(text, "double") || 0 == strcmp(text, "long") || 0 == strcmp(text, "short") ||
		0 == strcmp(text, "bool") || 0 == strcmp(text, "void");
}

//P97: custom class type name: an identifier whose first letter is uppercase, the
//enclosing class name, or a class name already recorded by parse_class. Calls
//without a preceding cur_class/seen_classes check are only made for identifiers.
int CcodeParser::is_custom_type_name(const std::string &text)
{
	if (text.empty()) return 0;
	if (text[0] >= 'A' && text[0] <= 'Z') return 1;
	if (!this->cur_class.empty() && 0 == text.compare(this->cur_class)) return 1;
	return this->seen_classes.count(text) > 0 ? 1 : 0;
}

//P97: consume a declaration type at the current token: a known type word or a
//custom class type, followed by any '*'/'&' pointer/reference markers. The
//resulting text keeps the markers ("int*", "Widget*&"). Returns 1 when a type
//was consumed, 0 when the current token cannot start a type (pos unchanged).
int CcodeParser::parse_decl_type(std::string &type)
{
	const CodeToken *t = this->peek();
	const CodeToken *p;

	if (!t || (t->kind != code_keyword && t->kind != code_identifier)) return 0;
	if (this->is_type_word(t->text.c_str())) type = t->text;
	else if (t->kind == code_identifier && this->is_custom_type_name(t->text)) type = t->text;
	else return 0;
	++this->pos;
	while (this->peek())
	{
		p = this->peek();
		if (p->kind != code_punct && p->kind != code_operator) break;
		if (0 != p->text.compare("*") && 0 != p->text.compare("&")) break;
		type += p->text;
		++this->pos;
	}
	return 1;
}

//P97: declaration start lookahead. A known type word always starts a declaration,
//so its existing diagnostics stay unchanged. A custom class type counts only when
//the whole "<type> [*&]* <name>" is followed by a declaration shape
//(';', '=', '(', ',', ')', '['), which keeps "A * b;" style expressions and plain
//identifier statements on the expression path. pos is restored before returning.
int CcodeParser::is_decl_start()
{
	const CodeToken *t = this->peek();
	const CodeToken *after;
	size_t save;
	std::string type;

	if (!t || (t->kind != code_keyword && t->kind != code_identifier)) return 0;
	if (this->is_type_word(t->text.c_str())) return 1;
	if (!this->is_custom_type_name(t->text)) return 0;
	save = this->pos;
	if (0 == this->parse_decl_type(type)) { this->pos = save; return 0; }
	if (!this->peek() || this->peek()->kind != code_identifier) { this->pos = save; return 0; }
	++this->pos;//name
	after = this->peek();
	this->pos = save;
	if (!after || (after->kind != code_punct && after->kind != code_operator)) return 0;
	return 0 == after->text.compare(";") || 0 == after->text.compare("=") ||
		0 == after->text.compare("(") || 0 == after->text.compare(",") ||
		0 == after->text.compare(")") || 0 == after->text.compare("[");
}

//P97: one function parameter "<type> [*&]* <name>" into p (Param, type keeps the
//pointer/reference markers). Returns 1 on success, 0 without consuming tokens when
//these tokens are not a parameter.
int CcodeParser::parse_param(CodeNode &p)
{
	const CodeToken *t = this->peek();
	const CodeToken *name;
	size_t save;
	std::string type;

	if (!t || (t->kind != code_keyword && t->kind != code_identifier)) return 0;
	if (!this->is_type_word(t->text.c_str()) &&
		!(t->kind == code_identifier && this->is_custom_type_name(t->text))) return 0;
	save = this->pos;
	p.kind = "Param";
	this->mark(p);
	if (0 == this->parse_decl_type(type)) { this->pos = save; return 0; }
	name = this->peek();
	if (!name || name->kind != code_identifier) { this->pos = save; return 0; }
	p.value = type + " " + name->text;
	++this->pos;
	if (this->accept_punct("=")) p.kids.push_back(this->parse_expression(0));//Round 082: default parameter value
	return 1;
}

//P97: declaration statement: "<type> [*&]* <name>" (VarDecl with optional array
//size/initializer) or "<type> [*&]* <name> (" (FunctionDecl). The node value keeps
//the pointer/reference markers in the type text.
CodeNode CcodeParser::parse_declaration()
{
	CodeNode n;
	std::string type;
	const CodeToken *name;
	const CodeToken *next;

	this->mark(n);
	while (this->peek() && (this->peek()->kind == code_keyword || this->peek()->kind == code_identifier) &&
		(0 == this->peek()->text.compare("virtual") || 0 == this->peek()->text.compare("static") ||
		 0 == this->peek()->text.compare("inline") || 0 == this->peek()->text.compare("explicit") ||
		 0 == this->peek()->text.compare("friend") || 0 == this->peek()->text.compare("extern")))
		++this->pos;
	if (0 == this->parse_decl_type(type)) { this->error("expected type"); n.kind = "Error"; return n; }
	name = this->peek();
	if (!name || name->kind != code_identifier)
	{
		this->error("expected variable name");
		n.kind = "Error";
		return n;
	}
	next = this->peek_n(1);
	if (next && next->kind == code_punct && 0 == next->text.compare("("))
	{
		n.kind = "FunctionDecl";
		n.value = type + " " + name->text;
		++this->pos;//name
		if (0 != this->parse_function(n, 0)) n.kind = "Error";
		return n;
	}
	n.kind = "VarDecl";
	n.value = type + " " + name->text;
	++this->pos;//name
	if (this->accept_punct("["))
	{
		CodeNode size;
		size.kind = "ArraySize";
		this->mark(size);
		size.kids.push_back(this->parse_expression(0));
		if (this->expect_punct("]", "expected ']' after array size") < 0) n.kind = "Error";
		n.kids.push_back(size);
		this->accept_punct(";");
		return n;
	}
	if (this->accept_punct("=")) n.kids.push_back(this->parse_expression(0));
	if (this->expect_punct(";", "expected ';' after declaration") < 0) n.kind = "Error";
	return n;
}

int CcodeParser::expect_punct(const char *text, const char *what)
{
	if (this->accept_punct(text)) return 0;
	this->error(what);
	return -1;
}

void CcodeParser::error(const char *msg)
{
	const CodeToken *t = this->peek();
	++this->errors;
	if (t) printf("error:%d:%d %s (near '%s')\n", t->line, t->col, msg, t->text.c_str());
	else printf("error:eof %s\n", msg);
}

//fill a node position from the current token; stays (0, 0) at end of input
void CcodeParser::mark(CodeNode &n)
{
	const CodeToken *t = this->peek();

	if (!t) return;
	n.line = t->line;
	n.col = t->col;
}

CodeNode CcodeParser::parse_statement()
{
	CodeNode n;
	const CodeToken *t = this->peek();

	if (!t) { n.kind = "Empty"; return n; }
	if (t->kind == code_punct && 0 == t->text.compare("{")) return this->parse_block();
	if (t->kind == code_punct && 0 == t->text.compare(";")) { this->pos++; n.kind = "Empty"; return n; }
	if (t->kind == code_identifier && this->peek_n(1) &&
		this->peek_n(1)->kind == code_punct && 0 == this->peek_n(1)->text.compare(":"))
	{
		n.kind = "Label";
		n.value = t->text;
		this->mark(n);
		this->pos += 2;
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("goto"))
	{
		n.kind = "Goto";
		this->mark(n);
		++this->pos;
		if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
		{
			n.value = this->peek()->text;
			++this->pos;
		}
		else
		{
			this->error("expected label after goto");
			n.kind = "Error";
		}
		this->expect_punct(";", "expected ';' after goto");
		return n;
	}
	//P79: class/struct/union declaration (keyword or identifier text, see parse_class)
	if ((t->kind == code_keyword || t->kind == code_identifier) &&
		(0 == t->text.compare("class") || 0 == t->text.compare("struct") || 0 == t->text.compare("union")))
		return this->parse_class();
	//P102: enum declaration "enum [class|struct] Name [: type] { ... };" (see parse_enum)
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("enum"))
		return this->parse_enum();
	//P103: typedef alias declaration "typedef <type> <name>;" (see parse_typedef)
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("typedef"))
		return this->parse_typedef();
	if (t->kind == code_keyword && 0 == t->text.compare("if"))
	{
		n.kind = "If";
		this->mark(n);
		this->pos++;
		if (this->expect_punct("(", "expected '(' after if") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		if (this->expect_punct(")", "expected ')' after if condition") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_statement());
		if (this->accept_word("else")) n.kids.push_back(this->parse_statement());
		return n;
	}
	if (t->kind == code_keyword && 0 == t->text.compare("while"))
	{
		n.kind = "While";
		this->mark(n);
		this->pos++;
		if (this->expect_punct("(", "expected '(' after while") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		if (this->expect_punct(")", "expected ')' after while condition") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_statement());
		return n;
	}
	if (t->kind == code_keyword && 0 == t->text.compare("for"))
	{
		n.kind = "For";
		this->mark(n);
		this->pos++;
		if (this->expect_punct("(", "expected '(' after for") < 0) { n.kind = "Error"; return n; }
		//init: declaration / assignment / empty, terminated by ';'
		if (this->accept_punct(";")) n.kids.push_back(CodeNode());
		else n.kids.push_back(this->parse_statement());
		//condition
		if (this->accept_punct(";")) n.kids.push_back(CodeNode());
		else
		{
			n.kids.push_back(this->parse_expression(0));
			if (this->expect_punct(";", "expected ';' after for condition") < 0) { n.kind = "Error"; return n; }
		}
		//step: assignment or expression
		if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")"))
			n.kids.push_back(CodeNode());
		else
		{
			CodeNode lhs = this->parse_expression(3);
			if (this->accept_punct("="))
			{
				CodeNode a;
				a.kind = "Assign";
				this->mark(a);
				a.kids.push_back(lhs);
				a.kids.push_back(this->parse_expression(0));
				n.kids.push_back(a);
			}
			else
			{
				CodeNode e;
				e.kind = "ExprStmt";
				this->mark(e);
				e.kids.push_back(lhs);
				n.kids.push_back(e);
			}
		}
		if (this->expect_punct(")", "expected ')' after for step") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_statement());
		return n;
	}
	if (t->kind == code_keyword && 0 == t->text.compare("do"))
	{
		n.kind = "DoWhile";
		this->mark(n);
		this->pos++;
		n.kids.push_back(this->parse_statement());
		if (!this->accept_word("while")) { this->error("expected 'while' after do body"); n.kind = "Error"; return n; }
		if (this->expect_punct("(", "expected '(' after do while") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		if (this->expect_punct(")", "expected ')' after do while condition") < 0) { n.kind = "Error"; return n; }
		if (this->expect_punct(";", "expected ';' after do while") < 0) n.kind = "Error";
		return n;
	}
	if (t->kind == code_keyword && 0 == t->text.compare("switch"))
	{
		n.kind = "Switch";
		this->mark(n);
		this->pos++;
		if (this->expect_punct("(", "expected '(' after switch") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		if (this->expect_punct(")", "expected ')' after switch condition") < 0) { n.kind = "Error"; return n; }
		if (this->expect_punct("{", "expected '{' after switch") < 0) { n.kind = "Error"; return n; }
		while (this->peek())
		{
			if (this->accept_punct("}")) return n;
			if (this->accept_word("case"))
			{
				CodeNode c;
				c.kind = "Case";
				this->mark(c);
				c.kids.push_back(this->parse_expression(0));
				if (this->expect_punct(":", "expected ':' after case") < 0) { n.kind = "Error"; return n; }
				while (this->peek())
				{
					const CodeToken *p = this->peek();
					if (p->kind == code_keyword && (0 == p->text.compare("case") || 0 == p->text.compare("default"))) break;
					if (p->kind == code_punct && 0 == p->text.compare("}")) break;
					c.kids.push_back(this->parse_statement());
				}
				n.kids.push_back(c);
				continue;
			}
			if (this->accept_word("default"))
			{
				CodeNode c;
				c.kind = "Default";
				this->mark(c);
				if (this->expect_punct(":", "expected ':' after default") < 0) { n.kind = "Error"; return n; }
				while (this->peek())
				{
					const CodeToken *p = this->peek();
					if (p->kind == code_keyword && (0 == p->text.compare("case") || 0 == p->text.compare("default"))) break;
					if (p->kind == code_punct && 0 == p->text.compare("}")) break;
					c.kids.push_back(this->parse_statement());
				}
				n.kids.push_back(c);
				continue;
			}
			this->error("expected case/default/}");
			++this->pos;
		}
		this->error("expected '}' after switch");
		n.kind = "Error";
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("try"))
	{
		n.kind = "Try";
		this->mark(n);
		this->pos++;
		n.kids.push_back(this->parse_block());
		while (this->peek() && this->peek()->text.compare("catch") == 0 &&
			(this->peek()->kind == code_keyword || this->peek()->kind == code_identifier))
		{
			CodeNode c;
			c.kind = "Catch";
			this->mark(c);
			this->pos++;
			if (this->accept_punct("("))
			{
				int depth = 1;
				while (this->peek() && depth > 0)
				{
					if (this->peek()->kind == code_punct && 0 == this->peek()->text.compare("(")) ++depth;
					if (this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")) --depth;
					++this->pos;
				}
			}
			c.kids.push_back(this->parse_block());
			n.kids.push_back(c);
		}
		if (this->peek() && this->peek()->text.compare("finally") == 0 &&
			(this->peek()->kind == code_keyword || this->peek()->kind == code_identifier))
		{
			CodeNode f;
			f.kind = "Finally";
			this->mark(f);
			++this->pos;
			f.kids.push_back(this->parse_block());
			n.kids.push_back(f);
		}
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("assert"))//Round 083: C-like assert
	{
		n.kind = "Assert";
		this->mark(n);
		++this->pos;
		if (this->accept_punct("("))
		{
			n.kids.push_back(this->parse_expression(0));
			this->expect_punct(")", "expected ')' after assert");
		}
		else n.kids.push_back(this->parse_expression(0));
		this->accept_punct(";");
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) &&
		(0 == t->text.compare("throw") || 0 == t->text.compare("raise")))//Round 076: raise shares the Throw node
	{
		n.kind = "Throw";
		this->mark(n);
		++this->pos;
		if (!this->accept_punct(";")) n.kids.push_back(this->parse_expression(0));
		this->accept_punct(";");
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("delete"))
	{
		n.kind = "Delete";
		this->mark(n);
		++this->pos;
		if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare("["))
		{
			if (this->accept_punct("[")) this->accept_punct("]");
		}
		if (!this->accept_punct(";")) n.kids.push_back(this->parse_expression(0));
		this->accept_punct(";");
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("foreach"))
	{
		n.kind = "ForEach";
		this->mark(n);
		++this->pos;
		if (this->expect_punct("(", "expected '(' after foreach") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		if (this->peek() && 0 == this->peek()->text.compare("as")) ++this->pos;
		if (this->accept_punct("$"))
		{
			if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
			{
				n.value = "$";
				n.value += this->peek()->text;
				++this->pos;
			}
		}
		else if (this->peek() && this->peek()->kind == code_identifier)
		{
			n.value = this->peek()->text;
			++this->pos;
		}
		if (this->expect_punct(")", "expected ')' after foreach clause") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_block());
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("function"))
	{
		//PHP function: name($a, $b) { ... } -> FunctionDecl/def so Cdef can register it.
		std::string fname;
		n.kind = "FunctionDecl";
		n.value = "def ";
		this->mark(n);
		++this->pos;
		if (this->peek() && this->peek()->kind == code_identifier)
		{
			fname = this->peek()->text;
			n.value += fname;
			n.value += " ";
			++this->pos;
		}
		else
		{
			this->error("expected PHP function name");
			n.kind = "Error";
			return n;
		}
		if (this->expect_punct("(", "expected '(' after function name") < 0) { n.kind = "Error"; return n; }
		while (this->peek() && !(this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")))
		{
			CodeNode p;
			p.kind = "Param";
			this->mark(p);
			if (this->accept_punct("$"))
			{
				if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
				{
					p.value = "$";
					p.value += this->peek()->text;
					++this->pos;
				}
				else
				{
					this->error("expected PHP parameter name");
					n.kind = "Error";
					return n;
				}
			}
			else if (this->peek() && this->peek()->kind == code_identifier)
			{
				p.value = this->peek()->text;
				++this->pos;
			}
			else
			{
				this->error("expected PHP parameter");
				n.kind = "Error";
				return n;
			}
			n.kids.push_back(p);
			if (!this->accept_punct(",")) break;
		}
		if (this->expect_punct(")", "expected ')' after PHP parameters") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_block());
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("echo"))
	{
		//PHP echo: model as print(expr); the interpreter reuses the print builtin.
		CodeNode call;
		n.kind = "ExprStmt";
		this->mark(n);
		++this->pos;
		call.kind = "Call";
		call.value = "print";
		this->mark(call);
		call.kids.push_back(this->parse_expression(0));
		n.kids.push_back(call);
		if (this->expect_punct(";", "expected ';' after echo") < 0) n.kind = "Error";
		return n;
	}
	if (t->kind == code_keyword && 0 == t->text.compare("return"))
	{
		n.kind = "Return";
		this->mark(n);
		this->pos++;
		if (!this->accept_punct(";")) n.kids.push_back(this->parse_expression(0));
		this->accept_punct(";");
		return n;
	}
	if (t->kind == code_keyword && (0 == t->text.compare("break") || 0 == t->text.compare("continue")))
	{
		n.kind = (0 == t->text.compare("break")) ? "Break" : "Continue";
		this->mark(n);
		this->pos++;
		if (this->expect_punct(";", "expected ';' after break/continue") < 0) n.kind = "Error";
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) &&
		(0 == t->text.compare("virtual") || 0 == t->text.compare("static") ||
		 0 == t->text.compare("inline") || 0 == t->text.compare("explicit") ||
		 0 == t->text.compare("extern")))
	{
		return this->parse_declaration();
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && this->is_decl_start())
	{
		return this->parse_declaration();
	}
	//lvalue assignment or expression statement: <expr> ( = <expr> ) ? ;
	{
		CodeNode lhs = this->parse_expression(3);//above assignment precedence (2)
		if (this->accept_punct("="))
		{
			n.kind = "Assign";
			this->mark(n);
			n.kids.push_back(lhs);
			n.kids.push_back(this->parse_expression(0));
			if (this->expect_punct(";", "expected ';' after assignment") < 0) n.kind = "Error";
			return n;
		}
		n.kind = "ExprStmt";
		this->mark(n);
		n.kids.push_back(lhs);
		if (this->expect_punct(";", "expected ';' after expression") < 0) n.kind = "Error";
		return n;
	}
}

//P79: C-like class/struct/union declaration. The optional base list is skipped;
//class members reuse the statement rules (member function -> FunctionDecl, data
//field -> VarDecl), nested class/struct/union recurse here, access labels
//(public:/private:/protected:) and stray ';' are skipped. Every loop turn must
//advance pos, otherwise the token is reported and skipped to avoid an endless loop.
CodeNode CcodeParser::parse_class()
{
	CodeNode n;
	const CodeToken *t = this->peek();
	std::string outer_class = this->cur_class;

	if (!t) { n.kind = "Empty"; return n; }
	n.kind = "ClassDecl";
	n.value = t->text;
	this->mark(n);
	++this->pos;
	//optional class name: "class Demo"
	this->cur_class.clear();
	if (this->peek() && this->peek()->kind == code_identifier)
	{
		n.value += " ";
		n.value += this->peek()->text;
		this->cur_class = this->peek()->text;//P83: ctor/dtor member detection context
		this->seen_classes.insert(this->cur_class);//P97: custom type declarations
		++this->pos;
	}
	//optional base list ": public Base, ...": record every base class, skip the rest
	if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":"))
	{
		std::vector<std::string> bases;
		size_t i;
		while (this->peek())
		{
			const CodeToken *p = this->peek();
			if (p->kind == code_punct && 0 == p->text.compare("{")) break;
			if (p->kind == code_identifier &&
				0 != p->text.compare("public") && 0 != p->text.compare("private") &&
				0 != p->text.compare("protected") && 0 != p->text.compare("virtual") &&
				0 != p->text.compare("final"))
			{
				bool duplicate = false;
				for (i = 0; i < bases.size(); ++i) if (bases[i] == p->text) { duplicate = true; break; }
				if (!duplicate) bases.push_back(p->text);
			}
			++this->pos;
		}
		for (i = 0; i < bases.size(); ++i)
		{
			CodeNode base;
			base.kind = "Base";
			base.value = bases[i];
			this->mark(base);
			n.kids.push_back(base);
		}
	}
	if (!this->accept_punct("{"))
	{
		this->error("expected '{' after class declaration");
		this->cur_class = outer_class;
		n.kind = "Error";
		return n;
	}
	while (this->peek())
	{
		const CodeToken *p = this->peek();
		size_t before = this->pos;

		if (p->kind == code_punct && 0 == p->text.compare("}")) break;
		if ((p->kind == code_keyword || p->kind == code_identifier) &&
			(0 == p->text.compare("class") || 0 == p->text.compare("struct") || 0 == p->text.compare("union")))
		{
			n.kids.push_back(this->parse_class());
		}
		else if ((p->kind == code_keyword || p->kind == code_identifier) &&
			(0 == p->text.compare("public") || 0 == p->text.compare("private") || 0 == p->text.compare("protected")))
		{
			//access label "public:" / "private:" / "protected:"
			++this->pos;
			if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":"))
				++this->pos;
			else this->error("expected ':' after access label");
		}
		else if (p->kind == code_punct && 0 == p->text.compare(";"))
		{
			++this->pos;//empty member declaration
		}
		else if (this->is_ctor_or_dtor())
		{
			//P83: constructor/destructor member declaration or definition
			n.kids.push_back(this->parse_ctor_dtor());
		}
		else
		{
			n.kids.push_back(this->parse_statement());
		}
		if (this->pos == before)//no progress: report then skip one token
		{
			this->error("unexpected token in class body");
			++this->pos;
		}
		if (this->errors > 20) break;
	}
	if (!this->accept_punct("}"))
	{
		this->error("expected '}' after class body");
		this->cur_class = outer_class;
		n.kind = "Error";
		return n;
	}
	this->accept_punct(";");
	this->cur_class = outer_class;
	return n;
}

//P102: C-like enum declaration "enum [class|struct] Name [: underlying] { items };" or
//the opaque C++11 form "enum Name : int;". The node is EnumDecl (value = enum name) and
//every body item becomes an EnumItem child (value = item name); an "= value" initializer
//is skipped. Reserved declaration words (class/struct/union/package/enum/namespace)
//inside the body are reported, never emitted as enum items.
CodeNode CcodeParser::parse_enum()
{
	CodeNode n;
	const CodeToken *t = this->peek();
	const CodeToken *name;

	if (!t) { n.kind = "Empty"; return n; }
	n.kind = "EnumDecl";
	this->mark(n);
	++this->pos;//enum
	//scoped enum marker: "enum class Name" / "enum struct Name"
	if (!this->accept_word("class")) this->accept_word("struct");
	name = this->peek();
	if (name && name->kind == code_identifier)
	{
		n.value = name->text;
		this->seen_classes.insert(name->text);//P102: an enum name is a custom type name
		++this->pos;
	}
	else if (!(name && name->kind == code_punct && 0 == name->text.compare("{")))
	{
		this->error("expected enum name");
		n.kind = "Error";
		return n;
	}
	//optional underlying type: skip ':' and the type tokens up to the body or ';'
	if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":"))
	{
		++this->pos;
		while (this->peek())
		{
			const CodeToken *p = this->peek();
			if (p->kind == code_punct && (0 == p->text.compare("{") || 0 == p->text.compare(";"))) break;
			++this->pos;
		}
	}
	//opaque enum declaration: "enum Name : int;"
	if (this->accept_punct(";")) return n;
	if (!this->accept_punct("{"))
	{
		this->error("expected '{' after enum declaration");
		n.kind = "Error";
		return n;
	}
	while (this->peek())
	{
		const CodeToken *p = this->peek();
		CodeNode item;

		if (p->kind == code_punct && 0 == p->text.compare("}")) break;
		if (p->kind == code_punct && (0 == p->text.compare(",") || 0 == p->text.compare(";")))
		{
			++this->pos;
			continue;
		}
		if (p->kind == code_identifier && 0 != p->text.compare("class") &&
			0 != p->text.compare("struct") && 0 != p->text.compare("union") &&
			0 != p->text.compare("package") && 0 != p->text.compare("enum") &&
			0 != p->text.compare("namespace"))
		{
			item.kind = "EnumItem";
			item.value = p->text;
			this->mark(item);
			++this->pos;
			//skip an optional "= <expr>" initializer up to the next ',' or '}'
			while (this->peek())
			{
				const CodeToken *q = this->peek();
				if (q->kind == code_punct && (0 == q->text.compare(",") || 0 == q->text.compare("}"))) break;
				++this->pos;
			}
			n.kids.push_back(item);
			continue;
		}
		this->error("unexpected token in enum body");
		++this->pos;
	}
	if (!this->accept_punct("}"))
	{
		this->error("expected '}' after enum body");
		n.kind = "Error";
		return n;
	}
	this->accept_punct(";");
	return n;
}

//P103: C++ typedef alias declaration. Two shapes are accepted:
//  "typedef <type> <name>;" - <type> may be multi word ("unsigned long") or carry
//  '*'/'&' markers; the alias is the last identifier before the ';'.
//  "typedef struct|class|union|enum [Tag] { ... } <name>;" - the balanced body is
//  skipped and the alias is the identifier after the closing '}'.
//The node is TypedefDecl (value = alias name) and the alias is recorded in
//seen_classes so a later "MyInt a;" parses as a declaration.
CodeNode CcodeParser::parse_typedef()
{
	CodeNode n;
	std::vector<CodeToken> head;
	std::vector<CodeToken> tail;
	const CodeToken *p;
	std::string alias;
	size_t i;
	int depth = 0;
	int saw_body = 0;
	int got_semicolon = 0;

	this->mark(n);
	n.kind = "TypedefDecl";
	++this->pos;//typedef
	for (;;)
	{
		p = this->peek();
		if (!p) break;
		if (0 == saw_body && p->kind == code_punct && 0 == p->text.compare("{"))
		{
			//balanced struct/enum body: "typedef struct { ... } Name;"
			saw_body = 1;
			depth = 0;
			while (this->peek())
			{
				const CodeToken *q = this->peek();

				if (q->kind == code_punct && 0 == q->text.compare("{")) ++depth;
				else if (q->kind == code_punct && 0 == q->text.compare("}")) --depth;
				++this->pos;
				if (0 == depth) break;
			}
			if (depth != 0)
			{
				this->error("expected '}' in typedef body");
				n.kind = "Error";
				return n;
			}
			continue;
		}
		if (p->kind == code_punct && 0 == p->text.compare(";"))
		{
			++this->pos;
			got_semicolon = 1;
			break;
		}
		if (saw_body) tail.push_back(*p);
		else head.push_back(*p);
		++this->pos;
	}
	if (!got_semicolon)
	{
		this->error("expected ';' after typedef");
		n.kind = "Error";
		return n;
	}
	//alias: the last identifier of the declarators (after the body when present)
	if (!tail.empty())
	{
		for (i = 0; i < tail.size(); ++i)
			if (tail[i].kind == code_identifier) alias = tail[i].text;
	}
	if (alias.empty())
	{
		for (i = 0; i < head.size(); ++i)
			if (head[i].kind == code_identifier) alias = head[i].text;
	}
	if (alias.empty())
	{
		this->error("expected typedef name");
		n.kind = "Error";
		return n;
	}
	n.value = alias;
	this->seen_classes.insert(alias);//P103: alias usable as a custom declaration type
	return n;
}

//P83: lookahead over the token stream that, like peek(), steps over comment
//tokens: n = 0 is the token peek() returns, n = 1 the one after it.
const CodeToken *CcodeParser::peek_n(size_t n)
{
	size_t i = this->pos;

	while (i < this->tokens.size())
	{
		if (this->tokens[i].kind == code_comment) { ++i; continue; }
		if (n == 0) return &this->tokens[i];
		--n;
		++i;
	}
	return nullptr;
}

//P83: inside a class body "~ <class> (" starts a destructor and "<class> ("
//a constructor; the names must match the enclosing class. '~' is matched by
//text because the lexer may report it as operator or punct.
int CcodeParser::is_ctor_or_dtor()
{
	const CodeToken *t0 = this->peek();
	const CodeToken *t1;
	const CodeToken *t2;

	if (this->cur_class.empty() || !t0) return 0;
	if ((t0->kind == code_operator || t0->kind == code_punct) && 0 == t0->text.compare("~"))
	{
		t1 = this->peek_n(1);
		t2 = this->peek_n(2);
		return t1 && (t1->kind == code_identifier || t1->kind == code_keyword) &&
			0 == t1->text.compare(this->cur_class) &&
			t2 && t2->kind == code_punct && 0 == t2->text.compare("(");
	}
	if ((t0->kind == code_identifier || t0->kind == code_keyword) && 0 == t0->text.compare(this->cur_class))
	{
		t1 = this->peek_n(1);
		return t1 && t1->kind == code_punct && 0 == t1->text.compare("(");
	}
	return 0;
}

//P83: constructor/destructor member: kind Constructor/Destructor, value = class
//name ("~Class" for the destructor). Parameters and an optional body are parsed
//by parse_function() like any other function.
CodeNode CcodeParser::parse_ctor_dtor()
{
	CodeNode n;
	const CodeToken *t = this->peek();
	int is_dtor = 0;

	if (t && (t->kind == code_operator || t->kind == code_punct) && 0 == t->text.compare("~")) is_dtor = 1;
	this->mark(n);
	n.kind = is_dtor ? "Destructor" : "Constructor";
	if (is_dtor)
	{
		n.value = "~";
		n.value += this->cur_class;
	}
	else n.value = this->cur_class;
	if (is_dtor) ++this->pos;//'~'
	if (this->peek()) ++this->pos;//class name (comment tokens are skipped by peek)
	if (0 != this->parse_function(n, 1)) { n.kind = "Error"; return n; }
	return n;
}

CodeNode CcodeParser::parse_block()
{
	CodeNode n;
	n.kind = "Block";
	this->mark(n);
	if (!this->accept_punct("{")) { this->error("expected '{'"); n.kind = "Error"; return n; }
	while (this->peek() && !(this->peek()->kind == code_punct && 0 == this->peek()->text.compare("}")))
	{
		n.kids.push_back(this->parse_statement());
		if (this->errors > 20) break;
	}
	if (!this->accept_punct("}")) this->error("expected '}'");
	return n;
}

int CcodeParser::precedence_of(const std::string &op)
{
	int p = this->knowledge.precedence(op.c_str());
	if (p > 0) return p;
	if (op == "||") return 3;
	if (op == "&&") return 4;
	if (op == "==" || op == "!=") return 8;
	if (op == "<" || op == ">" || op == "<=" || op == ">=") return 9;
	if (op == "+" || op == "-") return 12;
	if (op == "*" || op == "/" || op == "%") return 13;
	if (op == "=") return 2;
	return 0;
}

int CcodeParser::is_right_assoc(const std::string &op)
{
	(void)op;
	return 0;
}

CodeNode CcodeParser::parse_postfix(CodeNode base)
{
	CodeNode n;

	for (;;)
	{
		if (this->accept_punct("("))
		{
			n.kind = "Call";
			n.value = base.value;
			this->mark(n);
			if (base.kind == "Member") n.kids.push_back(base);//method call keeps its object
			if (!this->accept_punct(")"))
			{
				for (;;)
				{
					n.kids.push_back(this->parse_expression(0));
					if (!this->accept_punct(",")) break;
					//allow trailing comma: f(1, 2,)
					if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")) break;
				}
				if (this->expect_punct(")", "expected ')' after call arguments") < 0) n.kind = "Error";
			}
			base = n;
			n = CodeNode();
			continue;
		}
		if (this->accept_punct("["))
		{
			n.kind = "Index";
			this->mark(n);
			n.kids.push_back(base);
			n.kids.push_back(this->parse_expression(0));
			if (this->expect_punct("]", "expected ']' after index") < 0) n.kind = "Error";
			base = n;
			n = CodeNode();
			continue;
		}
		{
			const CodeToken *p = this->peek();
			if (p && (p->kind == code_punct || p->kind == code_operator) &&
				(0 == p->text.compare(".") || 0 == p->text.compare("->")))
			{
				CodeNode member;
				++this->pos;
				member.kind = "Member";
				this->mark(member);
				member.kids.push_back(base);
				if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
				{
					member.value = this->peek()->text;
					++this->pos;
				}
				else
				{
					this->error("expected member name after . or ->");
					member.kind = "Error";
				}
				base = member;
				continue;
			}
		}
		break;
	}
	return base;
}

int CcodeParser::parse_function(CodeNode &n, int is_ctor)
{
	if (!this->accept_punct("(")) { this->error("expected '(' in function"); return -1; }
	if (!this->accept_punct(")"))
	{
		for (;;)
		{
			CodeNode p;
			//P97: parameter type may be a known type or a custom class type and
			//may carry '*'/'&' markers ("int* a", "Widget* b"); the value keeps them.
			if (0 == this->parse_param(p))
			{
				this->error("expected parameter type/name");
				return -1;
			}
			n.kids.push_back(p);
			if (this->accept_punct(",")) continue;
			break;
		}
		if (this->expect_punct(")", "expected ')' after parameters") < 0) return -1;
	}
	//P83: constructor initializer list ": a(1), b(2)": skip the tokens between
	//the parameter ')' and the body '{' or the terminating ';' (member
	//initializers are not modeled in the AST).
	if (is_ctor && this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":"))
	{
		while (this->peek())
		{
			const CodeToken *p = this->peek();
			if (p->kind == code_punct &&
				(0 == p->text.compare("{") || 0 == p->text.compare(";") || 0 == p->text.compare("}"))) break;
			++this->pos;
		}
	}
	//P83: declaration-only function/member prototype has no Block child;
	//definitions keep parsing the body exactly as before.
	if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(";"))
	{
		++this->pos;
		return 0;
	}
	n.kids.push_back(this->parse_block());
	return 0;
}

CodeNode CcodeParser::parse_primary()
{
	CodeNode n;
	const CodeToken *t = this->peek();

	if (!t)
	{
		this->error("unexpected end of file in expression");
		n.kind = "Error";
		return n;
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("array"))
	{
		n.kind = "Array";
		this->mark(n);
		++this->pos;
		if (this->accept_punct("("))
		{
			if (!this->accept_punct(")"))
			{
				for (;;)
				{
					n.kids.push_back(this->parse_expression(0));
					if (!this->accept_punct(",")) break;
					if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")) break;
				}
				if (this->expect_punct(")", "expected ')' after array") < 0) n.kind = "Error";
			}
		}
		return n;
	}
	if (t->kind == code_punct && 0 == t->text.compare("$"))
	{
		//PHP variable: '$' identifier -> one Ident token/name "$name".
		const CodeToken *id;
		this->mark(n);
		++this->pos;
		id = this->peek();
		if (!id || id->kind != code_identifier)
		{
			this->error("expected variable name after '$'");
			n.kind = "Error";
			return n;
		}
		n.kind = "Ident";
		n.value = "$";
		n.value += id->text;
		++this->pos;
		return this->parse_postfix(n);
	}
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("new"))
	{
		n.kind = "New";
		this->mark(n);
		++this->pos;
		if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
		{
			n.value = this->peek()->text;
			++this->pos;
		}
		if (this->accept_punct("("))
		{
			if (!this->accept_punct(")"))
			{
				for (;;)
				{
					n.kids.push_back(this->parse_expression(0));
					if (!this->accept_punct(",")) break;
				}
				if (this->expect_punct(")", "expected ')' after new arguments") < 0) n.kind = "Error";
			}
		}
		return n;
	}
	if (t->kind == code_operator && 0 == t->text.compare("not"))
	{
		//Python: "not" binds weaker than comparisons, stronger than and/or
		n.kind = "Unary";
		n.value = t->text;
		this->mark(n);
		this->pos++;
		n.kids.push_back(this->parse_expression(6));
		return n;
	}
	if (t->kind == code_operator && (0 == t->text.compare("-") || 0 == t->text.compare("!") || 0 == t->text.compare("~") || 0 == t->text.compare("+") ||
		0 == t->text.compare("*") || 0 == t->text.compare("&")))
	{
		n.kind = "Unary";
		n.value = t->text;
		this->mark(n);
		this->pos++;
		n.kids.push_back(this->parse_primary());
		return n;
	}
	if (t->kind == code_punct && 0 == t->text.compare("("))
	{
		this->pos++;
		n = this->parse_expression(0);
		if (this->expect_punct(")", "expected ')'") < 0) n.kind = "Error";
		return n;
	}
	if (t->kind == code_number) { n.kind = "Number"; n.value = t->text; this->mark(n); this->pos++; return n; }
	if (t->kind == code_string) { n.kind = "String"; n.value = t->text; this->mark(n); this->pos++; return n; }
	if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("lambda"))
	{
		n.kind = "Lambda";
		this->mark(n);
		++this->pos;
		while (this->peek() && !(this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":")))
		{
			if (this->peek()->kind == code_identifier)
			{
				CodeNode p;
				p.kind = "Param";
				p.value = this->peek()->text;
				this->mark(p);
				n.kids.push_back(p);
			}
			++this->pos;
		}
		if (this->expect_punct(":", "expected ':' after lambda parameters") < 0) { n.kind = "Error"; return n; }
		n.kids.push_back(this->parse_expression(0));
		return n;
	}
	if (t->kind == code_identifier)
	{
		n.kind = "Ident";
		n.value = t->text;
		this->mark(n);
		this->pos++;
		return this->parse_postfix(n);
	}
	if (t->kind == code_keyword && (0 == t->text.compare("true") || 0 == t->text.compare("false")))
	{
		n.kind = "Bool";
		n.value = t->text;
		this->mark(n);
		this->pos++;
		return n;
	}
	this->error("expected expression");
	n.kind = "Error";
	return n;
}

CodeNode CcodeParser::parse_expression(int min_prec)
{
	CodeNode lhs = this->parse_primary();

	for (;;)
	{
		const CodeToken *t = this->peek();
		int prec;
		int right;
		CodeNode n;
		if (!t) break;
		if ((t->kind == code_keyword || t->kind == code_identifier) && 0 == t->text.compare("instanceof"))
		{
			CodeNode type;
			int prec = 6;
			if (prec < min_prec) break;
			n.kind = "Binary";
			n.value = "instanceof";
			this->mark(n);
			++this->pos;
			if (this->peek() && (this->peek()->kind == code_identifier || this->peek()->kind == code_keyword))
			{
				type.kind = "String";
				type.value = "\"";
				type.value += this->peek()->text;
				type.value += "\"";
				this->mark(type);
				++this->pos;
			}
			else
			{
				this->error("expected type after instanceof");
				type.kind = "Error";
			}
			n.kids.push_back(lhs);
			n.kids.push_back(type);
			lhs = n;
			continue;
		}
		if (t->kind != code_operator && t->kind != code_punct) break;
		prec = this->precedence_of(t->text);
		if (prec < min_prec || prec == 0) break;
		right = this->is_right_assoc(t->text) ? prec : prec + 1;
		n.kind = "Binary";
		n.value = t->text;
		this->mark(n);
		this->pos++;
		n.kids.push_back(lhs);
		n.kids.push_back(this->parse_expression(right));
		lhs = n;
	}
	return lhs;
}

int CcodeParser::parse_tokens(std::vector<CodeToken> &toks)
{
	this->tokens = toks;
	this->pos = 0;
	this->errors = 0;
	this->cur_class.clear();//P83: no enclosing class at the start of a parse
	this->seen_classes.clear();//P97: class names are per parse
	if (0 == this->knowledge.language.compare("py") || 0 == this->knowledge.language.compare("python"))
		return this->parse_python();
	this->root.kind = "Program";
	this->root.kids.clear();
	this->mark(this->root);
	while (this->peek())
	{
		this->root.kids.push_back(this->parse_statement());
		if (this->errors > 20) break;
	}
	return this->errors;
}

//--------------- python indentation grammar ----------------
void CcodeParser::skip_python_noise()
{
	while (this->pos < this->tokens.size() &&
		(this->tokens[this->pos].kind == code_comment || this->tokens[this->pos].kind == code_newline))
		++this->pos;
}

void CcodeParser::skip_python_comments()
{
	while (this->pos < this->tokens.size() && this->tokens[this->pos].kind == code_comment) ++this->pos;
}

int CcodeParser::accept_python_word(const char *text)
{
	this->skip_python_comments();
	if (this->pos < this->tokens.size() &&
		(this->tokens[this->pos].kind == code_keyword || this->tokens[this->pos].kind == code_operator) &&
		0 == this->tokens[this->pos].text.compare(text))
	{
		++this->pos;
		return 1;
	}
	return 0;
}

int CcodeParser::expect_python_newline()
{
	this->skip_python_comments();
	if (this->pos < this->tokens.size() && this->tokens[this->pos].kind == code_newline)
	{
		++this->pos;
		return 0;
	}
	this->error("expected NEWLINE");
	return -1;
}

int CcodeParser::expect_python_indent()
{
	this->skip_python_comments();
	if (this->pos < this->tokens.size() && this->tokens[this->pos].kind == code_indent)
	{
		++this->pos;
		return 0;
	}
	this->error("expected INDENT");
	return -1;
}

int CcodeParser::expect_python_dedent()
{
	this->skip_python_comments();
	if (this->pos < this->tokens.size() && this->tokens[this->pos].kind == code_dedent)
	{
		++this->pos;
		return 0;
	}
	this->error("expected DEDENT");
	return -1;
}

CodeNode CcodeParser::parse_python_suite()
{
	CodeNode block;
	CodeNode fail;

	block.kind = "Block";
	this->mark(block);
	this->skip_python_comments();
	//inline suite: ':' simple_stmt NEWLINE
	if (this->peek() && this->peek()->kind != code_newline && this->peek()->kind != code_indent)
	{
		block.kids.push_back(this->parse_python_statement());
		return block;
	}
	if (this->expect_python_newline() < 0) { fail.kind = "Error"; return fail; }
	if (this->expect_python_indent() < 0) { fail.kind = "Error"; return fail; }
	for (;;)
	{
		this->skip_python_noise();
		if (!this->peek()) break;
		if (this->peek()->kind == code_dedent) { ++this->pos; return block; }
		block.kids.push_back(this->parse_python_statement());
		if (this->errors > 20) break;
	}
	this->error("expected DEDENT");
	return block;
}

CodeNode CcodeParser::parse_python_def()
{
	CodeNode n;
	CodeNode fail;

	n.kind = "FunctionDecl";
	this->mark(n);
	++this->pos;//def
	this->skip_python_noise();
	if (!this->peek() || this->peek()->kind != code_identifier) { this->error("expected function name"); fail.kind = "Error"; return fail; }
	n.value = "def " + this->peek()->text;
	++this->pos;
	if (this->expect_punct("(", "expected '(' after function name") < 0) { fail.kind = "Error"; return fail; }
	for (;;)
	{
		this->skip_python_noise();
		if (!this->peek()) { fail.kind = "Error"; return fail; }
		if (this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")) { ++this->pos; break; }
		if (this->peek()->kind != code_identifier) { this->error("expected parameter name"); fail.kind = "Error"; return fail; }
		{
			CodeNode p;
			p.kind = "Param";
			p.value = this->peek()->text;
			this->mark(p);
			n.kids.push_back(p);
		}
		++this->pos;
		this->skip_python_noise();
		if (this->peek() && this->peek()->kind == code_punct && 0 == this->peek()->text.compare(",")) { ++this->pos; continue; }
	}
	if (this->expect_punct(":", "expected ':' after def parameters") < 0) { fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_python_suite());
	return n;
}

CodeNode CcodeParser::parse_python_if_tail()
{
	CodeNode n;
	CodeNode fail;

	n.kind = "If";
	this->mark(n);
	n.kids.push_back(this->parse_expression(0));
	if (this->expect_punct(":", "expected ':' after elif condition") < 0) { fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_python_suite());
	if (this->accept_python_word("elif")) n.kids.push_back(this->parse_python_if_tail());
	else if (this->accept_python_word("else"))
	{
		if (this->expect_punct(":", "expected ':' after else") < 0) { fail.kind = "Error"; return fail; }
		n.kids.push_back(this->parse_python_suite());
	}
	return n;
}

CodeNode CcodeParser::parse_python_if()
{
	CodeNode n;
	CodeNode fail;

	n.kind = "If";
	this->mark(n);
	++this->pos;//if
	n.kids.push_back(this->parse_expression(0));
	if (this->expect_punct(":", "expected ':' after if condition") < 0) { fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_python_suite());
	if (this->accept_python_word("elif")) n.kids.push_back(this->parse_python_if_tail());
	else if (this->accept_python_word("else"))
	{
		if (this->expect_punct(":", "expected ':' after else") < 0) { fail.kind = "Error"; return fail; }
		n.kids.push_back(this->parse_python_suite());
	}
	return n;
}

CodeNode CcodeParser::parse_python_while()
{
	CodeNode n;
	CodeNode fail;

	n.kind = "While";
	this->mark(n);
	++this->pos;//while
	n.kids.push_back(this->parse_expression(0));
	if (this->expect_punct(":", "expected ':' after while condition") < 0) { fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_python_suite());
	return n;
}

CodeNode CcodeParser::parse_python_for()
{
	CodeNode n;
	CodeNode fail;

	n.kind = "ForIn";
	this->mark(n);
	++this->pos;//for
	this->skip_python_noise();
	if (!this->peek() || this->peek()->kind != code_identifier) { this->error("expected loop variable"); fail.kind = "Error"; return fail; }
	n.value = this->peek()->text;
	++this->pos;
	if (!this->accept_python_word("in")) { this->error("expected 'in'"); fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_expression(0));
	if (this->expect_punct(":", "expected ':' after for clause") < 0) { fail.kind = "Error"; return fail; }
	n.kids.push_back(this->parse_python_suite());
	return n;
}

CodeNode CcodeParser::parse_python_return()
{
	CodeNode n;

	n.kind = "Return";
	this->mark(n);
	++this->pos;//return
	this->skip_python_noise();
	if (this->peek() && this->peek()->kind != code_newline) n.kids.push_back(this->parse_expression(0));
	this->expect_python_newline();
	return n;
}

CodeNode CcodeParser::parse_python_try()
{
	CodeNode n;

	n.kind = "Try";
	this->mark(n);
	++this->pos;//try
	if (this->expect_punct(":", "expected ':' after try") < 0) { n.kind = "Error"; return n; }
	n.kids.push_back(this->parse_python_suite());
	while (this->accept_python_word("except"))
	{
		CodeNode c;
		c.kind = "Catch";
		this->mark(c);
		this->skip_python_noise();
		while (this->peek() && !(this->peek()->kind == code_punct && 0 == this->peek()->text.compare(":")))
		{
			c.value += this->peek()->text;
			c.value += " ";
			++this->pos;
		}
		if (this->expect_punct(":", "expected ':' after except") < 0) { n.kind = "Error"; return n; }
		c.kids.push_back(this->parse_python_suite());
		n.kids.push_back(c);
	}
	if (this->accept_python_word("else"))
	{
		CodeNode e;
		e.kind = "Else";
		this->mark(e);
		if (this->expect_punct(":", "expected ':' after except-else") < 0) { n.kind = "Error"; return n; }
		e.kids.push_back(this->parse_python_suite());
		n.kids.push_back(e);
	}
	if (this->accept_python_word("finally"))
	{
		CodeNode f;
		f.kind = "Finally";
		this->mark(f);
		if (this->expect_punct(":", "expected ':' after finally") < 0) { n.kind = "Error"; return n; }
		f.kids.push_back(this->parse_python_suite());
		n.kids.push_back(f);
	}
	return n;
}

CodeNode CcodeParser::parse_python_raise()
{
	CodeNode n;

	n.kind = "Throw";
	this->mark(n);
	++this->pos;//raise
	this->skip_python_noise();
	if (this->peek() && this->peek()->kind != code_newline) n.kids.push_back(this->parse_expression(0));
	this->expect_python_newline();
	return n;
}

CodeNode CcodeParser::parse_python_assert()
{
	CodeNode n;

	n.kind = "Assert";
	this->mark(n);
	++this->pos;//assert
	this->skip_python_noise();
	n.kids.push_back(this->parse_expression(0));
	if (this->accept_punct(","))
	{
		CodeNode message;
		message.kind = "String";
		this->skip_python_noise();
		if (this->peek() && this->peek()->kind == code_string) message.value = this->peek()->text;
		while (this->peek() && this->peek()->kind != code_newline) ++this->pos;
	}
	this->expect_python_newline();
	return n;
}

CodeNode CcodeParser::parse_python_with()
{
	CodeNode n;

	n.kind = "With";
	this->mark(n);
	++this->pos;//with
	n.kids.push_back(this->parse_expression(0));
	if (this->accept_python_word("as"))
	{
		const CodeToken *id = this->peek();
		if (id && id->kind == code_identifier)
		{
			n.value = id->text;
			++this->pos;
		}
		else
		{
			this->error("expected name after with as");
			n.kind = "Error";
			return n;
		}
	}
	if (this->expect_punct(":", "expected ':' after with clause") < 0) { n.kind = "Error"; return n; }
	n.kids.push_back(this->parse_python_suite());
	return n;
}

CodeNode CcodeParser::parse_python_class()
{
	CodeNode n;
	std::string name;

	n.kind = "ClassDecl";
	this->mark(n);
	++this->pos;//class
	this->skip_python_noise();
	if (!this->peek() || this->peek()->kind != code_identifier)
	{
		this->error("expected class name");
		n.kind = "Error";
		return n;
	}
	name = this->peek()->text;
	n.value = "class " + name;
	++this->pos;
	this->skip_python_noise();
	if (this->accept_punct("("))
	{
		int depth = 1;
		while (this->peek() && depth > 0)
		{
			if (this->peek()->kind == code_punct && 0 == this->peek()->text.compare("(")) ++depth;
			if (this->peek()->kind == code_punct && 0 == this->peek()->text.compare(")")) --depth;
			++this->pos;
		}
	}
	if (this->expect_punct(":", "expected ':' after class name") < 0) { n.kind = "Error"; return n; }
	n.kids.push_back(this->parse_python_suite());
	return n;
}

CodeNode CcodeParser::parse_python_simple()
{
	CodeNode n;
	CodeNode lhs;

	lhs = this->parse_expression(3);
	if (this->accept_punct("="))
	{
		n.kind = "Assign";
		this->mark(n);
		n.kids.push_back(lhs);
		n.kids.push_back(this->parse_expression(0));
	}
	else
	{
		n.kind = "ExprStmt";
		this->mark(n);
		n.kids.push_back(lhs);
	}
	if (this->expect_python_newline() < 0) n.kind = "Error";
	return n;
}

CodeNode CcodeParser::parse_python_statement()
{
	CodeNode n;
	const CodeToken *t;

	this->skip_python_noise();
	t = this->peek();
	if (!t) { n.kind = "Empty"; return n; }
	if (t->kind == code_indent || t->kind == code_dedent) { ++this->pos; n.kind = "Empty"; return n; }
	if (t->kind == code_keyword)
	{
		if (0 == t->text.compare("def")) return this->parse_python_def();
		if (0 == t->text.compare("if")) return this->parse_python_if();
		if (0 == t->text.compare("while")) return this->parse_python_while();
		if (0 == t->text.compare("for")) return this->parse_python_for();
		if (0 == t->text.compare("return")) return this->parse_python_return();
		if (0 == t->text.compare("pass")) { n.kind = "Pass"; this->mark(n); ++this->pos; this->expect_python_newline(); return n; }
		if (0 == t->text.compare("break")) { n.kind = "Break"; this->mark(n); ++this->pos; this->expect_python_newline(); return n; }
		if (0 == t->text.compare("continue")) { n.kind = "Continue"; this->mark(n); ++this->pos; this->expect_python_newline(); return n; }
		if (0 == t->text.compare("try")) return this->parse_python_try();
		if (0 == t->text.compare("raise")) return this->parse_python_raise();
		if (0 == t->text.compare("assert")) return this->parse_python_assert();
		if (0 == t->text.compare("with")) return this->parse_python_with();
		if (0 == t->text.compare("class")) return this->parse_python_class();
		if (0 == t->text.compare("elif") || 0 == t->text.compare("else"))
		{
			this->error("unexpected elif/else");
			n.kind = "Error";
			++this->pos;
			return n;
		}
	}
	return this->parse_python_simple();
}

int CcodeParser::parse_python()
{
	this->root.kind = "Program";
	this->root.kids.clear();
	this->mark(this->root);
	this->skip_python_noise();
	while (this->peek())
	{
		if (this->peek()->kind == code_indent || this->peek()->kind == code_dedent)
		{
			++this->pos;
			continue;
		}
		this->root.kids.push_back(this->parse_python_statement());
		this->skip_python_noise();
		if (this->errors > 20) break;
	}
	return this->errors;
}

int CcodeParser::parse_file(char *path)
{
	int n;
	CcodeLexer lex;
	std::vector<CodeToken> toks;

	if (0 != lex.knowledge.load((char *)this->s_term.c_str())) return -1;
	n = lex.scan(path, toks);
	if (n < 0) return -1;
	this->knowledge = lex.knowledge;
	this->parse_tokens(toks);
	this->dump();
	printf("ast_nodes=%d errors=%d\n", this->count_nodes(this->root), this->errors);
	return 0;
}

int CcodeParser::count_nodes(CodeNode &n)
{
	int total = 1;
	size_t i;
	for (i = 0; i < n.kids.size(); ++i) total += this->count_nodes(n.kids[i]);
	return total;
}

int CcodeParser::count_positioned(CodeNode &n)
{
	int total = (n.line > 0) ? 1 : 0;
	size_t i;
	for (i = 0; i < n.kids.size(); ++i) total += this->count_positioned(n.kids[i]);
	return total;
}

void CcodeParser::dump_node(CodeNode &n, int depth)
{
	int i;
	for (i = 0; i < depth; ++i) printf("  ");
	printf("%s", n.kind.c_str());
	if (!n.value.empty()) printf(" %s", n.value.c_str());
	printf("\n");
	for (i = 0; i < (int)n.kids.size(); ++i) this->dump_node(n.kids[i], depth + 1);
}

void CcodeParser::node_stats(CodeNode &n, std::map<std::string, int> &counts)
{
	size_t i;

	++counts[n.kind];
	for (i = 0; i < n.kids.size(); ++i) this->node_stats(n.kids[i], counts);
}

int CcodeParser::dump()
{
	std::map<std::string, int> counts;
	std::map<std::string, int>::iterator it;
	int total = 0;

	this->dump_node(this->root, 0);
	this->node_stats(this->root, counts);
	printf("ast_stats Program=%d VarDecl=%d Binary=%d Unary=%d If=%d While=%d For=%d DoWhile=%d "
		"Switch=%d FunctionDecl=%d Call=%d Return=%d Assign=%d Index=%d ArraySize=%d Break=%d "
		"Continue=%d ForIn=%d Param=%d Block=%d ExprStmt=%d Empty=%d\n",
		counts["Program"], counts["VarDecl"], counts["Binary"], counts["Unary"], counts["If"],
		counts["While"], counts["For"], counts["DoWhile"], counts["Switch"], counts["FunctionDecl"],
		counts["Call"], counts["Return"], counts["Assign"], counts["Index"], counts["ArraySize"],
		counts["Break"], counts["Continue"], counts["ForIn"], counts["Param"], counts["Block"],
		counts["ExprStmt"], counts["Empty"]);
	for (it = counts.begin(); it != counts.end(); ++it) total += it->second;
	printf("ast_total=%d ast_positioned=%d\n", total, this->count_positioned(this->root));
	return 0;
}

#ifndef CODE_PARSER_TEST
#define CODE_PARSER_TEST 0//1
#endif

#if CODE_PARSER_TEST
int main(int argc, char *argv[])
{
	CcodeParser p;

	if (argc < 3) return -1;
	p.s_term = argv[1];
	return p.parse_file(argv[2]);
}
#endif
