#ifndef __RAISE_H
#define __RAISE_H

#include "keyword.h"

namespace n___raise {
	class C__raise :public n_keyword::Ckeyword
	{
	public:
		C__raise();
		int my_init(void *p=nullptr);
	};
}

using namespace n___raise;

#endif
