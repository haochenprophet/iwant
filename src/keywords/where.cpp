#include "where.h"
int Cwhere::my_init(void *p)
{
	this->name = "Cwhere";
	this->alias = "where";
	return 0;
}

Cwhere::Cwhere()
{
	this->my_init();
}

int Cwhere::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
