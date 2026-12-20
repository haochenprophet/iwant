#include "k_value.h"
int CKvalue::my_init(void *p)
{
	this->name = "Cvalue";
	this->alias = "value";
	return 0;
}

CKvalue::CKvalue()
{
	this->my_init();
}

int CKvalue::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
