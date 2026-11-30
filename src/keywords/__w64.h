#ifndef __W64_H
#define __W64_H

#include "keyword.h"

namespace n___w64 {
	class C__w64 :public n_keyword::Ckeyword
	{
	public:
		C__w64();
		int my_init(void *p=nullptr);
	};
}

using namespace n___w64;

#endif
