#ifndef XOR_EQ_H
#define XOR_EQ_H

#include "keyword.h"

namespace n_xor_eq {
	class Cxor_eq :public n_keyword::Ckeyword
	{
	public:
		Cxor_eq();
		int my_init(void *p=nullptr);
	};
}

using namespace n_xor_eq;

#endif
