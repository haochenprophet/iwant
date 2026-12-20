#include "receiver.h"
int Creceiver::my_init(void *p)
{
	this->name = "Creceiver";
	this->alias = "receiver";
	return 0;
}

Creceiver::Creceiver()
{
	this->my_init();
}

int Creceiver::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
