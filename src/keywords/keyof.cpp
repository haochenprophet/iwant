#include "keyof.h"
int Ckeyof::my_init(void *p)
{
	this->name = "Ckeyof";
	this->alias = "keyof";
	return 0;
}

Ckeyof::Ckeyof()
{
	this->my_init();
}

int Ckeyof::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
