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
	++this->error_counts[code];
	if (t) printf("sem-error:%d:%d %s %s\n", t->line, t->col, code, message);
	else printf("sem-error:eof %s %s\n", code, message);
	return this->errors;
}

int CcodeSemantic::py_is_builtin(const std::string &name)
{
	static const char *names[] = {
		"print", "range", "len", "int", "str", "float", "bool", "list", "dict", "tuple",
		"set", "abs", "min", "max", "sum", "open", "input", "type", "isinstance",
		"enumerate", "zip", "sorted", "reversed", "map", "filter", "format", "super",
		"getattr", "setattr", "hasattr", "iter", "next", "repr", "id", "round", nullptr };
	int k;

	for (k = 0; names[k]; ++k) if (0 == name.compare(names[k])) return 1;
	return 0;
}

int CcodeSemantic::check_python(std::vector<CodeToken> &toks)
{
	size_t i;
	std::map<std::string, std::string>::iterator it;

	this->tokens = toks;
	this->symbols.clear();
	this->fn_arity.clear();
	this->error_counts.clear();
	this->errors = 0;
	this->lexer.knowledge = this->knowledge;
	//pass1: def names/params, for variables, assignment targets
	for (i = 0; i < this->tokens.size(); ++i)
	{
		CodeToken &t = this->tokens[i];
		if (t.kind == code_keyword && 0 == t.text.compare("def") && i + 1 < this->tokens.size() &&
			this->tokens[i + 1].kind == code_identifier)
		{
			CodeToken &name = this->tokens[i + 1];
			int params = 0;
			size_t j;
			it = this->symbols.find(name.text);
			if (it != this->symbols.end()) this->error_at(&name, "duplicate", name.text.c_str());
			else this->symbols[name.text] = "function";
			j = i + 2;
			if (j < this->tokens.size() && this->tokens[j].kind == code_punct &&
				0 == this->tokens[j].text.compare("(")) ++j;
			while (j < this->tokens.size())
			{
				if (this->tokens[j].kind == code_punct && 0 == this->tokens[j].text.compare(")")) { ++j; break; }
				if (this->tokens[j].kind == code_identifier)
				{
					this->symbols[this->tokens[j].text] = "pyvar";
					++params;
					++j;
					//skip default value / nested commas until comma or ')'
					{
						int depth = 0;
						while (j < this->tokens.size())
						{
							if (this->tokens[j].kind == code_punct && 0 == this->tokens[j].text.compare("(")) ++depth;
							else if (this->tokens[j].kind == code_punct && 0 == this->tokens[j].text.compare(")"))
							{
								if (0 == depth) break;
								--depth;
							}
							else if (this->tokens[j].kind == code_punct && 0 == this->tokens[j].text.compare(",") && 0 == depth)
								break;
							++j;
						}
					}
					if (j < this->tokens.size() && this->tokens[j].kind == code_punct &&
						0 == this->tokens[j].text.compare(",")) ++j;
					continue;
				}
				++j;
			}
			this->fn_arity[name.text] = params;
			continue;
		}
		if (t.kind == code_keyword && 0 == t.text.compare("for") && i + 1 < this->tokens.size() &&
			this->tokens[i + 1].kind == code_identifier)
		{
			this->symbols[this->tokens[i + 1].text] = "pyvar";
			continue;
		}
		if (t.kind == code_identifier && i + 1 < this->tokens.size() &&
			this->tokens[i + 1].kind == code_operator && 0 == this->tokens[i + 1].text.compare("="))
			this->symbols[t.text] = "pyvar";
	}
	//pass2: resolve identifiers, call arity
	for (i = 0; i < this->tokens.size(); ++i)
	{
		CodeToken &t = this->tokens[i];
		if (t.kind != code_identifier) continue;
		if (this->symbols.find(t.text) == this->symbols.end())
		{
			if (this->py_is_builtin(t.text)) continue;
			this->error_at(&t, "undeclared", t.text.c_str());
			continue;
		}
		if (this->fn_arity.find(t.text) != this->fn_arity.end() && i + 1 < this->tokens.size() &&
			this->tokens[i + 1].kind == code_punct && 0 == this->tokens[i + 1].text.compare("("))
		{
			int depth = 0;
			int args = 0;
			bool any = false;
			size_t j;
			for (j = i + 2; j < this->tokens.size(); ++j)
			{
				CodeToken &c = this->tokens[j];
				if (c.kind == code_punct && 0 == c.text.compare(")") && 0 == depth) break;
				if (c.kind == code_punct && 0 == c.text.compare("(")) ++depth;
				else if (c.kind == code_punct && 0 == c.text.compare(")")) --depth;
				else if (c.kind == code_punct && 0 == c.text.compare(",") && 0 == depth)
				{
					if (any) ++args;
					any = false;
				}
				else any = true;
			}
			if (any) ++args;
			if (args != this->fn_arity[t.text])
				this->error_at(&t, "arity", "argument count does not match function parameters");
		}
	}
	return this->errors;
}

