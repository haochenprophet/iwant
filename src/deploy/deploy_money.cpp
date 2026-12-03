#include "deploy_money.h"
REGISTER_OBJECT_CLASS(Cdeploy_money)
int Cdeploy_money::my_init(void *p)
{
	this->name = "Cdeploy_money";
	this->alias = "deploy_money";
	return 0;
}

Cdeploy_money::Cdeploy_money()
{
	this->my_init();
}

Cdeploy_money::~Cdeploy_money()
{

}

#ifndef DEPLOY_MONEY_TEST
#define DEPLOY_MONEY_TEST 0//1
#endif

#if DEPLOY_MONEY_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
