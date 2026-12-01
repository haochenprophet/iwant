#ifndef CODE_VCS_HELP_H
#define CODE_VCS_HELP_H

#include <stddef.h>

namespace n_code_vcs {

	//Ccode_vcs help table (P142): data driven replacement of the 81 printf lines that
	//used to live in Ccode_vcs::cmd_help. One row per output line, carrying the frozen
	//"indent + command + description" text without the trailing newline; cmd_help prints
	//every row as "<row>\n" in table order, so every byte of `vcs help` stays identical.
	extern const char *const code_vcs_help_lines[];
	extern const size_t code_vcs_help_count;//row count of code_vcs_help_lines
}

using namespace n_code_vcs;

#endif
