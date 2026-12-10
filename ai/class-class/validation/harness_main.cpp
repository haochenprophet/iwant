// Validation harness for the Cclass template engine (tag mode + template_spec mode).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <fstream>
#include <iostream>
#include <direct.h>
#include <process.h>

#include "class/class.h"

static int g_pass = 0;
static int g_fail = 0;

static void check(const char *name, bool ok)
{
	if (ok) { ++g_pass; printf("PASS  %s\n", name); }
	else { ++g_fail; printf("FAIL  %s\n", name); }
}

static std::string read_text(const char *path)
{
	std::ifstream in(path, std::ios::binary);
	std::string out;

	if (!in.is_open()) return out;
	out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
	return out;
}

static bool has(const std::string &text, const char *needle)
{
	return text.find(needle) != std::string::npos;
}

int main()
{
	char temp[512];
	std::string dir;
	std::string spec;
	std::string spec2;
	std::string spec3;
	std::string spec4;
	std::string header;
	std::string cpp;

	snprintf(temp, sizeof(temp), "%s\\classgen_%d", getenv("TEMP") ? getenv("TEMP") : ".", (int)_getpid());
	_mkdir(temp);
	_chdir(temp);

	// 1) tag mode: same behavior as batch/code.exe `code class demo`
	{
		char *argv[] = { (char *)"class", (char *)"demo" };

		Cclass c;
		c.deal_cmd(2, argv);
		check("tag .h exists", read_text("demo.h").empty() == false);
		header = read_text("demo.h");
		cpp = read_text("demo.cpp");
		check("tag class", has(header, "class Cdemo :public Object"));
		check("tag alias", has(cpp, "this->alias = \"demo\""));
	}

	// 2) template_spec mode: base + fields + methods
	{
		spec = "class widget : public Object { int x; double price = 1.5; int get(int v); void reset(); }";
		char *argv[] = { (char *)"class", (char *)spec.c_str() };

		Cclass c;
		c.deal_cmd(2, argv);
		header = read_text("widget.h");
		cpp = read_text("widget.cpp");
		check("spec .h exists", header.empty() == false);
		check("spec class/base", has(header, "class Cwidget :public Object"));
		check("spec member field", has(header, "int x;") && has(header, "double price = 1.5;"));
		check("spec method decl", has(header, "int get(int v);") && has(header, "void reset();"));
		check("spec ctor init", has(cpp, "this->x = 0;") && has(cpp, "this->price = 1.5;"));
		check("spec method def", has(cpp, "int Cwidget::get(int v)") && has(cpp, "void Cwidget::reset()"));
	}

	// 3) inline method body
	{
		spec2 = "class node : Object { int id; int get() { return this->id; } }";
		char *argv[] = { (char *)"class", (char *)spec2.c_str() };

		Cclass c;
		c.deal_cmd(2, argv);
		cpp = read_text("node.cpp");
		check("inline body", has(cpp, "return this->id;"));
		check("inline class", has(read_text("node.h"), "class Cnode :public Object"));
	}

	// 4) multiple bases
	{
		spec3 = "class item : Cfile, CmyMemory { int id; }";
		char *argv[] = { (char *)"class", (char *)spec3.c_str() };

		Cclass c;
		c.deal_cmd(2, argv);
		check("multi base", has(read_text("item.h"), "class Citem :public Cfile, public CmyMemory"));
	}

	// 5) idempotent: an existing widget.h is not overwritten
	{
		spec4 = "class widget : public Object { int y; }";
		char *argv[] = { (char *)"class", (char *)spec4.c_str() };

		Cclass c;
		c.deal_cmd(2, argv);
		header = read_text("widget.h");
		check("idempotent header", has(header, "int x;") && !has(header, "int y;"));
	}

	printf("CLASSGEN pass=%d fail=%d\n", g_pass, g_fail);
	return g_fail == 0 ? 0 : 1;
}
