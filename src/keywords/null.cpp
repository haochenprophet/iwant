#include "null.h"
int Cnull::my_init(void *p)
{
	this->name = "Cnull";
	this->alias = "null";
	return 0;
}

Cnull::Cnull()
{
	this->my_init();
}

int Cnull::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_literal(this, ctx);
}
