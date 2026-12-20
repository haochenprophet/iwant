#include "k_Never.h"
int CKNever::my_init(void *p)
{
	this->name = "CNever";
	this->alias = "Never";
	return 0;
}

CKNever::CKNever()
{
	this->my_init();
}

int CKNever::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
