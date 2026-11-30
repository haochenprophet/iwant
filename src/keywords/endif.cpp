#include "endif.h"
int Cendif::my_init(void *p)
{
	this->name = "Cendif";
	this->alias = "endif";
	return 0;
}

Cendif::Cendif()
{
	this->my_init();
}

int Cendif::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_gap(this, ctx);
}
