#include "restrict.h"
int Crestrict::my_init(void *p)
{
	this->name = "Crestrict";
	this->alias = "restrict";
	return 0;
}

Crestrict::Crestrict()
{
	this->my_init();
}

int Crestrict::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
