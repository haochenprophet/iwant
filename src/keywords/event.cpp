#include "event.h"
int Cevent::my_init(void *p)
{
	this->name = "Cevent";
	this->alias = "event";
	return 0;
}

Cevent::Cevent()
{
	this->my_init();
}

int Cevent::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
