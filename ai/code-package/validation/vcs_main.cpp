// vcs_main.cpp - standalone experiment CLI for the code package vcs (P171)
// usage: code_vcs.exe <subcommand> [args...]   (try: code_vcs.exe help)
// The validation harness (harness_main.cpp) wraps Ccode, so the first argument there is
// "vcs"; this main calls Ccode_vcs::run directly, giving a plain git-like command surface.
#include "code_vcs.h"

#include <cstdio>
#include <string>
#include <vector>

int main(int argc, char *argv[])
{
	std::vector<std::string> args;
	int i;

	if (argc < 2)
	{
		printf("usage: code_vcs <subcommand> [args...]\n");
		printf("try:   code_vcs help\n");
		return 2;
	}
	for (i = 1; i < argc; ++i) args.push_back(argv[i]);
	if (Ccode_vcs().run(args) != 0) return 1;
	return 0;
}
