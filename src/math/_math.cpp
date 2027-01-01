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
