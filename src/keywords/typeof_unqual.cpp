#include "typeof_unqual.h"
int Ctypeof_unqual::my_init(void *p)
{
	this->name = "Ctypeof_unqual";
	this->alias = "typeof_unqual";
	return 0;
}

Ctypeof_unqual::Ctypeof_unqual()
{
	this->my_init();
}

int Ctypeof_unqual::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
