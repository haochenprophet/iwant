#include "nonisolated.h"
int Cnonisolated::my_init(void *p)
{
	this->name = "Cnonisolated";
	this->alias = "nonisolated";
	return 0;
}

Cnonisolated::Cnonisolated()
{
	this->my_init();
}

int Cnonisolated::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
