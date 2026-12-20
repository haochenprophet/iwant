#include "bg.h"
int Cbg::my_init(void *p)
{
	this->name = "Cbg";
	this->alias = "bg";
	return 0;
}

Cbg::Cbg()
{
	this->my_init();
}

int Cbg::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
