#include "k__encode.h"
int CK_encode::my_init(void *p)
{
	this->name = "C_encode";
	this->alias = "@encode";
	return 0;
}

CK_encode::CK_encode()
{
	this->my_init();
}

int CK_encode::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
