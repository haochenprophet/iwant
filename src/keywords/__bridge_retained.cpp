#include "__bridge_retained.h"
int C__bridge_retained::my_init(void *p)
{
	this->name = "C__bridge_retained";
	this->alias = "__bridge_retained";
	return 0;
}

C__bridge_retained::C__bridge_retained()
{
	this->my_init();
}

int C__bridge_retained::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
