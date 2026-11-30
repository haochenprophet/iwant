// harness_main.cpp - CLI harness for the keywords package interpreter.
// usage: keywords_cli.exe <run|eval|trace|status> ...
#include "keywords/keywords.h"
#include <cstdio>

int main(int argc, char *argv[])
{
	Ckeywords in;
	int ret;

	if (argc < 2)
	{
		in.help();
		return 2;
	}
	ret = in.deal_cmd(argc, argv);
	if (in.main_return_value > 0) return 1;
	if (ret != 0) return 1;
	return 0;
}
