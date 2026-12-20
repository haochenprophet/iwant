#include "k__finally.h"
int CK_finally::my_init(void *p)
{
	this->name = "C_finally";
	this->alias = "@finally";
	return 0;
}

CK_finally::CK_finally()
{
	this->my_init();
}

int CK_finally::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
