#include "k_Any.h"
int CKAny::my_init(void *p)
{
	this->name = "CAny";
	this->alias = "Any";
	return 0;
}

CKAny::CKAny()
{
	this->my_init();
}

int CKAny::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
