#include "annotation.h"
int Cannotation::my_init(void *p)
{
	this->name = "Cannotation";
	this->alias = "annotation";
	return 0;
}

Cannotation::Cannotation()
{
	this->my_init();
}

int Cannotation::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
