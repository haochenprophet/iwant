#include "didSet.h"
int CdidSet::my_init(void *p)
{
	this->name = "CdidSet";
	this->alias = "didSet";
	return 0;
}

CdidSet::CdidSet()
{
	this->my_init();
}

int CdidSet::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
