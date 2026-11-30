#ifndef CODE_H
#define CODE_H

#include "file/file.h"
#include "path/path.h"
#include "code_action.h"
#include "code_knowledge.h"
#include "code_lexer.h"
#include "code_parser.h"
#include "code_store.h"
#include "code_semantic.h"
#include "code_ir.h"
#include "code_gen.h"
#include "code_verify.h"
#include "code_debug.h"
#include "code_selfgen.h"
#include "code_repair.h"
#include "code_actiongen.h"
#include "code_scan.h"
#include "code_optimize.h"
#include "code_tree.h"
#include "code_vcs.h"

#define GLOBAL_CLASS "global_class"
#define GLOBAL_CODE "g_code" //global_code
#define GLOBAL_CODE_H "g_code.h"
#define GLOBAL_CODE_I "g_code.i" //include file
#define GLOBAL_CODE_FUNC_I "g_code_func.i" //include function file
#define GLOBAL_CODE_FUNC_I_PACKAGE "%s_g_code_func.i"
#define EXTERN_KEYWOED "\textern\t"
//default pacakage
#define G_CODE_H_DEFINE "#ifndef G_CODE_H\n#define G_CODE_H\n"
#define G_CODE_I_DEFINE "#ifndef G_CODE_I\n#define G_CODE_I\n"
#define G_CODE_FUNC_I_DEFINE "#ifndef G_CODE_FUNC_I\n#define G_CODE_FUNC_I\n"
#define G_CODE_ALL_H "\t#include \"all/all_h_include.h\"\n"
#define G_CODE_ADD_OBJECT "void add_objects(Object *p)\n{\n"
#define G_CODE_ADD_OBJECT_H "\tvoid add_objects(Object *p);\n"
//set_package
#define G_CODE_H_DEFINE_PACKAGE "#ifndef %s_G_CODE_H\n#define %s_G_CODE_H\n"
#define G_CODE_I_DEFINE_PACKAGE "#ifndef %s_G_CODE_I\n#define %s_G_CODE_I\n"
#define G_CODE_FUNC_I_DEFINE_PACKAGE "#ifndef %s_G_CODE_FUNC_I\n#define %s_G_CODE_FUNC_I\n"
#define G_CODE_ALL_H_PACKAGE "\t#include \"%s_all_h_include.h\"\n"
#define G_CODE_ADD_OBJECT_PACKAGE "void %s_add_objects(Object *p)\n{\n"
#define G_CODE_ADD_OBJECT_H_PACKAGE "\tvoid %s_add_objects(Object *p);\n"


#define CODE_BUF_LEN (4*1024)//4k 1 memory page
//data driven CLI help: every line is "help <topic> <priority> <body...>"
#define CODE_HELP_FILE_ENV "CODE_HELP_FILE"
#define CODE_HELP_FILE_DEFAULT "knowledge/help_text.kdb"
#include <string>
#include <vector>

namespace n_code {

	class Ccode :public Object
	{
	public:
		string * sp; //string point
		string se;//string extern
		string st;//string template
		string s_cpp_tag;// = ".cpp";
		string s_cpp_rep;// = " ";//not empty, can use space
		Cfile file_h;
		Cfile file_cpp;
		Cfile file_func;//function
		char *code_buf;
		string s_kdb;//code knowledge file (.kdb)
		string s_source;//source file for tokenize/parse
		string s_mode;//store sub command: export
		string s_out;//gen output file
		string s_style;//gen style: 0=parenthesize all, 1=minimal
		string s_extra;//opt second CLI option: --rules=.. / --range=..
		std::vector<std::string> s_args;//vcs sub command arguments (argv[2..])
	public:
		Ccode();
		~Ccode();
		int my_init(void *p=nullptr);
		int init_file(char * url=nullptr);//url point target path
		int set_package_action(void *p = nullptr);
		int create_action(void *p);
		int func(void *p = nullptr);
		int create(char * cp);//cp point class name
		void create_head();
		void create_tail();
		int create_cmd(int argc, char *argv[]);
		int deal_cmd(int argc, char *argv[]);
		int do_action(void *a = nullptr);
		int knowledge_cmd();
		int tokenize_cmd();
		int parse_cmd();
		int store_cmd();
		int check_cmd();
		int ir_cmd();
		int gen_cmd();
		int verify_cmd();
		int debug_cmd();
		int selfhost_cmd();
		int repair_cmd();
		int actiongen_cmd();
		int scan_cmd();
		int opt_cmd();
		int tree_cmd();
		int tree_find_cmd();
		int vcs_cmd();
		int vcs_help();
		int intel_help(const char *topic);//print data driven help bodies for topic, return printed count
		int intel_help_json(const char *topic);//print data driven help as one line JSON, return printed count
		int tree_help();
		int help(void *p = nullptr);
	};
}

using namespace n_code;

#endif
