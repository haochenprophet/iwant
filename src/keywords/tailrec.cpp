#include "tailrec.h"
int Ctailrec::my_init(void *p)
{
	this->name = "Ctailrec";
	this->alias = "tailrec";
	return 0;
}

Ctailrec::Ctailrec()
{
	this->my_init();
}

int Ctailrec::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
