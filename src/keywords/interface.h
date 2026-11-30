#ifndef INTERFACE_H
#define INTERFACE_H

#include "keyword.h"

namespace n_interface {
	class Cinterface :public n_keyword::Ckeyword
	{
	public:
		Cinterface();
		int my_init(void *p=nullptr);
	};
}

using namespace n_interface;

#endif
