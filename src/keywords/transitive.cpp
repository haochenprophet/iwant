#include "transitive.h"
int Ctransitive::my_init(void *p)
{
	this->name = "Ctransitive";
	this->alias = "transitive";
	return 0;
}

Ctransitive::Ctransitive()
{
	this->my_init();
}

int Ctransitive::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
