#include "debugger.h"
int Cdebugger::my_init(void *p)
{
	this->name = "Cdebugger";
	this->alias = "debugger";
	return 0;
}

Cdebugger::Cdebugger()
{
	this->my_init();
}

int Cdebugger::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
