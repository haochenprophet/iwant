#include "k_sub.h"
int CKsub::my_init(void *p)
{
	this->name = "Csub";
	this->alias = "sub";
	return 0;
}

CKsub::CKsub()
{
	this->my_init();
}

int CKsub::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
