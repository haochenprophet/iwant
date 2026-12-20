#include "mapfile.h"
int Cmapfile::my_init(void *p)
{
	this->name = "Cmapfile";
	this->alias = "mapfile";
	return 0;
}

Cmapfile::Cmapfile()
{
	this->my_init();
}

int Cmapfile::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
