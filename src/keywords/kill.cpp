#include "kill.h"
int Ckill::my_init(void *p)
{
	this->name = "Ckill";
	this->alias = "kill";
	return 0;
}

Ckill::Ckill()
{
	this->my_init();
}

int Ckill::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
