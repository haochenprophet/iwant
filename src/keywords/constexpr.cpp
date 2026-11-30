#include "constexpr.h"
int Cconstexpr::my_init(void *p)
{
	this->name = "Cconstexpr";
	this->alias = "constexpr";
	return 0;
}

Cconstexpr::Cconstexpr()
{
	this->my_init();
}

int Cconstexpr::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
