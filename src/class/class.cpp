#include "class.h"
#include <cstring>
#include <iostream>
#include "template/temp_def.h"
#include "syntax/syntax_def.h"
#include <algorithm>
#include <vector>

REGISTER_OBJECT_CLASS(Cclass)//Round 005: constructible by name

// ---------------- small string helpers (generation only) -------------------
static std::string class_trim(const std::string &s)
{
	size_t b = s.find_first_not_of(" \t\r\n");
	size_t e = s.find_last_not_of(" \t\r\n");

	if (b == std::string::npos) return std::string();
	return s.substr(b, e - b + 1);
}

static void class_replace_all(std::string &s, const std::string &from, const std::string &to)
{
	size_t pos = 0;

	if (from.empty()) return;
	while ((pos = s.find(from, pos)) != std::string::npos)
	{
		s.replace(pos, from.size(), to);
		pos += to.size();
	}
}

static std::string class_upper(const std::string &s)
{
	std::string out = s;

	for (size_t i = 0; i < out.size(); ++i)
	{
		if (out[i] >= 'a' && out[i] <= 'z') out[i] = (char)(out[i] - 'a' + 'A');
	}
	return out;
}

static bool class_is_ident_char(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
		(c >= '0' && c <= '9') || c == '_';
}

static std::string class_last_identifier(const std::string &s)
{
	size_t end = s.size();
	std::string out;

	while (end > 0 && !class_is_ident_char(s[end - 1])) --end;
	while (end > 0 && class_is_ident_char(s[end - 1])) --end;
	out = s.substr(end, s.size() - end);
	return out;
}

// Split "int x" into type/name; keeps arrays/pointers in the type text.
static void class_field_parts(const std::string &decl, std::string &type, std::string &name)
{
	size_t eq = decl.find('=');
	std::string left = class_trim(eq == std::string::npos ? decl : decl.substr(0, eq));

	name = class_last_identifier(left);
	if (name.empty())
	{
		type = left;
		return;
	}
	{
		size_t pos = left.rfind(name);
		type = class_trim(left.substr(0, pos));
	}
}

static bool class_is_fundamental(const std::string &type)
{
	std::string t = type;
	size_t i;
	static const char *names[] = {"bool", "char", "short", "int", "long", "float",
		"double", "size_t", "unsigned", "signed", "void", nullptr};

	while (!t.empty() && (t[0] == ' ' || t[0] == '\t')) t.erase(0, 1);
	while (!t.empty() && (t[t.size() - 1] == ' ' || t[t.size() - 1] == '\t')) t.resize(t.size() - 1);
	if (t.find("[") != std::string::npos) return false;
	if (t.find("::") != std::string::npos && t.find("*") == std::string::npos) return false;
	if (t.find("*") != std::string::npos) return true;//pointer/null
	for (i = 0; names[i] != nullptr; ++i)
	{
		if (t.find(names[i]) != std::string::npos) return true;
	}
	return false;
}

static std::string class_field_default(const std::string &type)
{
	if (type.find("[") != std::string::npos) return "";//array: no ctor assignment
	if (type.find("string") != std::string::npos) return "\"\"";
	if (class_is_fundamental(type)) return "0";
	return "";//class/vector/other: default-constructed by the member itself
}

