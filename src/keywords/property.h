#ifndef PROPERTY_H
#define PROPERTY_H

#include "keyword.h"

namespace n_property {
	class Cproperty :public n_keyword::Ckeyword
	{
	public:
		Cproperty();
		int my_init(void *p=nullptr);
	};
}

using namespace n_property;

#endif
