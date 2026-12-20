#include "k_Void.h"
int CKVoid::my_init(void *p)
{
	this->name = "CVoid";
	this->alias = "Void";
	return 0;
}

CKVoid::CKVoid()
{
	this->my_init();
}

int CKVoid::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
