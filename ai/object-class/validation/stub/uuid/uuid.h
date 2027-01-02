#ifndef OBJECT_TEST_UUID_H
#define OBJECT_TEST_UUID_H

// Deterministic in-process uuid shim for the Object-core gate.  It keeps the
// same public surface as src/uuid/uuid.h (Ouuid + formats) without libuuid.
#include <stdio.h>
#include <string>

#define GUID_LEN 64
#define UUID_FORMAT "%08X%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X"
#define UUID_FORMAT_2 "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X"

typedef union {
	struct { unsigned int Data1; unsigned short Data2; unsigned short Data3; unsigned char Data4[8]; } guid;
	unsigned char uuid[16];
} UUID_U;

namespace n_uuid {
	class Ouuid
	{
	public:
		std::string uuid;
	public:
		Ouuid()
		{
			static unsigned long long s = 0x1122334455667788ULL;
			unsigned char b[16];

			for (int i = 0; i < 16; ++i)
			{
				s = s * 6364136223846793005ULL + 1442695040888963407ULL;
				b[i] = (unsigned char)(s >> 32);
			}
			char buf[GUID_LEN];
			snprintf(buf, sizeof(buf), UUID_FORMAT,
				(unsigned)((b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3]),
				(unsigned short)((b[4] << 8) | b[5]), (unsigned short)((b[6] << 8) | b[7]),
				b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
			this->uuid = buf;
		}
		~Ouuid() {}
		int create_uuid(std::string &uuid_s, char *format = (char *)UUID_FORMAT) { (void)format; uuid_s = this->uuid; return 0; }
		int create(char *format = (char *)UUID_FORMAT) { (void)format; return 0; }
		bool operator==(Ouuid &u) { return this->uuid == u.uuid; }
		bool operator==(Ouuid *u) { return this->uuid == u->uuid; }
		bool operator==(std::string u) { return this->uuid == u; }
	};
}

using namespace n_uuid;

#endif
