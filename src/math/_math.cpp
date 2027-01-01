#include "_math.h"

void math_add_objects(Object *p);

Cmath::Cmath()
{
	this->name = "Cmath";
	this->alias = "math";
}

void Cmath::add_global_objects(Object* p)
{
	math_add_objects(p);
}

#ifndef MATH_CLASS_TEST
#define MATH_CLASS_TEST 0//1
#endif

#if MATH_CLASS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	Cmath m;
	std::cout << "MATH_CLASS_TEST " << m.alias << "\n";
	return 0;
}
#endif
