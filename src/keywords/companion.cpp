#include "companion.h"
int Ccompanion::my_init(void *p)
{
	this->name = "Ccompanion";
	this->alias = "companion";
	return 0;
}

Ccompanion::Ccompanion()
{
	this->my_init();
}

int Ccompanion::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