// One class-body statement: field or method (optionally with an inline body).
static void class_emit_member(const std::string &decl, const std::string &inline_body,
	std::string &members, std::string &funcs, std::string &ctor_inits, std::string &method_defs,
	const std::string &tag)
{
	std::string d = class_trim(decl);
	size_t lp;
	size_t rp;

	if (d.empty()) return;
	lp = d.find('(');
	if (lp == std::string::npos)
	{
		std::string type;
		std::string name;
		std::string value;
		std::string decl_text = d + ";";
		size_t eq = d.find('=');

		class_field_parts(d, type, name);
		if (name.empty()) return;
		if (eq != std::string::npos) value = class_trim(d.substr(eq + 1));
		if (value.empty()) value = class_field_default(type);
		members += "\t\t" + decl_text + "\n";
		if (!value.empty()) ctor_inits += "\tthis->" + name + " = " + value + ";\n";
		return;
	}
	rp = d.find(')', lp);
	if (rp == std::string::npos) return;
	{
		std::string before = class_trim(d.substr(0, lp));
		std::string params = d.substr(lp + 1, rp - lp - 1);
		std::string name = class_last_identifier(before);
		std::string ret = before;
		std::string body = class_trim(inline_body);
		std::string cpp_params;
		size_t pos;
		bool first_param = true;

		if (name.empty()) return;
		if (!name.empty() && name[0] == '~') return;//no destructor generation
		if (name == tag || name == "C" + tag) return;//no constructor generation
		pos = before.rfind(name);
		if (pos != std::string::npos) ret = class_trim(before.substr(0, pos));
		if (ret.empty()) ret = "int";
		{
			size_t b = 0;

			while (b <= params.size())
			{
				size_t comma = params.find(',', b);
				std::string one = class_trim(params.substr(b, comma == std::string::npos ? std::string::npos : comma - b));
				size_t eq = one.find('=');

				if (eq != std::string::npos) one = class_trim(one.substr(0, eq));
				if (!one.empty())
				{
					cpp_params += (first_param ? "" : ", ") + one;
					first_param = false;
				}
				if (comma == std::string::npos) break;
				b = comma + 1;
			}
		}
		funcs += "\t\t" + d + ";\n";
		if (body.empty())
		{
			if (ret != "void") body = "return 0;";
		}
		class_replace_all(body, "\n", "\n\t");
		method_defs += "\n" + ret + " C" + tag + "::" + name + "(" + cpp_params + ")\n{\n\t" + body + "\n}\n";
	}
}

int Cclass::my_init(void *p)
{
	this->name = "Cclass";
	this->alias = "class";
	this->syntax = CLASS_SYNTAX;
	this->temp = CLASS_H_TEMP;
	this->cpp_temp=CLASS_CPP_TEMP;
	this->s_tag="[tag]";
	return 0;
}

Cclass::Cclass()
{
	this->my_init();
}

Cclass::Cclass(string tag)
{
	this->my_init();
	this->tag = tag;

}

Cclass::~Cclass()
{
	this->base_list.clear();
	this->member_list.clear();
	this->func_list.clear();
}


int Cclass::func(void *p)
{
	std::cout << this->syntax;
	return 0;
}

int Cclass::create(void *p)
{
	if (!p) return -1;
	char * str_class =(char *)p;
	if(false==this->is_definable(str_class)) return -1;
	this->s_rep=str_class;
	this->replace_temp(1);
	this->s_replace(&this->cpp_temp,&this->s_tag,&this->s_rep);
	return 0;
}

int Cclass::is_spec(const char *s) const
{
	if (s == nullptr) return 0;
	if (strchr(s, '{') == nullptr || strchr(s, '}') == nullptr) return 0;
	return 1;
}

