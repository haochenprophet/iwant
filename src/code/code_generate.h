#ifndef CODE_GENERATE_H
#define CODE_GENERATE_H

// Extended "formula" template family for Ccode-style code generation.
//
// The original Ccode formulas live in src/code/code.h (GLOBAL_CLASS_TEMP,
// G_CODE_*_PACKAGE, ...) and only emit the package glue (g_code.h/i/func.i).
// The class body itself comes from Cclass (src/class/class.cpp), which writes
// <tag>.h/.cpp from CLASS_H_TEMP/CLASS_CPP_TEMP (src/template/temp_def.h) and
// documents the template_spec grammar in src/syntax/syntax_def.h.  Cclass::create
// only substitutes [tag]/[TAG] today; member_list/func_list/base_list are
// declared but not populated (name-first style).  This header extends that
// intended grammar with executable formulas so a generator can fill them.
//
// This header keeps that grammar alive in the repository as pure macro
// formulas so a generator can expand them without depending on Object:
//   [tag]      lower-case class tag           [TAG]  upper-case tag
//   [pkg]      package name                    [PKG]  upper-case package
//   [base]     base class (default Object)     [members] [funcs]  generated text
//   [main]     generated test main body
//
// It is intentionally a standalone header: only the generator includes it.
// Extending the formulas here is the intended way to grow code generation
// (more members, methods, action tables, Makefiles, docs) without touching
// the Ccode command object.

// ---- per-class templates (with members/functions) -------------------------
#define CG_CLASS_H_TEMP \
"#ifndef [TAG]_H\n#define [TAG]_H\n\n#include \"object/object.h\"\n\nnamespace n_[tag] {\n\tclass C[tag] :public [base]\n\t{\n\tpublic:\n\t\tC[tag]();\n\t\t~C[tag]();\n\t\tint my_init(void *p=nullptr);\n\t\tsize_t my_size() {return sizeof(C[tag]); }\n[members]\n[funcs]\n\t};\n}\n\nusing namespace n_[tag];\n\n#endif\n"

#define CG_CLASS_CPP_TEMP \
"#include \"[tag].h\"\n\nint C[tag]::my_init(void *p)\n{\n\tthis->name = \"C[tag]\";\n\tthis->alias = \"[tag]\";\n\treturn 0;\n}\n\nC[tag]::C[tag]()\n{\n\tthis->my_init();\n[ctor_body]}\n\nC[tag]::~C[tag]()\n{\n\n}\n[method_defs]"

#define CG_MAIN_TEMP \
"\n#ifndef [TAG]_TEST\n#define [TAG]_TEST 0//1\n#endif\n\n#if [TAG]_TEST\n#include \"[pkg]/[pkg]_all_h_include.h\"\nint main(int argc, char *argv[])\n{\n[main]\treturn 0;\n}\n#endif\n"

// ---- package aggregate templates (same shape as GLOBAL_* in code.h) ------
#define CG_ALL_H_PACKAGE \
"#ifndef [PKG]_ALL_H_INCLUDE\n#define [PKG]_ALL_H_INCLUDE\n\n[includes]\n#endif\n"

#define CG_G_CODE_H_PACKAGE \
"#ifndef %s_G_CODE_H\n#define %s_G_CODE_H\n\t#include \"%s_all_h_include.h\"\n\tvoid %s_add_objects(Object *p);\n#endif\n"

#define CG_G_CODE_I_PACKAGE \
"#ifndef %s_G_CODE_I\n#define %s_G_CODE_I\n\t#include \"%s_all_h_include.h\"\n\n[globals]\n\t#include \"%s_g_code_func.i\"\n#endif\n"

#define CG_G_CODE_FUNC_I_PACKAGE \
"#ifndef %s_G_CODE_FUNC_I\n#define %s_G_CODE_FUNC_I\nnamespace n_%s {\nvoid %s_add_objects(Object *p)\n{\n[add_me]\n}\n}\n#endif\n"

// ---- package Makefile / action table skeletons ---------------------------
#define CG_MAKEFILE_PACKAGE \
"MK_TAG = [pkg]\n\nsource_code = *.cpp\n\nCFLAGS += \\\n\t-std=gnu++11 \\\n\t-o $(MK_TAG) $(source_code) \\\n\t-lpthread \\\n\t-I./ -I../\n\nall :\n\tg++ $(CFLAGS)\n\nclean :\n\trm -f $(MK_TAG) *.o *~ .*.swp\n"

#define CG_ACTION_H_PACKAGE \
"#ifndef [PKG]_ACTION_H\n#define [PKG]_ACTION_H\n\n#include \"action/action_type.h\"\n#include \"bit/bits_def.h\"\n\nnamespace n_[pkg] {\n\t// Bits 0..63 are the ACTION_T contract; add one row per action word.\n\tenum class [pkg]_action : ACTION_T\n\t{\n[action_bits]\n\t};\n}\n\n#endif\n"

#define CG_ACTION_I_PACKAGE \
"#ifndef [PKG]_ACTION_I\n#define [PKG]_ACTION_I\n\n#include \"[pkg]_action.h\"\n\nAction [pkg]_action[] = {\n[action_rows]\n\t{ 0, 0, EatcionRelation::none, nullptr, nullptr, nullptr },\n};\n\n#define [PKG]_ACTION_COUNT (sizeof([pkg]_action) / sizeof(Action))\n\n#endif\n"

#endif
