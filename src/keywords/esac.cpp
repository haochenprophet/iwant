#include "esac.h"
int Cesac::my_init(void *p)
{
	this->name = "Cesac";
	this->alias = "esac";
	return 0;
}

Cesac::Cesac()
{
	this->my_init();
}

int Cesac::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
