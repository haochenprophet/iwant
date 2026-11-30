#ifndef MD5_H
#define MD5_H

#include "object/object.h"

namespace n_md5 {

	class Cmd5 :public Object
	{
	public:
		int file(char* filename);
		void display(bool cr_lf=true);
	};

}

using namespace n_md5;

#endif
