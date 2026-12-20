#include "unsafe_unretained.h"
int Cunsafe_unretained::my_init(void *p)
{
	this->name = "Cunsafe_unretained";
	this->alias = "unsafe_unretained";
	return 0;
}

Cunsafe_unretained::Cunsafe_unretained()
{
	this->my_init();
}

int Cunsafe_unretained::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
