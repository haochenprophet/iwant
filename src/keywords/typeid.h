#ifndef TYPEID_H
#define TYPEID_H

#include "keyword.h"

namespace n_typeid {
	class Ctypeid :public n_keyword::Ckeyword
	{
	public:
		Ctypeid();
		int my_init(void *p=nullptr);
	};
}

using namespace n_typeid;

#endif
