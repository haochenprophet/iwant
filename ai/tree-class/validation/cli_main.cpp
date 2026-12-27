// tree_cli: independent command object for the tree package (round 11).
#include "tree/tree.h"

#include <stdio.h>

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		printf("usage: tree_cli <action> [args] [--file <db>] [--recursive]\n");
		printf("example: tree_cli add-root 10 \"root label\" --file tree.db\n");
		return 2;
	}
	{
		Ctree c;

		if (c.deal_cmd(argc, argv) != 0) return 1;
		{
			int ret = c.main_return_value;

			return ret < 0 ? 1 : ret;
		}
	}
}
