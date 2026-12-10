#ifndef CRC_H
#define CRC_H

#include "object/object.h"

namespace n_crc {

	class Ccrc :public Object
	{
	public:
		int execute(char* fun_name, uint8_t* data, size_t length, uint32_t* crc);
	};

}

using namespace n_crc;

#endif
