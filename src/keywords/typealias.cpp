#include "typealias.h"
int Ctypealias::my_init(void *p)
{
	this->name = "Ctypealias";
	this->alias = "typealias";
	return 0;
}

Ctypealias::Ctypealias()
{
	this->my_init();
}

int Ctypealias::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
