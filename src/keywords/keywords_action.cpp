#include "keywords_action.h"

int Ckeywords_action::my_init(void *p)
{
	this->name = "Ckeywords_action";
	this->alias = "keywords_action";
	return 0;
}

Ckeywords_action::Ckeywords_action()
{
	this->my_init();
}

//#define KEYWORDS_ACTION_TEST 0//1
#if KEYWORDS_ACTION_TEST
int main()
{
	Ckeywords_action a;
	return a.alias == "keywords_action" ? 0 : 1;
}
#endif
