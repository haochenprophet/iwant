#include "y.h"
int Cy::my_init(void *p)
{
	this->name = "Cy";
	this->alias = "y";
	return 0;
}

Cy::Cy()
{
	this->my_init();
}

int Cy::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
