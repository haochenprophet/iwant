#include "readonly.h"
int Creadonly::my_init(void *p)
{
	this->name = "Creadonly";
	this->alias = "readonly";
	return 0;
}

Creadonly::Creadonly()
{
	this->my_init();
}

int Creadonly::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
