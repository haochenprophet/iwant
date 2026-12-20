#include "__unsafe_unretained.h"
int C__unsafe_unretained::my_init(void *p)
{
	this->name = "C__unsafe_unretained";
	this->alias = "__unsafe_unretained";
	return 0;
}

C__unsafe_unretained::C__unsafe_unretained()
{
	this->my_init();
}

int C__unsafe_unretained::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
