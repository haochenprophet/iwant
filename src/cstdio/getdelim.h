#ifndef GETDELIM_H
#define GETDELIM_H

#include "object/object.h"

namespace n_getdelim {
	class Cgetdelim :public Object
	{
	public:
		Cgetdelim();
		~Cgetdelim();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cgetdelim); }
		static long long getdelim_c(char** lineptr, size_t* n, int delim, FILE* stream);
	};
}

using namespace n_getdelim;

#endif
