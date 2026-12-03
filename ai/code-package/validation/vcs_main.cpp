// vcs_main.cpp - standalone experiment CLI for the code package vcs (P171/P172)
// usage: code_vcs.exe [--machine] <subcommand> [args...]   (try: code_vcs.exe help)
// The validation harness (harness_main.cpp) wraps Ccode, so the first argument there is
// "vcs"; this main calls Ccode_vcs::run directly, giving a plain git-like command surface.
// Default output is the git style print layer (P172); --machine switches back to the
// validation machine lines.
#include "code_vcs.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

int main(int argc, char *argv[])
{
	std::vector<std::string> args;
	Ccode_vcs vcs;
	int i;

	vcs.gitfmt.enabled = true;
	for (i = 1; i < argc; ++i) args.push_back(argv[i]);
	args.clear();
	vcs.gitfmt.enabled = true;
	for (i = 1; i < argc; ++i)
	{
		if (0 == strcmp(argv[i], "--machine"))
		{
			vcs.gitfmt.enabled = false;
			continue;
		}
		if (0 == strcmp(argv[i], "--git"))
		{
			vcs.gitfmt.enabled = true;
			continue;
		}
		args.push_back(argv[i]);
	}
	if (args.empty())
	{
		printf("usage: code_vcs [--machine] <subcommand> [args...]\n");
		printf("try:   code_vcs help\n");
		return 2;
	}
	if (vcs.run(args) != 0) return 1;
	return 0;
}
