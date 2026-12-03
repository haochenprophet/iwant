// path_cli.exe: independent command object for the path package (round 9).
#include "path/path.h"

#include <stdio.h>

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		printf("usage: path_cli <action> <path> [second] [--windows|--posix] [--ci]\n");
		printf("example: path_cli normalize \"C:/a/../b\"\n");
		return 2;
	}
	{
		Cpath p;

		if (p.deal_cmd(argc, argv) != 0) return 1;
		{
			int ret = p.main_return_value;

			return ret < 0 ? 1 : ret;
		}
	}
}
