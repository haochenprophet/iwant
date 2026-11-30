#ifndef NOVTABLE_H
#define NOVTABLE_H

#include "keyword.h"

namespace n_novtable {
	class Cnovtable :public n_keyword::Ckeyword
	{
	public:
		Cnovtable();
		int my_init(void *p=nullptr);
	};
}

using namespace n_novtable;

#endif
