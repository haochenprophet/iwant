#include "internal.h"
int Cinternal::my_init(void *p)
{
	this->name = "Cinternal";
	this->alias = "internal";
	return 0;
}

Cinternal::Cinternal()
{
	this->my_init();
}

int Cinternal::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
