#include "k_number.h"
int CKnumber::my_init(void *p)
{
	this->name = "Cnumber";
	this->alias = "number";
	return 0;
}

CKnumber::CKnumber()
{
	this->my_init();
}

int CKnumber::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
