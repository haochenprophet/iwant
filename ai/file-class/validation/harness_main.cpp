// 验证入口：直接驱动真实 Cfile::deal_cmd，退出码取 main_return_value。
#include <stdio.h>

#include "file.h"

int main(int argc, char* argv[])
{
	Cfile f;
	int ret;

	f.deal_cmd(argc,argv);
	if(f.error) fprintf(stderr,"Cfile::error=%d\n",f.error);
	ret=f.main_return_value;
	if(ret<0) ret=1;//process exit code must be 0..255 for cmd/bash
	return ret;
}
