#include "_Nullable.h"
int C_Nullable::my_init(void *p)
{
	this->name = "C_Nullable";
	this->alias = "_Nullable";
	return 0;
}

C_Nullable::C_Nullable()
{
	this->my_init();
}

int C_Nullable::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
