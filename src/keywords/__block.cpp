#include "__block.h"
int C__block::my_init(void *p)
{
	this->name = "C__block";
	this->alias = "__block";
	return 0;
}

C__block::C__block()
{
	this->my_init();
}

int C__block::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
