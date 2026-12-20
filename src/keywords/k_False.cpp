#include "k_False.h"
int CKFalse::my_init(void *p)
{
	this->name = "CFalse";
	this->alias = "False";
	return 0;
}

CKFalse::CKFalse()
{
	this->my_init();
}

int CKFalse::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
