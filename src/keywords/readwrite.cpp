#include "readwrite.h"
int Creadwrite::my_init(void *p)
{
	this->name = "Creadwrite";
	this->alias = "readwrite";
	return 0;
}

Creadwrite::Creadwrite()
{
	this->my_init();
}

int Creadwrite::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
