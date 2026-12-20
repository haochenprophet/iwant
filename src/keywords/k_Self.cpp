#include "k_Self.h"
int CKSelf::my_init(void *p)
{
	this->name = "CSelf";
	this->alias = "Self";
	return 0;
}

CKSelf::CKSelf()
{
	this->my_init();
}

int CKSelf::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
