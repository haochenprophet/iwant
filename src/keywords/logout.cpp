#include "logout.h"
int Clogout::my_init(void *p)
{
	this->name = "Clogout";
	this->alias = "logout";
	return 0;
}

Clogout::Clogout()
{
	this->my_init();
}

int Clogout::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
