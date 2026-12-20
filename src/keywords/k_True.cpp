#include "k_True.h"
int CKTrue::my_init(void *p)
{
	this->name = "CTrue";
	this->alias = "True";
	return 0;
}

CKTrue::CKTrue()
{
	this->my_init();
}

int CKTrue::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
