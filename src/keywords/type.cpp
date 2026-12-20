#include "type.h"
int Ctype::my_init(void *p)
{
	this->name = "Ctype";
	this->alias = "type";
	return 0;
}

Ctype::Ctype()
{
	this->my_init();
}

int Ctype::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_type(this, ctx);
}
