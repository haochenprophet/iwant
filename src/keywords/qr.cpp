#include "qr.h"
int Cqr::my_init(void *p)
{
	this->name = "Cqr";
	this->alias = "qr";
	return 0;
}

Cqr::Cqr()
{
	this->my_init();
}

int Cqr::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
