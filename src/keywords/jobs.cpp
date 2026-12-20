#include "jobs.h"
int Cjobs::my_init(void *p)
{
	this->name = "Cjobs";
	this->alias = "jobs";
	return 0;
}

Cjobs::Cjobs()
{
	this->my_init();
}

int Cjobs::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
