#include "k_defined_.h"
int CKdefined_::my_init(void *p)
{
	this->name = "Cdefined_";
	this->alias = "defined?";
	return 0;
}

CKdefined_::CKdefined_()
{
	this->my_init();
}

int CKdefined_::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
