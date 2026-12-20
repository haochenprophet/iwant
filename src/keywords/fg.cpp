#include "fg.h"
int Cfg::my_init(void *p)
{
	this->name = "Cfg";
	this->alias = "fg";
	return 0;
}

Cfg::Cfg()
{
	this->my_init();
}

int Cfg::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
