#ifndef _IMAGINARY_H
#define _IMAGINARY_H

#include "keyword.h"

namespace n__Imaginary {
	class C_Imaginary :public n_keyword::Ckeyword
	{
	public:
		C_Imaginary();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Imaginary;

#endif
