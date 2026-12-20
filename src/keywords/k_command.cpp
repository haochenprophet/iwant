#include "k_command.h"
int CKcommand::my_init(void *p)
{
	this->name = "Ccommand";
	this->alias = "command";
	return 0;
}

CKcommand::CKcommand()
{
	this->my_init();
}

int CKcommand::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
