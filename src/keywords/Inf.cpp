#include "Inf.h"
int CInf::my_init(void *p)
{
	this->name = "CInf";
	this->alias = "Inf";
	return 0;
}

CInf::CInf()
{
	this->my_init();
}

int CInf::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
