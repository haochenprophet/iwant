#ifndef BITOR_H
#define BITOR_H

#include "keyword.h"

namespace n_bitor {
	class Cbitor :public n_keyword::Ckeyword
	{
	public:
		Cbitor();
		int my_init(void *p=nullptr);
	};
}

using namespace n_bitor;

#endif
