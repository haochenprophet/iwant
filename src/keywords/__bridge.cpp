#include "__bridge.h"
int C__bridge::my_init(void *p)
{
	this->name = "C__bridge";
	this->alias = "__bridge";
	return 0;
}

C__bridge::C__bridge()
{
	this->my_init();
}

int C__bridge::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
