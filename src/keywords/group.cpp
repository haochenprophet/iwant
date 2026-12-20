#include "group.h"
int Cgroup::my_init(void *p)
{
	this->name = "Cgroup";
	this->alias = "group";
	return 0;
}

Cgroup::Cgroup()
{
	this->my_init();
}

int Cgroup::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
