#include "our.h"
int Cour::my_init(void *p)
{
	this->name = "Cour";
	this->alias = "our";
	return 0;
}

Cour::Cour()
{
	this->my_init();
}

int Cour::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
