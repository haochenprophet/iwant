#include "code_tree.h"
#include "code_action.h"//CODE_TREE_HELP / CODE_TREE_FIND_HELP shared with the table
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <fstream>
#include <string>

//JS/TS family: arrow functions and let/const/var declarations.
static bool is_js_lang(const CodeLangProfile &p)
{
	return 0 == p.lang.compare("javascript") || 0 == p.lang.compare("js") ||
		0 == p.lang.compare("typescript") || 0 == p.lang.compare("ts");
}

//A Go var/const initializer ends at the next declaration/statement keyword or closing brace.
static bool is_go_decl_end(const CodeToken &t)
{
	static const char *stop_words[] = { "func", "var", "const", "type", "return", "if", "else",
		"for", "range", "switch", "case", "default", "select", "defer", "go", "break", "continue",
		"goto", "fallthrough", "package", "import", nullptr };
	size_t i;

	if (t.kind == code_punct && (0 == t.text.compare("}") || 0 == t.text.compare(";"))) return true;
	for (i = 0; stop_words[i]; ++i) if (0 == t.text.compare(stop_words[i])) return true;
	return false;
}

//True when token i starts a Python statement line (a decorator cannot appear mid-expression).
static bool is_py_line_start(std::vector<CodeToken> &toks, size_t i)
{
	while (i > 0)
	{
		--i;
		if (toks[i].kind == code_comment || toks[i].kind == code_error) continue;
		return toks[i].kind == code_newline || toks[i].kind == code_indent ||
			toks[i].kind == code_dedent;
	}
	return true;
}

Ccode_tree::Ccode_tree()
{
	this->my_init();
}

Ccode_tree::~Ccode_tree()
{
}

int Ccode_tree::my_init(void *p)
{
	this->name = "Ccode_tree";
	this->alias = "code_tree";
	this->language = "cpp";
	this->items.clear();
	return 0;
}

bool Ccode_tree::is_word(const CodeToken &t, const char *word)
{
	return 0 == t.text.compare(word);
}

bool Ccode_tree::in_list(const std::string &s, const std::vector<std::string> &list)
{
	size_t i;

	for (i = 0; i < list.size(); ++i) if (0 == s.compare(list[i])) return true;
	return false;
}

bool Ccode_tree::is_type(const CodeToken &t, CodeLangProfile &p)
{
	if (this->in_list(t.text, p.type_words)) return true;
	if (t.kind == code_identifier)
	{
		unsigned char c = (unsigned char)t.text[0];
		if (c >= 'A' && c <= 'Z') return true;//Java/Go style type names
	}
	return false;
}

//Recognize `const|let|var name = [async] (params) =>` and `... name = [async] param =>`:
//i points at the keyword; p supplies the modifier words skipped between '=' and the arrow.
bool Ccode_tree::is_js_arrow(std::vector<CodeToken> &toks, size_t i, CodeLangProfile &p,
	size_t &name_index, size_t &params_open, size_t &single_param, size_t &arrow_index)
{
	size_t n = i + 1;
	size_t eq;
	int depth;

	name_index = 0;
	params_open = 0;
	single_param = 0;
	arrow_index = 0;
	while (n < toks.size() && toks[n].kind == code_comment) ++n;
	if (n >= toks.size() || toks[n].kind != code_identifier) return false;
	name_index = n;
	eq = n + 1;
	while (eq < toks.size() && toks[eq].kind == code_comment) ++eq;
	if (eq >= toks.size() || toks[eq].kind != code_operator || 0 != toks[eq].text.compare("=")) return false;
	++eq;
	//Skip modifiers that may sit between '=' and the parameters, e.g. `= async (a) =>`
	//or `= async x =>`; the following token must still start a parameter list.
	while (eq < toks.size())
	{
		size_t next;

		while (eq < toks.size() && toks[eq].kind == code_comment) ++eq;
		if (eq >= toks.size() || !this->in_list(toks[eq].text, p.modifier_words)) break;
		next = eq + 1;
		while (next < toks.size() && toks[next].kind == code_comment) ++next;
		if (next >= toks.size()) break;
		if (toks[next].kind == code_identifier ||
			(toks[next].kind == code_punct && 0 == toks[next].text.compare("(")))
			eq = next;
		else break;
	}
	if (eq < toks.size() && toks[eq].kind == code_punct && 0 == toks[eq].text.compare("("))
	{
		params_open = eq;
		depth = 0;
		while (eq < toks.size())
		{
			if (toks[eq].kind == code_punct && 0 == toks[eq].text.compare("(")) ++depth;
			else if (toks[eq].kind == code_punct && 0 == toks[eq].text.compare(")"))
			{
				--depth;
				if (0 == depth) { ++eq; break; }
			}
			++eq;
		}
	}
	else if (eq < toks.size() && toks[eq].kind == code_identifier)
	{
		single_param = eq;
		++eq;
	}
	else return false;
	while (eq < toks.size() && toks[eq].kind == code_comment) ++eq;
	if (eq + 1 >= toks.size()) return false;
	if (toks[eq].kind != code_operator || 0 != toks[eq].text.compare("=")) return false;
	if (toks[eq + 1].kind != code_operator || 0 != toks[eq + 1].text.compare(">")) return false;
	arrow_index = eq + 1;
	return true;
}

//Move one item under a new parent (used to bind Python decorators to their class/def).
void Ccode_tree::move_item(int index, int parent)
{
	std::vector<int> *kids = nullptr;
	size_t k;

	if (index < 0 || index >= (int)this->items.size()) return;
	{
		int old = this->items[(size_t)index].parent;
		if (old >= 0 && old < (int)this->items.size()) kids = &this->items[(size_t)old].kids;
	}
	if (kids)
	{
		for (k = 0; k < kids->size(); ++k)
		{
			if ((*kids)[k] == index) { kids->erase(kids->begin() + (long)k); break; }
		}
	}
	this->items[(size_t)index].parent = parent;
	this->items[(size_t)index].depth = (parent >= 0 && parent < (int)this->items.size()) ?
		this->items[(size_t)parent].depth + 1 : 0;
	if (parent >= 0 && parent < (int)this->items.size())
		this->items[(size_t)parent].kids.push_back(index);
}

void Ccode_tree::bind_decorators(int target, std::vector<int> &decorators)
{
	size_t i;

	for (i = 0; i < decorators.size(); ++i) this->move_item(decorators[i], target);
	decorators.clear();
}

