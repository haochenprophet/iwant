#ifndef CLASS_H
#define CLASS_H

#include "file/file.h"
/*
keyword:  class

 [template_spec]
 class [decl_spec] tag [: base_list ]
{
	[member_list]
	[func_list]
} [declarators];
[ class ] tag declarators;
*/
namespace n_class {
	class Cclass :public Cfile
	{
	public:
		string template_spec;
		string decl_spec;
		string tag;
		string declarators;
		std::list<string *> base_list;//base class list

		std::list<string *> member_list;//base class list
		std::list<string *> func_list;//base class list

		string cpp_temp;
		string class_name;//parsed tag
		string base_spec;//parsed base_list text ("public Object")
		string member_text;//generated member declarations
		string func_text;//generated method declarations
		string ctor_inits;//generated constructor initializers
		string method_defs;//generated method definitions
	public:
		Cclass();
		Cclass(string tag);
		~Cclass();

		int my_init(void *p=nullptr);
		int func(void *p=nullptr);
		int create(void *p);//Cclass *p
		int is_spec(const char *s) const;//true for "class X : base { ... }"
		int create_spec(const char *spec);//parse spec and fill temp/cpp_temp
		int write_spec_files();//write <class_name>.h/.cpp if missing
		int deal_cmd(int argc, char *argv[]);
	};

}
using namespace n_class;

#endif
