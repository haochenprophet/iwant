#include "k_file.h"
int CKfile::my_init(void *p)
{
	this->name = "Cfile";
	this->alias = "file";
	return 0;
}

CKfile::CKfile()
{
	this->my_init();
}

int CKfile::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
