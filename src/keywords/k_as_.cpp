#include "k_as_.h"
int CKas_::my_init(void *p)
{
	this->name = "Cas_";
	this->alias = "as?";
	return 0;
}

CKas_::CKas_()
{
	this->my_init();
}

int CKas_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
