#include "interpret_action.h"

int Cinterpret_action::my_init(void *p)
{
	this->name = "Cinterpret_action";
	this->alias = "interpret_action";
	return 0;
}

Cinterpret_action::Cinterpret_action()
{
	this->my_init();
}

//#define INTERPRET_ACTION_TEST 0//1
#if INTERPRET_ACTION_TEST
int main()
{
	Cinterpret_action a;
	return a.alias == "interpret_action" ? 0 : 1;
}
#endif
