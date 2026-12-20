#include "k_Nil.h"
int CKNil::my_init(void *p)
{
	this->name = "CNil";
	this->alias = "Nil";
	return 0;
}

CKNil::CKNil()
{
	this->my_init();
}

int CKNil::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
