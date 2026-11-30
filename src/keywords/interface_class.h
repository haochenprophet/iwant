#ifndef INTERFACE_CLASS_H
#define INTERFACE_CLASS_H

#include "keyword.h"

namespace n_interface_class {
	class Cinterface_class :public n_keyword::Ckeyword
	{
	public:
		Cinterface_class();
		int my_init(void *p=nullptr);
	};
}

using namespace n_interface_class;

#endif
