// harness_main.cpp - CLI harness for src/code intelligence actions
// usage: code_cli.exe <lang|tokenize|parse> [args...]
#include "code.h"
#include <cstdio>

int main(int argc, char *argv[])
{
	Ccode c;
	int ret;

	if (argc < 2)
	{
		printf("usage: code_cli <lang|tokenize|parse> [source] [knowledge.kdb]\n");
		return 2;
	}
	ret = c.deal_cmd(argc, argv);
	if (c.main_return_value > 0) return c.main_return_value > 255 ? 1 : c.main_return_value;
	if (c.main_return_value < 0) return 1;
	return ret < 0 ? 1 : 0;
}
