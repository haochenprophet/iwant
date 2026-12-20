#include "_Static_assert.h"
int C_Static_assert::my_init(void *p)
{
	this->name = "C_Static_assert";
	this->alias = "_Static_assert";
	return 0;
}

C_Static_assert::C_Static_assert()
{
	this->my_init();
}

int C_Static_assert::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
