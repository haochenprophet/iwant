// Combined CLI for the net-class validation build.  Each package's real
// deal_cmd is exercised; argv[1] selects the package and the remaining
// arguments are forwarded unchanged.
#include "uri/uri.h"
#include "http/http.h"
#include "ftp/ftp.h"
#include "smtp/smtp.h"

#include <stdio.h>
#include <string.h>

static int run_result(Object &o)
{
	int ret = o.main_return_value;
	return ret < 0 ? 1 : ret;
}

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		fprintf(stderr, "usage: net_class_test <uri|http> <action> ...\n");
		return 2;
	}
	if (0 == strcmp(argv[1], "uri"))
	{
		Curi o;
		o.deal_cmd(argc - 1, argv + 1);
		return run_result(o);
	}
	if (0 == strcmp(argv[1], "http"))
	{
		Chttp o;
		o.deal_cmd(argc - 1, argv + 1);
		return run_result(o);
	}
	if (0 == strcmp(argv[1], "ftp"))
	{
		Cftp o;
		o.deal_cmd(argc - 1, argv + 1);
		return run_result(o);
	}
	if (0 == strcmp(argv[1], "smtp"))
	{
		Csmtp o;
		o.deal_cmd(argc - 1, argv + 1);
		return run_result(o);
	}
	fprintf(stderr, "error: unknown package: %s\n", argv[1]);
	return 2;
}
