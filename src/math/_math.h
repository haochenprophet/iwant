#ifndef MATH_H
#define MATH_H

#include "object/object.h"
#include <math.h>

#ifndef PI
#define PI 3.1415926535898
#endif // 

namespace n_math {
	class Cmath :public Object
	{
	public:
		Cmath();
		//Package loader: adds the math wrapper family to p (idempotent via
		//Object::addMe).  Mirrors Ccstdio/Ccstdlib/Ccmath loaders so the
		//global Object::add_global_objects() can wire math like the other
		//C-library wrapper packages.
		void add_global_objects(Object* p);
	};

}
using namespace n_math;

#endif
