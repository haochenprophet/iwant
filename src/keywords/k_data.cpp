#include "k_data.h"
int CKdata::my_init(void *p)
{
	this->name = "Cdata";
	this->alias = "data";
	return 0;
}

CKdata::CKdata()
{
	this->my_init();
}

int CKdata::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
