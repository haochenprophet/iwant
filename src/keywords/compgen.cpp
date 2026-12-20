#include "compgen.h"
int Ccompgen::my_init(void *p)
{
	this->name = "Ccompgen";
	this->alias = "compgen";
	return 0;
}

Ccompgen::Ccompgen()
{
	this->my_init();
}

int Ccompgen::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
