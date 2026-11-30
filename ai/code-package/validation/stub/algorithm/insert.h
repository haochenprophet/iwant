#ifndef INSERT_H
#define INSERT_H

#include "object/object.h"

namespace n_insert {

	class Cinsert :public Object
	{
	public:
		Cinsert();
		int insert(int argc, char* argv[]);
	};

}

using namespace n_insert;

#endif
