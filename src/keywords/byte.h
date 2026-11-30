#ifndef BYTE_H
#define BYTE_H

#include "keyword.h"

namespace n_byte {
	class Cbyte :public n_keyword::Ckeyword
	{
	public:
		Cbyte();
		int my_init(void *p=nullptr);
	};
}

using namespace n_byte;

#endif
