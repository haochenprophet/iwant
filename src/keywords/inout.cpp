#include "inout.h"
int Cinout::my_init(void *p)
{
	this->name = "Cinout";
	this->alias = "inout";
	return 0;
}

Cinout::Cinout()
{
	this->my_init();
}

int Cinout::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
