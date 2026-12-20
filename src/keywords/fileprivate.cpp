#include "fileprivate.h"
int Cfileprivate::my_init(void *p)
{
	this->name = "Cfileprivate";
	this->alias = "fileprivate";
	return 0;
}

Cfileprivate::Cfileprivate()
{
	this->my_init();
}

int Cfileprivate::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