int CcodeSemantic::check_tokens(std::vector<CodeToken> &toks)
{
	size_t i;
	std::map<std::string, std::string>::iterator it;

	this->tokens = toks;
	this->symbols.clear();
	this->fn_arity.clear();
	this->error_counts.clear();
	this->errors = 0;
	this->lexer.knowledge = this->knowledge;
	if (0 == this->knowledge.language.compare("py") || 0 == this->knowledge.language.compare("python"))
		return this->check_python(toks);

	{
		std::vector<char> used(this->tokens.size(), 0);
		size_t i = 0;
		while (i < this->tokens.size())
		{
			CodeToken &t = this->tokens[i];
			if ((t.kind == code_keyword || t.kind == code_identifier) && this->is_type_word(t.text.c_str()) &&
				i + 1 < this->tokens.size() && this->tokens[i + 1].kind == code_identifier)
			{
				size_t name_index = i + 1;
				//function definition or declaration
				if (i + 2 < this->tokens.size() && this->tokens[i + 2].kind == code_punct &&
					0 == this->tokens[i + 2].text.compare("("))
				{
					int params = 0;
					size_t j = i + 3;
					it = this->symbols.find(this->tokens[name_index].text);
					if (it != this->symbols.end())
						this->error_at(&this->tokens[name_index], "duplicate", this->tokens[name_index].text.c_str());
					else
						this->symbols[this->tokens[name_index].text] = "function";
					used[i] = used[name_index] = used[i + 2] = 1;
					while (j < this->tokens.size() && !(this->tokens[j].kind == code_punct &&
						0 == this->tokens[j].text.compare(")")))
					{
						if ((this->tokens[j].kind == code_keyword || this->tokens[j].kind == code_identifier) &&
							this->is_type_word(this->tokens[j].text.c_str()) && j + 1 < this->tokens.size() &&
							this->tokens[j + 1].kind == code_identifier)
						{
							this->symbols[this->tokens[j + 1].text] = this->tokens[j].text;
							used[j] = used[j + 1] = 1;
							++params;
							j += 2;
						}
						else ++j;
					}
					if (j < this->tokens.size()) { used[j] = 1; ++j; }
					this->fn_arity[this->tokens[name_index].text] = params;
					i = j;
					continue;
				}
				it = this->symbols.find(this->tokens[name_index].text);
				if (it != this->symbols.end())
					this->error_at(&this->tokens[name_index], "duplicate", this->tokens[name_index].text.c_str());
				else
					this->symbols[this->tokens[name_index].text] = t.text;
				used[i] = used[name_index] = 1;
				i += 2;
				continue;
			}
			++i;
		}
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
		if (this->symbols[t.text] == "function" && i + 1 < this->tokens.size() &&
			this->tokens[i + 1].kind == code_operator && 0 == this->tokens[i + 1].text.compare("="))
			this->error_at(&t, "assign_function", "cannot assign to function name");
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
		//call arity: name(...)
		if (this->fn_arity.find(t.text) != this->fn_arity.end() &&
			i + 1 < this->tokens.size() && this->tokens[i + 1].kind == code_punct &&
			0 == this->tokens[i + 1].text.compare("("))
		{
			int depth = 0;
			int args = 0;
			bool any = false;
			size_t j;
			for (j = i + 2; j < this->tokens.size(); ++j)
			{
				CodeToken &c = this->tokens[j];
				if (c.kind == code_punct && 0 == c.text.compare(")") && 0 == depth) break;
				if (c.kind == code_punct && 0 == c.text.compare("(")) ++depth;
				else if (c.kind == code_punct && 0 == c.text.compare(")")) --depth;
				else if (c.kind == code_punct && 0 == c.text.compare(",") && 0 == depth)
				{
					if (any) ++args;
					any = false;
				}
				else any = true;
			}
			if (any) ++args;
			if (args != this->fn_arity[t.text])
				this->error_at(&t, "arity", "argument count does not match function parameters");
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
	this->knowledge = lex.knowledge;
	this->check_tokens(toks);
	printf("symbols=%u sem_errors=%d\n", (unsigned int)this->symbols.size(), this->errors);
	printf("sem_stats duplicate=%d undeclared=%d arity=%d type_mismatch=%d assign_function=%d decl=%d\n",
		this->error_counts["duplicate"], this->error_counts["undeclared"], this->error_counts["arity"],
		this->error_counts["type_mismatch"], this->error_counts["assign_function"], this->error_counts["decl"]);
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
