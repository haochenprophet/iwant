#include "part.h"
int Cpart::my_init(void *p)
{
	this->name = "Cpart";
	this->alias = "part";
	return 0;
}

Cpart::Cpart()
{
	this->my_init();
}

int Cpart::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
