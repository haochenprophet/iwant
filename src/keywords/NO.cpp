#include "NO.h"
int CNO::my_init(void *p)
{
	this->name = "CNO";
	this->alias = "NO";
	return 0;
}

CNO::CNO()
{
	this->my_init();
}

int CNO::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
