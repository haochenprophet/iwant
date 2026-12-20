#include "x.h"
int Cx::my_init(void *p)
{
	this->name = "Cx";
	this->alias = "x";
	return 0;
}

Cx::Cx()
{
	this->my_init();
}

int Cx::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