int Ccode_tree::add_item(int parent, const char *kind, const std::string &name, const std::string &type,
	const std::string &value, int line, int col)
{
	CodeTreeItem item;

	item.kind = kind;
	item.name = name;
	item.type = type;
	item.value = value;
	item.line = line;
	item.col = col;
	item.parent = parent;
	item.depth = (parent >= 0 && parent < (int)this->items.size()) ? this->items[parent].depth + 1 : 0;
	this->items.push_back(item);
	{
		int index = (int)this->items.size() - 1;
		if (parent >= 0 && parent < (int)this->items.size()) this->items[parent].kids.push_back(index);
		return index;
	}
}

std::string Ccode_tree::detect_lang(const std::string &path, const std::string &lang)
{
	if (!lang.empty()) return lang;
	size_t dot = path.find_last_of('.');
	std::string ext = (dot == std::string::npos) ? "" : path.substr(dot);
	if (ext == ".py") return "python";
	if (ext == ".java") return "java";
	if (ext == ".php") return "php";
	if (ext == ".js") return "javascript";
	if (ext == ".ts") return "typescript";
	if (ext == ".go") return "go";
	if (ext == ".rs") return "rust";
	if (ext == ".cs") return "csharp";
	if (ext == ".c" || ext == ".h" || ext == ".cpp" || ext == ".hpp" || ext == ".cc") return "cpp";
	return "cpp";
}

