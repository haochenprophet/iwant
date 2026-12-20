#include "__bridge_transfer.h"
int C__bridge_transfer::my_init(void *p)
{
	this->name = "C__bridge_transfer";
	this->alias = "__bridge_transfer";
	return 0;
}

C__bridge_transfer::C__bridge_transfer()
{
	this->my_init();
}

int C__bridge_transfer::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
