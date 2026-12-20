#include "mut.h"
int Cmut::my_init(void *p)
{
	this->name = "Cmut";
	this->alias = "mut";
	return 0;
}

Cmut::Cmut()
{
	this->my_init();
}

int Cmut::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
