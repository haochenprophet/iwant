#include "delete.h"
int Cdelete::my_init(void *p)
{
	this->name = "Cdelete";
	this->alias = "delete";
	return 0;
}

Cdelete::Cdelete()
{
	this->my_init();
}

int Cdelete::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
