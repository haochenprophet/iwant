#include "go.h"
int Cgo::my_init(void *p)
{
	this->name = "Cgo";
	this->alias = "go";
	return 0;
}

Cgo::Cgo()
{
	this->my_init();
}

int Cgo::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
