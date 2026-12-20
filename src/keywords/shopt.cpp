#include "shopt.h"
int Cshopt::my_init(void *p)
{
	this->name = "Cshopt";
	this->alias = "shopt";
	return 0;
}

Cshopt::Cshopt()
{
	this->my_init();
}

int Cshopt::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
