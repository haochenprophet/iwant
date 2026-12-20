#include "k_source.h"
int CKsource::my_init(void *p)
{
	this->name = "Csource";
	this->alias = "source";
	return 0;
}

CKsource::CKsource()
{
	this->my_init();
}

int CKsource::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
