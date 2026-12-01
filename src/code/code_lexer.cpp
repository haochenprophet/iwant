#include "code_lexer.h"
#include <cstdio>
#include <cctype>
#include <cstring>
#include <fstream>
#include <map>

CcodeLexer::CcodeLexer()
{
	this->my_init();
}

CcodeLexer::~CcodeLexer()
{
}

int CcodeLexer::my_init(void *p)
{
	this->name = "CcodeLexer";
	this->alias = "code_lexer";
	return 0;
}

const char *CcodeLexer::kind_name(int kind)
{
	switch (kind)
	{
	case code_identifier: return "identifier";
	case code_number: return "number";
	case code_string: return "string";
	case code_keyword: return "keyword";
	case code_operator: return "operator";
	case code_punct: return "punct";
	case code_comment: return "comment";
	case code_error: return "error";
	case code_indent: return "indent";
	case code_dedent: return "dedent";
	case code_newline: return "newline";
	default: return "?";
	}
}

int CcodeLexer::scan(char *path, std::vector<CodeToken> &out)
{
	if (0 == this->knowledge.language.compare("py") || 0 == this->knowledge.language.compare("python"))
		return this->scan_python(path, out);
	return this->scan_c_like(path, out);
}

int CcodeLexer::scan_c_like(char *path, std::vector<CodeToken> &out)
{
	static const char *ops3[] = { "<<=", ">>=", nullptr };
	static const char *ops2[] = { "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "++", "--", "+=", "-=", "*=", "/=", "->", "::", nullptr };
	static const char punct[] = "(){}[];,.:?$#";
	std::string src;
	std::ifstream in(path, std::ios::binary);
	char buf[4096];
	size_t i;
	int line = 1;
	int col = 1;

	if (!in.is_open())
	{
		printf("Error:can not open the source file:%s\n", path ? path : "(null)");
		return -1;
	}
	while (in.read(buf, sizeof(buf)) || in.gcount() > 0) src.append(buf, (size_t)in.gcount());
	in.close();

	i = 0;
	while (i < src.size())
	{
		char c = src[i];
		if (c == '\n') { ++line; col = 1; ++i; continue; }
		if (c == ' ' || c == '\t' || c == '\r') { ++col; ++i; continue; }

		//line comment
		if ((c == '/' && i + 1 < src.size() && src[i + 1] == '/') ||
			(c == '#' && (0 == this->knowledge.language.compare("py") ||
				0 == this->knowledge.language.compare("python"))))
		{
			CodeToken t;
			size_t start = i;
			while (i < src.size() && src[i] != '\n') ++i;
			t.kind = code_comment;
			t.text = src.substr(start, i - start);
			t.line = line;
			t.col = col;
			out.push_back(t);
			col += (int)(i - start);
			continue;
		}
		//block comment
		if (c == '/' && i + 1 < src.size() && src[i + 1] == '*')
		{
			CodeToken t;
			size_t start = i;
			i += 2;
			while (i + 1 < src.size() && !(src[i] == '*' && src[i + 1] == '/')) { if (src[i] == '\n') { ++line; col = 1; } else ++col; ++i; }
			if (i + 1 < src.size()) i += 2;
			t.kind = code_comment;
			t.text = src.substr(start, i - start);
			t.line = line;
			t.col = col;
			out.push_back(t);
			continue;
		}
		//string / char literal
		if (c == '"' || c == '\'')
		{
			CodeToken t;
			char q = c;
			size_t start = i;
			++i;
			while (i < src.size())
			{
				if (src[i] == '\\' && i + 1 < src.size()) { i += 2; continue; }
				if (src[i] == q) { ++i; break; }
				if (src[i] == '\n') break;
				++i;
			}
			t.kind = code_string;
			t.text = src.substr(start, i - start);
			t.line = line;
			t.col = col;
			out.push_back(t);
			col += (int)(i - start);
			continue;
		}
		//number
		if (isdigit((unsigned char)c))
		{
			CodeToken t;
			size_t start = i;
			while (i < src.size() && (isalnum((unsigned char)src[i]) || src[i] == '.')) ++i;
			t.kind = code_number;
			t.text = src.substr(start, i - start);
			t.line = line;
			t.col = col;
			out.push_back(t);
			col += (int)(i - start);
			continue;
		}
		//identifier / keyword
		if (isalpha((unsigned char)c) || c == '_')
		{
			CodeToken t;
			size_t start = i;
			while (i < src.size() && (isalnum((unsigned char)src[i]) || src[i] == '_')) ++i;
			t.text = src.substr(start, i - start);
			t.kind = this->knowledge.is_keyword(t.text.c_str()) ? code_keyword : code_identifier;
			t.line = line;
			t.col = col;
			out.push_back(t);
			col += (int)(i - start);
			continue;
		}
		//operator (3/2/1 char)
		{
			CodeToken t;
			size_t n = 0;
			int k;
			for (k = 0; n == 0 && ops3[k]; ++k) if (src.compare(i, 3, ops3[k]) == 0) n = 3;
			for (k = 0; n == 0 && ops2[k]; ++k) if (src.compare(i, 2, ops2[k]) == 0) n = 2;
			if (n == 0 && strchr("+-*/%<>=!&|^~", c)) n = 1;
			if (n > 0)
			{
				t.kind = code_operator;
				t.text = src.substr(i, n);
				t.line = line;
				t.col = col;
				out.push_back(t);
				i += n;
				col += (int)n;
				continue;
			}
			if (strchr(punct, c))
			{
				t.kind = code_punct;
				t.text = src.substr(i, 1);
				t.line = line;
				t.col = col;
				out.push_back(t);
				++i;
				++col;
				continue;
			}
		}
		//unknown byte
		{
			CodeToken t;
			t.kind = code_error;
			t.text = src.substr(i, 1);
			t.line = line;
			t.col = col;
			out.push_back(t);
			++i;
			++col;
		}
	}
	return (int)out.size();
}

int CcodeLexer::scan_python(char *path, std::vector<CodeToken> &out)
{
	std::ifstream in(path, std::ios::binary);
	std::string src;
	char buf[4096];
	size_t pos = 0;
	int line = 1;
	int bracket_depth = 0;
	std::vector<int> indents;
	std::map<std::string, int>::iterator it;

	indents.push_back(0);
	if (!in.is_open())
	{
		printf("Error:can not open the source file:%s\n", path ? path : "(null)");
		return -1;
	}
	while (in.read(buf, sizeof(buf)) || in.gcount() > 0) src.append(buf, (size_t)in.gcount());
	in.close();
	while (pos < src.size())
	{
		size_t eol = src.find('\n', pos);
		std::string raw;
		size_t k = 0;
		int indent = 0;
		bool spaces = false;
		bool tabs = false;
		std::string content;
		size_t j;

		if (eol == std::string::npos) eol = src.size();
		raw = src.substr(pos, eol - pos);
		pos = (eol < src.size()) ? eol + 1 : src.size();
		if (!raw.empty() && raw[raw.size() - 1] == '\r') raw.erase(raw.size() - 1);
		while (k < raw.size() && (raw[k] == ' ' || raw[k] == '\t'))
		{
			if (raw[k] == ' ') { indent += 1; spaces = true; }
			else { indent += 4; tabs = true; }
			++k;
		}
		content = raw.substr(k);
		if (content.empty()) { ++line; continue; }
		if (content[0] == '#')
		{
			CodeToken t;
			t.kind = code_comment;
			t.text = content;
			t.line = line;
			t.col = (int)k + 1;
			out.push_back(t);
			++line;
			continue;
		}
		if (0 == bracket_depth)
		{
			if (spaces && tabs)
			{
				CodeToken t;
				t.kind = code_error;
				t.text = "mixed indentation";
				t.line = line;
				t.col = 1;
				out.push_back(t);
			}
			if (indent > indents.back())
			{
				CodeToken t;
				indents.push_back(indent);
				t.kind = code_indent;
				t.line = line;
				t.col = 1;
				out.push_back(t);
			}
			else if (indent < indents.back())
			{
				while (indents.size() > 1 && indents.back() > indent)
				{
					CodeToken t;
					indents.pop_back();
					t.kind = code_dedent;
					t.line = line;
					t.col = 1;
					out.push_back(t);
				}
				if (indents.back() != indent)
				{
					CodeToken t;
					t.kind = code_error;
					t.text = "inconsistent dedent";
					t.line = line;
					t.col = 1;
					out.push_back(t);
					indents.push_back(indent);
				}
			}
		}
		//tokenize content
		j = 0;
		while (j < content.size())
		{
			char c = content[j];
			if (c == ' ' || c == '\t') { ++j; continue; }
			if (c == '#')
			{
				CodeToken t;
				t.kind = code_comment;
				t.text = content.substr(j);
				t.line = line;
				t.col = (int)(k + j + 1);
				out.push_back(t);
				break;
			}
			if (c == '"' || c == '\'')
			{
				CodeToken t;
				char q = c;
				size_t start = j;
				++j;
				while (j < content.size())
				{
					if (content[j] == '\\' && j + 1 < content.size()) { j += 2; continue; }
					if (content[j] == q) { ++j; break; }
					++j;
				}
				t.kind = code_string;
				t.text = content.substr(start, j - start);
				t.line = line;
				t.col = (int)(k + start + 1);
				out.push_back(t);
				continue;
			}
			if (isdigit((unsigned char)c))
			{
				CodeToken t;
				size_t start = j;
				while (j < content.size() && (isalnum((unsigned char)content[j]) || content[j] == '.')) ++j;
				t.kind = code_number;
				t.text = content.substr(start, j - start);
				t.line = line;
				t.col = (int)(k + start + 1);
				out.push_back(t);
				continue;
			}
			if (isalpha((unsigned char)c) || c == '_')
			{
				CodeToken t;
				size_t start = j;
				while (j < content.size() && (isalnum((unsigned char)content[j]) || content[j] == '_')) ++j;
				t.text = content.substr(start, j - start);
				t.kind = this->knowledge.is_keyword(t.text.c_str()) ? code_keyword : code_identifier;
				//word-shaped operators (Python and/or/not/in/is) win over identifiers
				if (t.kind == code_identifier &&
					this->knowledge.op_prec.find(t.text) != this->knowledge.op_prec.end())
					t.kind = code_operator;
				t.line = line;
				t.col = (int)(k + start + 1);
				out.push_back(t);
				continue;
			}
			//operator: greedy longest match from knowledge
			{
				std::string best;
				for (it = this->knowledge.op_prec.begin(); it != this->knowledge.op_prec.end(); ++it)
				{
					if (it->first.size() > best.size() && content.compare(j, it->first.size(), it->first) == 0)
						best = it->first;
				}
				if (!best.empty())
				{
					CodeToken t;
					t.kind = code_operator;
					t.text = best;
					t.line = line;
					t.col = (int)(k + j + 1);
					out.push_back(t);
					j += best.size();
					continue;
				}
				if (strchr("()[]{}:,.@", c))
				{
					CodeToken t;
					t.kind = code_punct;
					t.text = content.substr(j, 1);
					t.line = line;
					t.col = (int)(k + j + 1);
					out.push_back(t);
					if (c == '(' || c == '[' || c == '{') ++bracket_depth;
					else if (c == ')' || c == ']' || c == '}')
					{
						if (bracket_depth > 0) --bracket_depth;
					}
					++j;
					continue;
				}
			}
			{
				CodeToken t;
				t.kind = code_error;
				t.text = content.substr(j, 1);
				t.line = line;
				t.col = (int)(k + j + 1);
				out.push_back(t);
				++j;
			}
		}
		if (0 == bracket_depth)
		{
			CodeToken t;
			t.kind = code_newline;
			t.text = "\n";
			t.line = line;
			t.col = (int)raw.size() + 1;
			out.push_back(t);
		}
		++line;
	}
	if (bracket_depth > 0)
	{
		CodeToken t;
		t.kind = code_error;
		t.text = "unclosed bracket";
		t.line = line;
		t.col = 1;
		out.push_back(t);
	}
	while (indents.size() > 1)
	{
		CodeToken t;
		indents.pop_back();
		t.kind = code_dedent;
		t.line = line;
		t.col = 1;
		out.push_back(t);
	}
	return (int)out.size();
}

int CcodeLexer::dump(std::vector<CodeToken> &tokens)
{
	size_t i;
	int counts[11] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

	for (i = 0; i < tokens.size(); ++i)
	{
		printf("%d:%d %s %s\n", tokens[i].line, tokens[i].col, kind_name(tokens[i].kind), tokens[i].text.c_str());
		if (tokens[i].kind >= 0 && tokens[i].kind < 11) ++counts[tokens[i].kind];
	}
	printf("tokens=%u\n", (unsigned int)tokens.size());
	printf("token_stats keyword=%d identifier=%d number=%d string=%d operator=%d punct=%d "
		"comment=%d error=%d indent=%d dedent=%d newline=%d total=%u\n",
		counts[code_keyword], counts[code_identifier], counts[code_number], counts[code_string],
		counts[code_operator], counts[code_punct], counts[code_comment], counts[code_error],
		counts[code_indent], counts[code_dedent], counts[code_newline], (unsigned int)tokens.size());
	return 0;
}

#ifndef CODE_LEXER_TEST
#define CODE_LEXER_TEST 0//1
#endif

#if CODE_LEXER_TEST
int main(int argc, char *argv[])
{
	CcodeLexer lexer;
	std::vector<CodeToken> tokens;

	if (argc < 3) return -1;
	lexer.knowledge.load(argv[1]);
	if (lexer.scan(argv[2], tokens) < 0) return -1;
	lexer.dump(tokens);
	return 0;
}
#endif
