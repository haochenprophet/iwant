#ifndef GETLINE_H
#define GETLINE_H

#include "object/object.h"

namespace n_getline {
	class Cgetline :public Object
	{
	public:
		Cgetline();
		~Cgetline();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cgetline); }
		static long long getline_c(char** lineptr, size_t* n, FILE* stream);
	};
}

using namespace n_getline;

#endif
