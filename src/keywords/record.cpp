#include "record.h"
int Crecord::my_init(void *p)
{
	this->name = "Crecord";
	this->alias = "record";
	return 0;
}

Crecord::Crecord()
{
	this->my_init();
}

int Crecord::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_class(this, ctx);
}
