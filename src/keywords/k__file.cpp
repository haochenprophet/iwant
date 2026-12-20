#include "k__file.h"
int CK_file::my_init(void *p)
{
	this->name = "C_file";
	this->alias = "#file";
	return 0;
}

CK_file::CK_file()
{
	this->my_init();
}

int CK_file::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
