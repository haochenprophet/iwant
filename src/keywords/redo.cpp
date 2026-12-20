#include "redo.h"
int Credo::my_init(void *p)
{
	this->name = "Credo";
	this->alias = "redo";
	return 0;
}

Credo::Credo()
{
	this->my_init();
}

int Credo::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
