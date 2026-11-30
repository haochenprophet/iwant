// harness_main.cpp - CLI harness for the interpret package.
// usage: interpret_cli.exe <run|eval|trace|status> ...
#include "interpret/interpret.h"
#include <cstdio>

int main(int argc, char *argv[])
{
	Cinterpret in;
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
