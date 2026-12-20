#include "ensure.h"
int Censure::my_init(void *p)
{
	this->name = "Censure";
	this->alias = "ensure";
	return 0;
}

Censure::Censure()
{
	this->my_init();
}

int Censure::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
