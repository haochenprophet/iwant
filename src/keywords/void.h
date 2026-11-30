#ifndef VOID_H
#define VOID_H

#include "keyword.h"

namespace n_void {
	class Cvoid :public n_keyword::Ckeyword
	{
	public:
		Cvoid();
		int my_init(void *p=nullptr);
	};
}

using namespace n_void;

#endif
