#include "__END__.h"
int C__END__::my_init(void *p)
{
	this->name = "C__END__";
	this->alias = "__END__";
	return 0;
}

C__END__::C__END__()
{
	this->my_init();
}

int C__END__::execute(n_keyword::Ccontext *ctx)
{
	return keyword_exec_modifier(this, ctx);
}
