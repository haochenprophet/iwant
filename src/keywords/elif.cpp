#include "elif.h"
int Celif::my_init(void *p)
{
	this->name = "Celif";
	this->alias = "elif";
	return 0;
}

Celif::Celif()
{
	this->my_init();
}

int Celif::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_noop(this, ctx);
}
