#include "k_None.h"
int CKNone::my_init(void *p)
{
	this->name = "CNone";
	this->alias = "None";
	return 0;
}

CKNone::CKNone()
{
	this->my_init();
}

int CKNone::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
