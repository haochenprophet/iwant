#include "code_semantic.h"
#include <cstdio>
#include <cstring>

CcodeSemantic::CcodeSemantic()
{
	this->my_init();
}

CcodeSemantic::~CcodeSemantic()
{
}

int CcodeSemantic::my_init(void *p)
{
	this->name = "CcodeSemantic";
	this->alias = "code_semantic";
	this->errors = 0;
	return 0;
}

int CcodeSemantic::is_type_word(const char *text)
{
	return 0 == strcmp(text, "int") || 0 == strcmp(text, "char") || 0 == strcmp(text, "float") ||
		0 == strcmp(text, "double") || 0 == strcmp(text, "long") || 0 == strcmp(text, "short") ||
		0 == strcmp(text, "bool");
}

int CcodeSemantic::error_at(const CodeToken *t, const char *code, const char *message)
{
	++this->errors;
	if (t) printf("sem-error:%d:%d %s %s\n", t->line, t->col, code, message);
	else printf("sem-error:eof %s %s\n", code, message);
	return this->errors;
}

int CcodeSemantic::check_tokens(std::vector<CodeToken> &toks)
{
	size_t i;
	std::map<std::string, std::string>::iterator it;

	this->tokens = toks;
	this->symbols.clear();
	this->errors = 0;
	this->lexer.knowledge = this->knowledge;

	for (i = 0; i < this->tokens.size(); ++i)
	{
		CodeToken &t = this->tokens[i];
		if (t.kind != code_keyword && t.kind != code_identifier) continue;
		if (!this->is_type_word(t.text.c_str())) continue;
		//declaration: <type> <identifier>
		if (i + 1 >= this->tokens.size()) break;
		CodeToken &name = this->tokens[i + 1];
		if (name.kind != code_identifier)
		{
			this->error_at(&t, "decl", "expected identifier after type");
			continue;
		}
		it = this->symbols.find(name.text);
		if (it != this->symbols.end())
			this->error_at(&name, "duplicate", name.text.c_str());
		else
			this->symbols[name.text] = t.text;
		++i;
	}

	for (i = 0; i < this->tokens.size(); ++i)
	{
		CodeToken &t = this->tokens[i];
		if (t.kind != code_identifier) continue;
		if (this->symbols.find(t.text) == this->symbols.end())
		{
			this->error_at(&t, "undeclared", t.text.c_str());
			continue;
		}
		//type mismatch: <type-var> = "string"
		if (i + 1 < this->tokens.size() && this->tokens[i + 1].kind == code_operator &&
			0 == this->tokens[i + 1].text.compare("=") && i + 2 < this->tokens.size())
		{
			CodeToken &v = this->tokens[i + 2];
			std::string type = this->symbols[t.text];
			if (v.kind == code_string && (type == "int" || type == "char" || type == "float" ||
				type == "double" || type == "long" || type == "short" || type == "bool"))
				this->error_at(&v, "type_mismatch", "string assigned to numeric type");
		}
	}
	return this->errors;
}

int CcodeSemantic::check_file(char *path)
{
	int n;
	CcodeLexer lex;
	std::vector<CodeToken> toks;
	std::map<std::string, std::string>::iterator it;

	if (0 != lex.knowledge.load((char *)this->s_term.c_str())) return -1;
	n = lex.scan(path, toks);
	if (n < 0) return -1;
	this->check_tokens(toks);
	printf("symbols=%u sem_errors=%d\n", (unsigned int)this->symbols.size(), this->errors);
	return 0;
}

#ifndef CODE_SEMANTIC_TEST
#define CODE_SEMANTIC_TEST 0//1
#endif

#if CODE_SEMANTIC_TEST
int main(int argc, char *argv[])
{
	CcodeSemantic s;

	if (argc < 3) return -1;
	s.s_term = argv[1];
	if (0 != s.check_file(argv[2])) return -1;
	return s.errors > 0 ? 1 : 0;
}
#endif
