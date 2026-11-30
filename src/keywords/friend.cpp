#include "friend.h"
int Cfriend::my_init(void *p)
{
	this->name = "Cfriend";
	this->alias = "friend";
	return 0;
}

Cfriend::Cfriend()
{
	this->my_init();
}

int Cfriend::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
