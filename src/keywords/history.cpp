#include "history.h"
int Chistory::my_init(void *p)
{
	this->name = "Chistory";
	this->alias = "history";
	return 0;
}

Chistory::Chistory()
{
	this->my_init();
}

int Chistory::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
