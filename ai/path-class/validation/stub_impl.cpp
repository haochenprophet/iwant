#include "object/object.h"

Object::Object()
{
	this->name = "Object";
	this->alias = "object";
}

Object::~Object()
{
}

int Object::my_init(void *p)
{
	return 0;
}

size_t Object::my_size()
{
	return sizeof(Object);
}
