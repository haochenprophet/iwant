#include "willSet.h"
int CwillSet::my_init(void *p)
{
	this->name = "CwillSet";
	this->alias = "willSet";
	return 0;
}

CwillSet::CwillSet()
{
	this->my_init();
}

int CwillSet::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
