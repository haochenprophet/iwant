#include "crate.h"
int Ccrate::my_init(void *p)
{
	this->name = "Ccrate";
	this->alias = "crate";
	return 0;
}

Ccrate::Ccrate()
{
	this->my_init();
}

int Ccrate::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
