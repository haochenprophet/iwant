#ifndef ISWGRAPH_H
#define ISWGRAPH_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswgraph {
	class Ciswgraph :public Object
	{
	public:
		Ciswgraph();
		~Ciswgraph();
		int my_init(void *p=nullptr);
		static int iswgraph_c(wint_t wc);
	};
}

using namespace n_iswgraph;

#endif
