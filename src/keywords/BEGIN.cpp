#include "BEGIN.h"
int CBEGIN::my_init(void *p)
{
	this->name = "CBEGIN";
	this->alias = "BEGIN";
	return 0;
}

CBEGIN::CBEGIN()
{
	this->my_init();
}

int CBEGIN::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
