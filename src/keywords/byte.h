#ifndef BYTE_H
#define BYTE_H

#include "keyword.h"

namespace n_byte {
	class Cbyte :public n_keyword::Ckeyword
	{
	public:
		Cbyte();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_byte;

#endif
