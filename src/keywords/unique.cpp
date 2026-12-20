#include "unique.h"
int Cunique::my_init(void *p)
{
	this->name = "Cunique";
	this->alias = "unique";
	return 0;
}

Cunique::Cunique()
{
	this->my_init();
}

int Cunique::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
