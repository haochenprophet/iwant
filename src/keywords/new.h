#ifndef NEW_H
#define NEW_H

#include "keyword.h"

namespace n_new {

	class Cnew :public n_keyword::Ckeyword
	{
	public:
		Cnew();
		int func(void *p); 
	};

}
using namespace n_new;

#endif
