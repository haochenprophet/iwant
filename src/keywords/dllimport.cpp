#include "dllimport.h"
int Cdllimport::my_init(void *p)
{
	this->name = "Cdllimport";
	this->alias = "dllimport";
	return 0;
}

Cdllimport::Cdllimport()
{
	this->my_init();
}

int Cdllimport::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
