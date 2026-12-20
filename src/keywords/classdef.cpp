#include "classdef.h"
int Cclassdef::my_init(void *p)
{
	this->name = "Cclassdef";
	this->alias = "classdef";
	return 0;
}

Cclassdef::Cclassdef()
{
	this->my_init();
}

int Cclassdef::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
