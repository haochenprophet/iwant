#ifndef IWANT_STUB_OPENSSL_ERR_H
#define IWANT_STUB_OPENSSL_ERR_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

unsigned long ERR_get_error(void);
void ERR_error_string_n(unsigned long e, char *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif
