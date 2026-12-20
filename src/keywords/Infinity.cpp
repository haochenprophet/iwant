#include "Infinity.h"
int CInfinity::my_init(void *p)
{
	this->name = "CInfinity";
	this->alias = "Infinity";
	return 0;
}

CInfinity::CInfinity()
{
	this->my_init();
}

int CInfinity::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
