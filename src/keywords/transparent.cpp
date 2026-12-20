#include "transparent.h"
int Ctransparent::my_init(void *p)
{
	this->name = "Ctransparent";
	this->alias = "transparent";
	return 0;
}

Ctransparent::Ctransparent()
{
	this->my_init();
}

int Ctransparent::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