int Ccode_tree::make_profile(const std::string &lang, CodeLangProfile &p)
{
	std::string l = lang;
	size_t i;
	for (i = 0; i < l.size(); ++i) l[i] = (char)tolower((unsigned char)l[i]);
	{
		std::map<std::string, CodeLangProfile>::iterator it = this->profiles.find(l);
		if (it != this->profiles.end())
		{
			p = it->second;
			p.lang = l;
			return 0;
		}
	}
	p = CodeLangProfile();
	p.lang = l;
	p.indent_family = 0;
	p.name_first = 0;
	if (l == "python" || l == "py")
	{
		p.indent_family = 1;
		p.class_words.push_back("class");
		p.control_words.push_back("if");
		p.control_words.push_back("elif");
		p.control_words.push_back("else");
		p.control_words.push_back("for");
		p.control_words.push_back("while");
		p.control_words.push_back("try");
		p.control_words.push_back("except");
		p.control_words.push_back("finally");
		p.control_words.push_back("with");
		return 0;
	}
	if (l == "java")
	{
		const char *cw[] = { "class", "interface", "enum", "record", nullptr };
		const char *tw[] = { "int", "char", "float", "double", "long", "short", "boolean", "void", "byte",
			"String", "Integer", "Double", "Float", "Object", "List", "Map", nullptr };
		const char *ct[] = { "if", "else", "for", "while", "do", "switch", "case", "try", "catch", "finally", nullptr };
		const char *mw[] = { "public", "private", "protected", "static", "final", "abstract", "synchronized",
			"native", "transient", "volatile", "default", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
		return 0;
	}
	if (l == "php")
	{
		const char *cw[] = { "class", "interface", "trait", "enum", nullptr };
		const char *tw[] = { "int", "float", "string", "bool", "array", "void", "mixed", "callable",
			"iterable", "object", "null", nullptr };
		const char *ct[] = { "if", "else", "elseif", "for", "foreach", "while", "do", "switch", "case",
			"try", "catch", "finally", nullptr };
		const char *mw[] = { "public", "private", "protected", "static", "final", "abstract", "readonly", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
		return 0;
	}
	if (l == "javascript" || l == "js" || l == "typescript" || l == "ts")
	{
		const char *cw[] = { "class", nullptr };
		const char *tw[] = { "let", "const", "var", "function", nullptr };
		const char *ct[] = { "if", "else", "for", "while", "do", "switch", "case", "try", "catch", "finally", nullptr };
		const char *mw[] = { "async", "export", "default", "static", "public", "private", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
		return 0;
	}
	if (l == "go")
	{
		const char *cw[] = { "type", "struct", "interface", nullptr };
		const char *tw[] = { "int", "int32", "int64", "uint", "string", "bool", "float32", "float64",
			"byte", "rune", "error", "var", "const", nullptr };
		const char *ct[] = { "if", "else", "for", "switch", "case", "select", "defer", "go", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		p.name_first = 1;
		return 0;
	}
	if (l == "rust" || l == "rs")
	{
		const char *cw[] = { "struct", "enum", "trait", "impl", "mod", nullptr };
		const char *tw[] = { "let", "const", "static", "i8", "i16", "i32", "i64", "u8", "u16", "u32",
			"u64", "f32", "f64", "bool", "String", "usize", "fn", nullptr };
		const char *ct[] = { "if", "else", "for", "while", "loop", "match", "try", nullptr };
		const char *mw[] = { "pub", "async", "unsafe", "extern", "mut", "ref", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
		return 0;
	}
	if (l == "csharp" || l == "cs")
	{
		const char *cw[] = { "class", "struct", "interface", "enum", "namespace", nullptr };
		const char *tw[] = { "int", "char", "float", "double", "long", "short", "bool", "void", "byte",
			"string", "var", "object", nullptr };
		const char *ct[] = { "if", "else", "for", "foreach", "while", "do", "switch", "case", "try", "catch", "finally", nullptr };
		const char *mw[] = { "public", "private", "protected", "internal", "static", "readonly", "override",
			"virtual", "abstract", "sealed", "async", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
		return 0;
	}
	//cpp/c-like default
	{
		const char *cw[] = { "class", "struct", "union", "enum", "namespace", nullptr };
		const char *tw[] = { "int", "char", "float", "double", "long", "short", "bool", "void", "unsigned",
			"signed", "size_t", "string", "auto", "wchar_t", nullptr };
		const char *ct[] = { "if", "else", "for", "while", "do", "switch", "case", "try", "catch", nullptr };
		const char *mw[] = { "static", "inline", "virtual", "extern", "const", "volatile", "constexpr",
			"explicit", "public", "private", "protected", "override", "friend", "typedef", "using",
			"template", "typename", nullptr };
		for (i = 0; cw[i]; ++i) p.class_words.push_back(cw[i]);
		for (i = 0; tw[i]; ++i) p.type_words.push_back(tw[i]);
		for (i = 0; ct[i]; ++i) p.control_words.push_back(ct[i]);
		for (i = 0; mw[i]; ++i) p.modifier_words.push_back(mw[i]);
	}
	return 0;
}

int Ccode_tree::load_profiles(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	char line[2048];

	this->profiles.clear();
	if (!in.is_open())
	{
		printf("Error:can not open language profile:%s\n", path);
		return -1;
	}
	while (in.getline(line, sizeof(line)))
	{
		char *p = line;
		CodeLangProfile prof;
		std::string lang;

		while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
		if (0 == strncmp(p, "\xEF\xBB\xBF", 3)) p += 3;
		if ('\0' == *p || '#' == *p) continue;
		if (0 != strncmp(p, "profile", 7)) continue;
		p += 7;
		while (*p == ' ' || *p == '\t') ++p;
		{
			char *start = p;
			while (*p && *p != ' ' && *p != '\t' && *p != '\r') ++p;
			if (*p) *p++ = '\0';
			lang = start;
		}
		while (*p == ' ' || *p == '\t') ++p;
		prof.lang = lang;
		prof.indent_family = atoi(p);
		prof.name_first = 0;
		while (*p && *p != ' ' && *p != '\t') ++p;
		while (*p)
		{
			char *key;
			char *val;
			std::string k;

			while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
			if ('\0' == *p) break;
			key = p;
			while (*p && *p != '=' && *p != ' ' && *p != '\t' && *p != '\r') ++p;
			if ('=' != *p) break;
			*p++ = '\0';
			val = p;
			while (*p && *p != ' ' && *p != '\t' && *p != '\r') ++p;
			if (*p) *p++ = '\0';
			k = key;
			{
				std::string v = val;
				size_t start = 0;
				for (;;)
				{
					size_t comma = v.find(',', start);
					std::string one = (comma == std::string::npos) ? v.substr(start) : v.substr(start, comma - start);
					if (!one.empty())
					{
						if (0 == k.compare("class")) prof.class_words.push_back(one);
						else if (0 == k.compare("type")) prof.type_words.push_back(one);
						else if (0 == k.compare("control")) prof.control_words.push_back(one);
						else if (0 == k.compare("modifier")) prof.modifier_words.push_back(one);
						else if (0 == k.compare("name_first")) prof.name_first = atoi(one.c_str());
					}
					if (comma == std::string::npos) break;
					start = comma + 1;
				}
			}
		}
		if (!prof.lang.empty()) this->profiles[prof.lang] = prof;
	}
	in.close();
	return (int)this->profiles.size();
}

int Ccode_tree::parse_params(int fn, std::vector<CodeToken> &toks, size_t open_paren, CodeLangProfile &p)
{
	size_t i = open_paren + 1;
	int depth = 0;
	std::string last_type;

	while (i < toks.size())
	{
		CodeToken &t = toks[i];
		if (t.kind == code_punct && 0 == t.text.compare("(")) ++depth;
		else if (t.kind == code_punct && 0 == t.text.compare(")"))
		{
			if (0 == depth) return (int)i + 1;
			--depth;
		}
		else if (t.kind == code_punct && 0 == t.text.compare(",") && 0 == depth)
		{
			last_type.clear();
		}
		else if (t.kind == code_punct && 0 == t.text.compare("$") && 0 == depth &&
			i + 1 < toks.size() && toks[i + 1].kind == code_identifier)
		{
			this->add_item(fn, "Parameter", "$" + toks[i + 1].text, last_type, "", t.line, t.col);
			++i;
		}
		else if (t.kind == code_identifier && 0 == depth)
		{
			if (i + 2 < toks.size() && toks[i + 1].kind == code_punct &&
				0 == toks[i + 1].text.compare(":") &&
				(toks[i + 2].kind == code_identifier || toks[i + 2].kind == code_keyword))
			{
				this->add_item(fn, "Parameter", t.text, toks[i + 2].text, "", t.line, t.col);
				last_type = toks[i + 2].text;
				i += 2;
			}
			else if (i + 1 < toks.size() &&
				(toks[i + 1].kind == code_identifier || toks[i + 1].kind == code_keyword))
			{
				if (p.name_first)
				{
					this->add_item(fn, "Parameter", t.text, toks[i + 1].text, "", t.line, t.col);
					last_type = toks[i + 1].text;
				}
				else
				{
					this->add_item(fn, "Parameter", toks[i + 1].text, t.text, "", t.line, t.col);
					last_type = t.text;
				}
				++i;
			}
			else if (i + 1 < toks.size() && toks[i + 1].kind == code_punct &&
				(0 == toks[i + 1].text.compare(",") || 0 == toks[i + 1].text.compare(")")))
			{
				this->add_item(fn, "Parameter", t.text, last_type, "", t.line, t.col);
			}
		}
		++i;
	}
	return (int)toks.size();
}

//P103: scan a typedef declaration that starts at token index begin ("typedef").
//Returns the ';' index that terminates it (toks.size() when it is missing) and fills
//alias = declarator name and type = declaration type text. A balanced
//struct/class/union/enum body "{ ... }" is skipped; the alias is then the identifier
//after the closing '}', otherwise the last identifier before the ';'.
static size_t scan_typedef_decl(std::vector<CodeToken> &toks, size_t begin,
	std::string &alias, std::string &type)
{
	size_t i;
	size_t q;
	size_t last_ident = (size_t)-1;
	size_t first_after_body = (size_t)-1;
	size_t alias_index = (size_t)-1;
	size_t end = toks.size();
	int depth = 0;
	int saw_body = 0;
	std::vector<size_t> decl;//token indices of the declaration outside the body

	alias.clear();
	type.clear();
	for (i = begin + 1; i < toks.size(); ++i)
	{
		CodeToken &t = toks[i];

		if (t.kind == code_comment) continue;
		if (t.kind == code_punct && 0 == t.text.compare("{"))
		{
			if (0 == depth) saw_body = 1;
			++depth;
			continue;
		}
		if (t.kind == code_punct && 0 == t.text.compare("}"))
		{
			if (depth > 0) --depth;
			if (0 == depth) first_after_body = i + 1;
			continue;
		}
		if (depth > 0) continue;
		if (t.kind == code_punct && 0 == t.text.compare(";")) { end = i; break; }
		decl.push_back(i);
		if (t.kind == code_identifier) last_ident = i;
	}
	if (saw_body && first_after_body != (size_t)-1)
	{
		for (q = 0; q < decl.size(); ++q)
			if (decl[q] >= first_after_body && toks[decl[q]].kind == code_identifier)
				alias_index = decl[q];
	}
	if (alias_index == (size_t)-1) alias_index = last_ident;
	if (alias_index != (size_t)-1) alias = toks[alias_index].text;
	//type text: every declaration token before the alias; '*'/'&' stay attached
	for (q = 0; q < decl.size(); ++q)
	{
		CodeToken &t = toks[decl[q]];

		if (decl[q] == alias_index) continue;
		if (t.kind == code_punct || t.kind == code_operator) { type += t.text; continue; }
		if (!type.empty() && ' ' != type[type.size() - 1] && '*' != type[type.size() - 1] &&
			'&' != type[type.size() - 1]) type += ' ';
		type += t.text;
	}
	return end;
}

void Ccode_tree::build_braces(std::vector<CodeToken> &toks, CodeLangProfile &p)
{
	std::vector<int> scope;
	size_t i;

	scope.push_back(0);
	{
		int pending = -1;
		int go_group = 0;//Go var/const grouped declaration: depth of the enclosing ( ... )
		for (i = 0; i < toks.size(); ++i)
		{
			CodeToken &t = toks[i];
			size_t j;
			if (t.kind == code_comment)
			{
				this->add_item(scope.back(), "Comment", "", "", t.text, t.line, t.col);
				continue;
			}
			//Go var/const group parentheses are declaration syntax, not a block/function:
			//keep their inner lines on the normal name_first field rule and close cleanly.
			if (go_group > 0 && t.kind == code_punct)
			{
				if (0 == t.text.compare("(")) { ++go_group; continue; }
				if (0 == t.text.compare(")")) { --go_group; continue; }
			}
			if (t.kind == code_punct && 0 == t.text.compare("{"))
			{
				if (pending >= 0) { scope.push_back(pending); pending = -1; }
				continue;
			}
			if (t.kind == code_punct && 0 == t.text.compare("}"))
			{
				if (scope.size() > 1) scope.pop_back();
				pending = -1;
				continue;
			}
			if (t.kind == code_punct && 0 == t.text.compare(";"))
			{
				pending = -1;
				continue;
			}
			if (p.name_first && this->is_word(t, "package"))
			{
				while (i + 1 < toks.size() && !(this->in_list(toks[i + 1].text, p.class_words) ||
					this->is_word(toks[i + 1], "func") || this->is_word(toks[i + 1], "type") ||
					this->is_word(toks[i + 1], "var") || this->is_word(toks[i + 1], "const"))) ++i;
				continue;
			}
			if (t.kind == code_punct && 0 == t.text.compare("$") && i + 1 < toks.size() &&
				toks[i + 1].kind == code_identifier)
			{
				bool declaration = false;
				if (i > 0)
				{
					CodeToken &prev = toks[i - 1];
					if (prev.kind == code_punct && (0 == prev.text.compare(";") ||
						0 == prev.text.compare("{") || 0 == prev.text.compare("}"))) declaration = true;
					if (this->in_list(prev.text, p.modifier_words)) declaration = true;
				}
				if (i + 2 < toks.size() && toks[i + 2].kind == code_punct &&
					0 == toks[i + 2].text.compare("=")) declaration = true;
				if (declaration)
					this->add_item(scope.back(), "Variable", "$" + toks[i + 1].text, "", "", t.line, t.col);
				++i;
				continue;
			}
			//P103: typedef declaration -> Type node named by the alias; the balanced
			//struct/enum body form ("typedef struct { ... } Name;") is skipped here.
			//typedef is a C/C++ declaration word, only honored for those profiles.
			if ((0 == p.lang.compare("cpp") || 0 == p.lang.compare("c")) &&
				(t.kind == code_keyword || t.kind == code_identifier) && this->is_word(t, "typedef"))
			{
				std::string alias;
				std::string type;
				size_t end = scan_typedef_decl(toks, i, alias, type);

				if (!alias.empty())
					this->add_item(scope.back(), "Type", alias, type, "", t.line, t.col);
				i = (end < toks.size()) ? end : (toks.size() > 0 ? toks.size() - 1 : 0);
				continue;
			}
			//skip modifiers (public/private/static/...) to find the real construct
			j = i;
			while (j < toks.size() && this->in_list(toks[j].text, p.modifier_words)) ++j;
			//class/struct/interface/enum/namespace ...
			if (j < toks.size() && this->in_list(toks[j].text, p.class_words) &&
				(toks[j].kind == code_keyword || toks[j].kind == code_identifier))
			{
				size_t cj = j + 1;
				while (cj < toks.size() && toks[cj].kind == code_comment) ++cj;
				//P102: scoped enum "enum class Name" / "enum struct Name": the tree name is
				//the enum name after the class/struct marker, not the marker itself.
				if (this->is_word(toks[j], "enum") && cj < toks.size() &&
					(this->is_word(toks[cj], "class") || this->is_word(toks[cj], "struct")))
				{
					++cj;
					while (cj < toks.size() && toks[cj].kind == code_comment) ++cj;
				}
				if (cj < toks.size() && toks[cj].kind == code_identifier)
				{
					std::string kind = "Class";
					if (0 == toks[j].text.compare("struct")) kind = "Struct";
					else if (0 == toks[j].text.compare("interface")) kind = "Interface";
					else if (0 == toks[j].text.compare("enum")) kind = "Enum";
					else if (0 == toks[j].text.compare("namespace")) kind = "Namespace";
					else if (0 == toks[j].text.compare("trait")) kind = "Trait";
					else if (0 == toks[j].text.compare("impl")) kind = "Impl";
					else if (0 == toks[j].text.compare("type")) kind = "Type";
					int idx = this->add_item(scope.back(), kind.c_str(), toks[cj].text, toks[j].text, "", toks[j].line, toks[j].col);
					pending = idx;
					i = cj;
					continue;
				}
				continue;
			}
			//P102: enum body values: an identifier right after '{' or ',' inside an Enum
			//scope is an enum item; it becomes a Variable owned by the enum node.
			if (scope.back() >= 0 && this->items[(size_t)scope.back()].kind == "Enum" &&
				j < toks.size() && toks[j].kind == code_identifier &&
				!this->in_list(toks[j].text, p.class_words) && 0 != toks[j].text.compare("package"))
			{
				size_t prev = j;
				while (prev > 0 && toks[prev - 1].kind == code_comment) --prev;
				if (prev > 0 && toks[prev - 1].kind == code_punct &&
					(0 == toks[prev - 1].text.compare("{") || 0 == toks[prev - 1].text.compare(",")))
				{
					this->add_item(scope.back(), "Variable", toks[j].text,
						this->items[(size_t)scope.back()].name, "", toks[j].line, toks[j].col);
					continue;
				}
			}
			//function keyword: function/def/func/fn
			if (j < toks.size() && (this->is_word(toks[j], "function") || this->is_word(toks[j], "func") ||
				this->is_word(toks[j], "fn") || this->is_word(toks[j], "def")) &&
				(toks[j].kind == code_keyword || toks[j].kind == code_identifier))
			{
				size_t fj = j + 1;
				while (fj < toks.size() && toks[fj].kind == code_comment) ++fj;
				if (fj < toks.size() && toks[fj].kind == code_identifier)
				{
					int fn = this->add_item(scope.back(), "Function", toks[fj].text, toks[j].text, "", toks[j].line, toks[j].col);
					size_t k = fj + 1;
					while (k < toks.size() && toks[k].kind == code_comment) ++k;
					if (k < toks.size() && toks[k].kind == code_punct && 0 == toks[k].text.compare("("))
						k = (size_t)this->parse_params(fn, toks, k, p);
					pending = fn;
					i = (k > 0) ? k - 1 : fj;
					continue;
				}
				continue;
			}
			//JS/TS arrow function: const|let|var name = (params) => body / = param => body
			if (is_js_lang(p) && j < toks.size() && (this->is_word(toks[j], "const") ||
				this->is_word(toks[j], "let") || this->is_word(toks[j], "var")))
			{
				size_t name_index;
				size_t params_open;
				size_t single_param;
				size_t arrow_index;

				if (this->is_js_arrow(toks, j, p, name_index, params_open, single_param, arrow_index))
				{
					int fn = this->add_item(scope.back(), "Function", toks[name_index].text, "arrow", "",
						toks[j].line, toks[j].col);
					size_t body = arrow_index + 1;

					if (params_open > 0) this->parse_params(fn, toks, params_open, p);
					else if (single_param > 0)
						this->add_item(fn, "Parameter", toks[single_param].text, "", "",
							toks[single_param].line, toks[single_param].col);
					while (body < toks.size() && toks[body].kind == code_comment) ++body;
					pending = (body < toks.size() && toks[body].kind == code_punct &&
						0 == toks[body].text.compare("{")) ? fn : -1;
					i = arrow_index;
					continue;
				}
			}
			//identifier '(' inside a class-like scope: method / constructor / destructor
			if (j < toks.size() && toks[j].kind == code_identifier && j + 1 < toks.size() &&
				toks[j + 1].kind == code_punct && 0 == toks[j + 1].text.compare("("))
			{
				std::string pk = (scope.back() >= 0) ? this->items[(size_t)scope.back()].kind : "";
				if (pk == "Class" || pk == "Struct" || pk == "Interface" || pk == "Trait" ||
					pk == "Impl" || pk == "Type" || pk == "Enum")
				{
					std::string kind = "Function";
					std::string name = toks[j].text;
					std::string owner = this->items[(size_t)scope.back()].name;
					size_t prev = j;

					while (prev > 0 && toks[prev - 1].kind == code_comment) --prev;
					if (prev > 0 && (toks[prev - 1].kind == code_operator ||
						toks[prev - 1].kind == code_punct) && 0 == toks[prev - 1].text.compare("~"))
					{
						kind = "Destructor";
						name = "~" + name;
					}
					else if (!owner.empty() && 0 == name.compare(owner))
						kind = "Constructor";
					int fn = this->add_item(scope.back(), kind.c_str(), name, "", "", toks[j].line, toks[j].col);
					size_t k = (size_t)this->parse_params(fn, toks, j + 1, p);
					pending = fn;
					i = (k > 0) ? k - 1 : j;
					continue;
				}
			}
			//Go style var/const declaration: var|const name [type] [= value] (profile name_first)
			if (p.name_first && j < toks.size() && (this->is_word(toks[j], "var") ||
				this->is_word(toks[j], "const")))
			{
				size_t nj = j + 1;
				std::string vtype = this->is_word(toks[j], "var") ? "var" : "const";

				while (nj < toks.size() && toks[nj].kind == code_comment) ++nj;
				//Grouped declaration `var ( ... )` / `const ( ... )`: the parentheses are
				//declaration syntax, so enter the group context instead of a function/block.
				//Each inner line is then taken by the name_first field rule below.
				if (nj < toks.size() && toks[nj].kind == code_punct && 0 == toks[nj].text.compare("("))
				{
					go_group = 1;
					i = nj;
					continue;
				}
				if (nj < toks.size() && toks[nj].kind == code_identifier)
				{
					std::string vname = toks[nj].text;
					size_t vk = nj + 1;
					int vi;

					while (vk < toks.size() && toks[vk].kind == code_comment) ++vk;
					if (vk < toks.size() && this->is_type(toks[vk], p) &&
						!this->is_word(toks[vk], "var") && !this->is_word(toks[vk], "const"))
					{
						vtype = toks[vk].text;
						++vk;
						while (vk < toks.size() && toks[vk].kind == code_comment) ++vk;
					}
					vi = this->add_item(scope.back(), "Variable", vname, vtype, "", toks[j].line, toks[j].col);
					if (vk < toks.size() && toks[vk].kind == code_operator &&
						0 == toks[vk].text.compare("="))
					{
						std::string val;
						++vk;
						while (vk < toks.size() && !is_go_decl_end(toks[vk]))
						{
							if (!val.empty()) val += " ";
							val += toks[vk].text;
							++vk;
							if (val.size() > 60) break;
						}
						if (!val.empty()) this->items[(size_t)vi].value = val;
					}
					i = (vk > 0) ? vk - 1 : j;
					continue;
				}
				continue;
			}
			//Go style "name type" declaration (profile name_first)
			if (j + 1 < toks.size() && toks[j].kind == code_identifier &&
				(toks[j + 1].kind == code_identifier || toks[j + 1].kind == code_keyword))
			{
				CodeToken &name = toks[j];
				CodeToken &type = toks[j + 1];
				size_t nk = j + 2;
				bool terminator = (nk >= toks.size() ||
					(toks[nk].kind == code_punct && (0 == toks[nk].text.compare(";") || 0 == toks[nk].text.compare("}"))) ||
					toks[nk].kind == code_keyword || toks[nk].line > type.line);
				if (p.name_first && terminator)
				{
					this->add_item(scope.back(), "Variable", name.text, type.text, "", name.line, name.col);
					i = j + 1;
					continue;
				}
			}
			//Rust/Go style colon field: name : type
			if (j + 2 < toks.size() && toks[j].kind == code_identifier &&
				toks[j + 1].kind == code_punct && 0 == toks[j + 1].text.compare(":") &&
				!(toks[j + 2].kind == code_operator && 0 == toks[j + 2].text.compare("=")) &&
				(toks[j + 2].kind == code_identifier || this->is_type(toks[j + 2], p)))
			{
				this->add_item(scope.back(), "Variable", toks[j].text, toks[j + 2].text, "", toks[j].line, toks[j].col);
				i = j + 2;
				continue;
			}
			//Go short declaration: name := value
			if (j + 2 < toks.size() && toks[j].kind == code_identifier &&
				toks[j + 1].kind == code_punct && 0 == toks[j + 1].text.compare(":") &&
				toks[j + 2].kind == code_operator && 0 == toks[j + 2].text.compare("="))
			{
				int vi = this->add_item(scope.back(), "Variable", toks[j].text, "", "", toks[j].line, toks[j].col);
				size_t m = j + 3;
				std::string val;
				while (m < toks.size())
				{
					if (toks[m].kind == code_keyword || (toks[m].kind == code_punct &&
						(0 == toks[m].text.compare("}") || 0 == toks[m].text.compare(";")))) break;
					if (!val.empty()) val += " ";
					val += toks[m].text;
					if (val.size() > 60) break;
					++m;
				}
				if (!val.empty()) this->items[vi].value = val;
				i = (m > 0) ? m - 1 : j;
				continue;
			}
			//Go grouped name_first field whose type is followed by a signature, e.g.
			//`f func(int) int` inside var ( ... ); keep it a Variable, never a Function.
			if (go_group > 0 && p.name_first && j + 1 < toks.size() &&
				toks[j].kind == code_identifier &&
				(toks[j + 1].kind == code_identifier || toks[j + 1].kind == code_keyword))
			{
				this->add_item(scope.back(), "Variable", toks[j].text, toks[j + 1].text, "",
					toks[j].line, toks[j].col);
				i = j + 1;
				continue;
			}
			//skip modifiers already done: j is the declaration start
			if (j < toks.size() && j + 1 < toks.size() &&
				(this->is_type(toks[j], p) || toks[j].kind == code_identifier) &&
				toks[j + 1].kind == code_identifier)
			{
				CodeToken &type = toks[j];
				CodeToken &name = toks[j + 1];
				size_t k = j + 2;
				while (k < toks.size() && toks[k].kind == code_comment) ++k;
				//Inside a Go var/const group a `name func(...)` field is still a field,
				//never a function declaration.
				if (0 == go_group && k < toks.size() && toks[k].kind == code_punct &&
					0 == toks[k].text.compare("("))
				{
					int fn = this->add_item(scope.back(), "Function", name.text, type.text, "", name.line, name.col);
					k = (size_t)this->parse_params(fn, toks, k, p);
					pending = fn;
					i = (k > 0) ? k - 1 : j + 1;
					continue;
				}
				{
					int vi = this->add_item(scope.back(), "Variable", name.text, type.text, "", name.line, name.col);
					size_t m = j + 2;
					std::string val;
					while (m < toks.size() && !(toks[m].kind == code_punct && 0 == toks[m].text.compare(";")))
					{
						if (toks[m].kind == code_punct && 0 == toks[m].text.compare("="))
						{
							++m;
							while (m < toks.size() && !(toks[m].kind == code_punct && 0 == toks[m].text.compare(";")))
							{
								if (!val.empty()) val += " ";
								val += toks[m].text;
								if (val.size() > 60) break;
								++m;
							}
							break;
						}
						++m;
					}
					if (!val.empty()) this->items[vi].value = val;
					i = k - 1;
					continue;
				}
			}
			//control statements
			if (this->in_list(t.text, p.control_words))
			{
				int ci = this->add_item(scope.back(), "Control", t.text, "", "", t.line, t.col);
				pending = ci;
				continue;
			}
			//imports
			if (this->is_word(t, "import") || this->is_word(t, "include") || this->is_word(t, "require"))
			{
				if (i + 1 < toks.size())
					this->add_item(scope.back(), "Import", toks[i + 1].text, t.text, "", t.line, t.col);
				continue;
			}
		}
	}
}

int Ccode_tree::parse_py_params(int fn, std::vector<CodeToken> &toks, size_t open_paren)
{
	size_t i = open_paren + 1;

	while (i < toks.size())
	{
		CodeToken &t = toks[i];
		if (t.kind == code_punct && 0 == t.text.compare(")")) break;
		if (t.kind == code_identifier)
			this->add_item(fn, "Parameter", t.text, "", "", t.line, t.col);
		++i;
	}
	return (int)i + 1;
}

void Ccode_tree::build_indent(std::vector<CodeToken> &toks, CodeLangProfile &p)
{
	std::vector<int> scope;
	std::vector<int> decorators;
	size_t i;
	int level = 0;
	int pending = -1;

	scope.push_back(0);
	for (i = 0; i < toks.size(); ++i)
	{
		CodeToken &t = toks[i];
		if (t.kind == code_comment)
		{
			this->add_item(scope.back(), "Comment", "", "", t.text, t.line, t.col);
			continue;
		}
		if (t.kind == code_newline) continue;
		if (t.kind == code_indent)
		{
			++level;
			if (pending >= 0) { scope.push_back(pending); pending = -1; }
			else scope.push_back(scope.back());
			continue;
		}
		if (t.kind == code_dedent)
		{
			if (level > 0)
			{
				--level;
				if (scope.size() > 1) scope.pop_back();
			}
			pending = -1;
			continue;
		}
		//Python decorator: @name[.name][(args)] binds to the next class/def
		if (t.kind == code_punct && 0 == t.text.compare("@") && is_py_line_start(toks, i))
		{
			std::string dname = "@";
			std::string dargs;
			size_t d = i + 1;

			while (d < toks.size() && (toks[d].kind == code_identifier || toks[d].kind == code_keyword))
			{
				dname += toks[d].text;
				++d;
				if (d < toks.size() && toks[d].kind == code_punct && 0 == toks[d].text.compare("."))
				{
					dname += ".";
					++d;
					continue;
				}
				break;
			}
			if (dname.size() > 1 && d < toks.size() && toks[d].kind == code_punct &&
				0 == toks[d].text.compare("("))
			{
				int depth = 0;
				while (d < toks.size())
				{
					if (toks[d].kind == code_newline || toks[d].kind == code_indent ||
						toks[d].kind == code_dedent) break;
					if (toks[d].kind == code_punct && 0 == toks[d].text.compare("(")) ++depth;
					else if (toks[d].kind == code_punct && 0 == toks[d].text.compare(")")) --depth;
					if (!dargs.empty()) dargs += " ";
					dargs += toks[d].text;
					++d;
					if (0 == depth) break;
					if (dargs.size() > 60) break;
				}
			}
			if (dname.size() > 1)
				decorators.push_back(this->add_item(scope.back(), "Decorator", dname, "", dargs, t.line, t.col));
			i = (d > 0) ? d - 1 : i;
			continue;
		}
		if (this->is_word(t, "class"))
		{
			if (i + 1 < toks.size() && toks[i + 1].kind == code_identifier)
			{
				int cls = this->add_item(scope.back(), "Class", toks[i + 1].text, "class", "", t.line, t.col);
				this->bind_decorators(cls, decorators);
				pending = cls;
				++i;
			}
			continue;
		}
		if (this->is_word(t, "def"))
		{
			if (i + 1 < toks.size() && toks[i + 1].kind == code_identifier)
			{
				int fn = this->add_item(scope.back(), "Function", toks[i + 1].text, "def", "", t.line, t.col);
				this->bind_decorators(fn, decorators);
				size_t k = i + 2;
				if (k < toks.size() && toks[k].kind == code_punct && 0 == toks[k].text.compare("("))
					k = (size_t)this->parse_py_params(fn, toks, k);
				pending = fn;
				i = k - 1;
			}
			continue;
		}
		if (this->in_list(t.text, p.control_words))
		{
			pending = this->add_item(scope.back(), "Control", t.text, "", "", t.line, t.col);
			continue;
		}
		if (this->is_word(t, "import") || this->is_word(t, "from"))
		{
			if (i + 1 < toks.size()) this->add_item(scope.back(), "Import", toks[i + 1].text, t.text, "", t.line, t.col);
			continue;
		}
		if (t.kind == code_identifier && i + 1 < toks.size() && toks[i + 1].kind == code_operator &&
			0 == toks[i + 1].text.compare("="))
		{
			int vi = this->add_item(scope.back(), "Variable", t.text, "", "", t.line, t.col);
			size_t m = i + 2;
			std::string val;
			while (m < toks.size() && toks[m].kind != code_newline && toks[m].kind != code_indent &&
				toks[m].kind != code_dedent)
			{
				if (!val.empty()) val += " ";
				val += toks[m].text;
				if (val.size() > 60) break;
				++m;
			}
			if (!val.empty()) this->items[vi].value = val;
		}
	}
}

int Ccode_tree::build_tokens(std::vector<CodeToken> &toks, const std::string &lang)
{
	this->items.clear();
	this->language = lang;
	this->add_item(-1, "Module", "module", lang, "", 0, 0);
	{
		CodeLangProfile p;
		this->make_profile(lang, p);
		if (p.indent_family) this->build_indent(toks, p);
		else this->build_braces(toks, p);
	}
	return (int)this->items.size();
}

int Ccode_tree::build_file(char *path, char *lang)
{
	std::vector<CodeToken> toks;
	std::string detected;
	int n;

	if (nullptr == path) return -1;
	detected = this->detect_lang(path, (lang && '\0' != lang[0]) ? lang : "");
	{
		const char *profile_path = getenv("CODE_LANG_PROFILE");
		if (profile_path && '\0' != profile_path[0]) this->load_profiles(profile_path);
	}
	{
		const char *kdb = getenv("CODE_KDB");
		if (this->s_term.empty() && kdb && '\0' != kdb[0]) this->s_term = kdb;
		if (!this->s_term.empty()) this->lexer.knowledge.load((char *)this->s_term.c_str());
	}
	n = this->lexer.scan(path, toks);
	if (n < 0) return -1;
	this->build_tokens(toks, detected);
	return 0;
}

int Ccode_tree::find(const char *kind, const char *name, std::vector<int> &out)
{
	size_t i;

	out.clear();
	for (i = 0; i < this->items.size(); ++i)
	{
		if (kind && 0 != this->items[i].kind.compare(kind)) continue;
		if (name && 0 != this->items[i].name.compare(name)) continue;
		out.push_back((int)i);
	}
	return (int)out.size();
}

int Ccode_tree::find_all(const char *kind, std::vector<int> &out)
{
	return this->find(kind, nullptr, out);
}

int Ccode_tree::find_contains(const char *kind, const char *name, std::vector<int> &out)
{
	size_t i;

	out.clear();
	for (i = 0; i < this->items.size(); ++i)
	{
		if (kind && 0 != this->items[i].kind.compare(kind)) continue;
		if (name && std::string::npos == this->items[i].name.find(name)) continue;
		out.push_back((int)i);
	}
	return (int)out.size();
}

std::string Ccode_tree::path_of(int index)
{
	std::vector<int> chain;
	std::string path;
	int cur = index;
	size_t i;

	while (cur >= 0 && cur < (int)this->items.size())
	{
		chain.push_back(cur);
		cur = this->items[(size_t)cur].parent;
	}
	for (i = chain.size(); i > 0; --i)
	{
		CodeTreeItem &item = this->items[(size_t)chain[i - 1]];
		if (!path.empty()) path += "/";
		path += item.kind;
		if (!item.name.empty()) { path += " "; path += item.name; }
	}
	return path;
}

void Ccode_tree::traverse(std::vector<int> &order)
{
	std::vector<int> stack;

	order.clear();
	if (this->items.empty()) return;
	stack.push_back(0);
	while (!stack.empty())
	{
		int index = stack.back();
		size_t k;
		stack.pop_back();
		order.push_back(index);
		for (k = 0; k < this->items[(size_t)index].kids.size(); ++k)
			stack.push_back(this->items[(size_t)index].kids[this->items[(size_t)index].kids.size() - 1 - k]);
	}
}

int Ccode_tree::dump()
{
	std::vector<int> order;
	size_t i;

	this->traverse(order);
	for (i = 0; i < order.size(); ++i)
	{
		CodeTreeItem &item = this->items[(size_t)order[i]];
		int d;
		printf("%d", order[i]);
		for (d = 0; d < item.depth; ++d) printf("  ");
		printf("%s", item.kind.c_str());
		if (!item.name.empty()) printf(" %s", item.name.c_str());
		if (!item.type.empty()) printf(" : %s", item.type.c_str());
		if (!item.value.empty()) printf(" = %s", item.value.c_str());
		printf(" @%d:%d\n", item.line, item.col);
	}
	return (int)order.size();
}

int Ccode_tree::stats()
{
	std::vector<int> order;
	size_t i;
	int classes = 0;
	int functions = 0;
	int variables = 0;
	int parameters = 0;
	int controls = 0;
	int comments = 0;
	int imports = 0;
	int max_depth = 0;

	this->traverse(order);
	for (i = 0; i < order.size(); ++i)
	{
		CodeTreeItem &item = this->items[(size_t)order[i]];
		if (item.depth > max_depth) max_depth = item.depth;
		if (item.kind == "Class" || item.kind == "Struct" || item.kind == "Interface" ||
			item.kind == "Enum" || item.kind == "Trait" || item.kind == "Impl" || item.kind == "Type" ||
			item.kind == "Namespace") ++classes;
		else if (item.kind == "Function") ++functions;
		else if (item.kind == "Variable") ++variables;
		else if (item.kind == "Parameter") ++parameters;
		else if (item.kind == "Control") ++controls;
		else if (item.kind == "Comment") ++comments;
		else if (item.kind == "Import") ++imports;
	}
	printf("tree_language=%s tree_items=%d tree_classes=%d tree_functions=%d tree_variables=%d "
		"tree_parameters=%d tree_controls=%d tree_comments=%d tree_imports=%d tree_max_depth=%d\n",
		this->language.c_str(), (int)this->items.size(), classes, functions, variables, parameters,
		controls, comments, imports, max_depth);
	return (int)this->items.size();
}

static void json_escape(std::string &out, const std::string &in)
{
	size_t i;

	for (i = 0; i < in.size(); ++i)
	{
		char c = in[i];
		if (c == '"' || c == '\\') { out += '\\'; out += c; }
		else if (c == '\n') out += "\\n";
		else if (c == '\r') out += "\\r";
		else if (c == '\t') out += "\\t";
		else out += c;
	}
}

std::string Ccode_tree::to_json()
{
	std::string out = "{\"schema\":\"code_tree/1\",\"language\":\"";
	std::string tmp;
	size_t i;

	json_escape(out, this->language);
	out += "\",\"nodes\":[";
	for (i = 0; i < this->items.size(); ++i)
	{
		CodeTreeItem &item = this->items[i];
		if (i) out += ",";
		out += "{\"index\":" + std::to_string((long long)i);
		out += ",\"kind\":\""; json_escape(out, item.kind); out += "\"";
		out += ",\"name\":\""; json_escape(out, item.name); out += "\"";
		out += ",\"type\":\""; json_escape(out, item.type); out += "\"";
		out += ",\"value\":\""; json_escape(out, item.value); out += "\"";
		out += ",\"path\":\""; json_escape(out, this->path_of((int)i)); out += "\"";
		out += ",\"line\":" + std::to_string((long long)item.line);
		out += ",\"col\":" + std::to_string((long long)item.col);
		out += ",\"depth\":" + std::to_string((long long)item.depth);
		out += ",\"parent\":" + std::to_string((long long)item.parent);
		out += ",\"kids\":[";
		{
			size_t k;
			for (k = 0; k < item.kids.size(); ++k)
			{
				if (k) out += ",";
				out += std::to_string((long long)item.kids[k]);
			}
		}
		out += "]}";
	}
	(void)tmp;
	out += "]}";
	return out;
}

std::string Ccode_tree::to_json_hits(std::vector<int> &hits)
{
	std::string out = "{\"schema\":\"code_tree_hits/1\",\"hits\":[";
	size_t i;

	for (i = 0; i < hits.size(); ++i)
	{
		int index = hits[i];
		if (i) out += ",";
		out += "{\"index\":" + std::to_string((long long)index);
		if (index >= 0 && index < (int)this->items.size())
		{
			CodeTreeItem &item = this->items[(size_t)index];
			out += ",\"kind\":\""; json_escape(out, item.kind); out += "\"";
			out += ",\"name\":\""; json_escape(out, item.name); out += "\"";
			out += ",\"type\":\""; json_escape(out, item.type); out += "\"";
			out += ",\"path\":\""; json_escape(out, this->path_of(index)); out += "\"";
			out += ",\"line\":" + std::to_string((long long)item.line);
		}
		out += "}";
	}
	out += "]}";
	return out;
}

int Ccode_tree::export_json(char *path)
{
	std::string text;
	std::ofstream out;

	if (nullptr == path || '\0' == path[0]) return -1;
	text = this->to_json();
	out.open(path, std::ios::binary);
	if (!out.is_open())
	{
		printf("Error:can not create tree json:%s\n", path);
		return -1;
	}
	out << text;
	out.close();
	printf("tree_json=%s bytes=%u\n", path, (unsigned int)text.size());
	return 0;
}

int Ccode_tree::help()
{
	printf("Usage:code_cli.exe %s\n", CODE_TREE_HELP);
	printf("Usage:code_cli.exe %s\n", CODE_TREE_FIND_HELP);
	printf("Build a language independent code tree; tree_find queries the tree nodes.\n");
	printf("[arguments]\n");
	printf("  source_file  code file to parse, e.g. samples\\tree_sample.cpp\n");
	printf("  knowledge    lexer keyword table, e.g. knowledge\\cpp.kdb (default:CODE_KDB)\n");
	printf("  language     override detection:cpp|java|python|php|javascript|go|rust\n");
	printf("  json_out     optional code_tree/1 JSON output file\n");
	printf("  kind         node kind, e.g. Class|Function|Variable|Parameter\n");
	printf("  name         node name; exact match first, then substring (optional)\n");
	printf("[node kinds]\n");
	printf("  Module Class Struct Interface Enum Trait Impl Type Namespace\n");
	printf("  Function Constructor Destructor Variable Parameter Control Comment Import Block Decorator\n");
	printf("[examples]\n");
	printf("  code_cli.exe tree samples\\tree_sample.cpp knowledge\\cpp.kdb\n");
	printf("  code_cli.exe tree samples\\tree_sample.py knowledge\\py.kdb python out.json\n");
	printf("  code_cli.exe tree_find samples\\tree_sample.cpp knowledge\\cpp.kdb Function add\n");
	printf("  code_cli.exe tree_find samples\\tree_sample.cpp knowledge\\cpp.kdb Variable\n");
	printf("[environment]\n");
	printf("  CODE_KDB             default knowledge file\n");
	printf("  CODE_LANG_PROFILE    language profile file\n");
	printf("  CODE_TREE_FIND_MAX   keep at most N tree_find matches\n");
	printf("  CODE_TREE_FIND_JSON  write tree_find hits JSON to this path\n");
	printf("[output]\n");
	printf("  tree      : indented nodes + tree_language=... tree_items=... stats\n");
	printf("  tree_find : tree_match index= path= line= type= + tree_find=ok|none\n");
	printf("Exit:0=ok, 1=no match, bad arguments or IO error\n");
	printf("Help:code_cli.exe help | code_cli.exe help tree\n");
	return 0;
}

#ifndef CODE_TREE_TEST
#define CODE_TREE_TEST 0//1
#endif

#if CODE_TREE_TEST
static bool code_tree_is_help_word(const char *word)
{
	if (nullptr == word) return false;
	if (0 == strcmp(word, "help")) return true;
	if (0 == strcmp(word, "-h")) return true;
	if (0 == strcmp(word, "--help")) return true;
	if (0 == strcmp(word, "-help")) return true;
	if (0 == strcmp(word, "/?")) return true;
	return false;
}

int main(int argc, char *argv[])
{
	Ccode_tree tree;

	if (argc < 2 || code_tree_is_help_word(argv[1]))
	{
		printf("Usage:code_tree <source_file> [language]\n");
		printf("Example:code_tree ..\\..\\src\\code\\code_tree.cpp cpp\n");
		return tree.help();
	}
	if (tree.build_file(argv[1], argc > 2 ? argv[2] : nullptr) < 0)
	{
		printf("Hint:code_tree help\n");
		return -1;
	}
	tree.dump();
	tree.stats();
	return 0;
}
#endif
