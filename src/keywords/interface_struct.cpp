#include "interface_struct.h"
int Cinterface_struct::my_init(void *p)
{
	this->name = "Cinterface_struct";
	this->alias = "interface_struct";
	return 0;
}

Cinterface_struct::Cinterface_struct()
{
	this->my_init();
}

int Cinterface_struct::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_class(this, ctx);
}
