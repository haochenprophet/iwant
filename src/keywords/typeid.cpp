#include "typeid.h"
int Ctypeid::my_init(void *p)
{
	this->name = "Ctypeid";
	this->alias = "typeid";
	return 0;
}

Ctypeid::Ctypeid()
{
	this->my_init();
}

int Ctypeid::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