int Cclass::create_spec(const char *spec)
{
	std::string text(spec);
	size_t lb = text.find('{');
	size_t rb = text.rfind('}');
	std::string head;
	std::string body;
	std::string name_part;
	std::string base_part;
	std::string members;
	std::string funcs;
	std::string ctor_inits;
	std::string method_defs;
	size_t depth = 0;
	std::string decl;
	std::string inline_body;

	if (spec == nullptr || lb == std::string::npos || rb == std::string::npos || rb <= lb) return -1;
	head = class_trim(text.substr(0, lb));
	if (head.compare(0, 8, "template") == 0) return -1;//template classes not supported
	if (head.compare(0, 6, "class ") == 0) head = class_trim(head.substr(6));
	else if (head.compare(0, 7, "struct ") == 0) head = class_trim(head.substr(7));
	{
		size_t colon = head.find(':');

		if (colon == std::string::npos)
		{
			name_part = head;
			base_part = "public Object";
		}
		else
		{
			name_part = class_trim(head.substr(0, colon));
			base_part = class_trim(head.substr(colon + 1));
		}
	}
	this->class_name = class_last_identifier(name_part);
	this->tag = this->class_name;
	if (this->class_name.empty()) return -1;
	if (base_part.empty()) base_part = "public Object";
	if (base_part.compare(0, 6, "public") != 0 && base_part.compare(0, 9, "protected") != 0 &&
		base_part.compare(0, 7, "private") != 0)
	{
		std::string joined;

		while (!base_part.empty())
		{
			size_t comma = base_part.find(',');
			std::string one = class_trim(base_part.substr(0, comma));

			if (!one.empty()) joined += (joined.empty() ? "" : ", ") + std::string("public ") + one;
			if (comma == std::string::npos) break;
			base_part = class_trim(base_part.substr(comma + 1));
		}
		base_part = joined;
	}
	this->base_spec = base_part;

	body = text.substr(lb + 1, rb - lb - 1);
	// Split top-level statements on ';'. Method bodies keep their own braces and
	// are captured as inline_body (their ';' does not terminate the declaration).
	for (size_t i = 0; i < body.size(); ++i)
	{
		char c = body[i];

		if (c == '(') ++depth;
		else if (c == ')' && depth > 0) --depth;
		if (c == '{')
		{
			size_t bdepth = 1;
			size_t j = i + 1;

			while (j < body.size() && bdepth > 0)
			{
				if (body[j] == '{') ++bdepth;
				else if (body[j] == '}') --bdepth;
				++j;
			}
			inline_body = body.substr(i + 1, (j > i + 1 ? j - 1 : i + 1) - (i + 1));
			if (j < body.size() && body[j] == ';') ++j;
			class_emit_member(decl, inline_body, members, funcs, ctor_inits, method_defs, this->class_name);
			decl.clear();
			inline_body.clear();
			i = j - 1;
			continue;
		}
		if (c == ';' && depth == 0)
		{
			class_emit_member(decl, std::string(), members, funcs, ctor_inits, method_defs, this->class_name);
			decl.clear();
			continue;
		}
		decl += c;
	}
	class_emit_member(decl, inline_body, members, funcs, ctor_inits, method_defs, this->class_name);

	this->member_text = members;
	this->func_text = funcs;
	this->ctor_inits = ctor_inits;
	this->method_defs = method_defs;
	this->member_list.clear();
	this->func_list.clear();
	this->base_list.clear();
	if (spec == nullptr) return -1;
	this->temp = CLASS_H_TEMP_SPEC;
	this->cpp_temp = CLASS_CPP_TEMP_SPEC;
	{
		std::string upper_tag = class_upper(this->class_name);

		class_replace_all(this->temp, "[TAG]", upper_tag);
		class_replace_all(this->temp, "[tag]", this->class_name);
	}
	class_replace_all(this->temp, "[base_spec]", this->base_spec);
	class_replace_all(this->temp, "[members]", this->member_text);
	class_replace_all(this->temp, "[funcs]", this->func_text);
	{
		std::string upper_tag = class_upper(this->class_name);

		class_replace_all(this->cpp_temp, "[tag]", this->class_name);
		class_replace_all(this->cpp_temp, "[TAG]", upper_tag);
	}
	class_replace_all(this->cpp_temp, "[ctor_inits]", this->ctor_inits);
	class_replace_all(this->cpp_temp, "[method_defs]", this->method_defs);
	return 0;
}

int Cclass::write_spec_files()
{
	if (this->class_name.empty()) return -1;
	this->f_name = this->class_name + ".h";
	if (0 == this->is_exist())
	{
		this->f_append((char *)this->temp.c_str());
	}
	this->f_name = this->class_name + ".cpp";
	if (0 == this->is_exist())
	{
		this->f_append((char *)this->cpp_temp.c_str());
	}
	return 0;
}

int Cclass::deal_cmd(int argc, char *argv[])
{

	do{
		argc--;
		//AT_LINE std::cout<<"argv["<<argc<<"]="<<argv[argc]<<endl;//list all command line
		if(argc<1)	break;

		if (this->is_spec(argv[argc]))
		{
			if (0 == this->create_spec(argv[argc])) this->write_spec_files();
			continue;
		}

		if(this->create((void *)argv[argc])) continue;//creat h cpp temp

		this->f_name=argv[argc];
		this->f_name+=".h";
		if(0==this->is_exist())
		{
			this->f_append((char *)this->temp.c_str());
		}

		this->f_name=argv[argc];
		this->f_name+=".cpp";
		if(0==this->is_exist())
		{
			this->f_append((char *)this->cpp_temp.c_str());
		}

	}while(argc>0);
	return -1;
}

#ifndef CLASS_TEST
#define CLASS_TEST 0//1
#endif

#if CLASS_TEST
#include "all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "CLASS_TEST\n\n";

	Cclass c;
	c.deal_cmd(argc,argv);
	return 0;
}
#endif
