#include "k_object.h"
int CKobject::my_init(void *p)
{
	this->name = "Cobject";
	this->alias = "object";
	return 0;
}

CKobject::CKobject()
{
	this->my_init();
}

int CKobject::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
