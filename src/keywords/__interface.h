#ifndef __INTERFACE_H
#define __INTERFACE_H

#include "keyword.h"

namespace n___interface {
	class C__interface :public n_keyword::Ckeyword
	{
	public:
		C__interface();
		int my_init(void *p=nullptr);
	};
}

using namespace n___interface;

#endif
