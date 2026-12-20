#include "enable.h"
int Cenable::my_init(void *p)
{
	this->name = "Cenable";
	this->alias = "enable";
	return 0;
}

Cenable::Cenable()
{
	this->my_init();
}

int Cenable::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
