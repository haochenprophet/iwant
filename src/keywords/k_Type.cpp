#include "k_Type.h"
int CKType::my_init(void *p)
{
	this->name = "CType";
	this->alias = "Type";
	return 0;
}

CKType::CKType()
{
	this->my_init();
}

int CKType::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
