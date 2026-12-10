#ifndef REPLACE_H
#define REPLACE_H

#include "object/object.h"

namespace n_replace {

	class Creplace :public Object
	{
	public:
		Creplace();
		int replace(char* inputfile, char* outputfile, char* find_str, char* replace_str,
			uint8_t* end_find_data=nullptr, size_t end_find_size=0);
		int replace(wchar_t* inputfile, wchar_t* outputfile, char* find_str, char* replace_str,
			uint8_t* end_find_data=nullptr, size_t end_find_size=0);
		int replace(int argc, char* argv[]);
	};

}

using namespace n_replace;

#endif
